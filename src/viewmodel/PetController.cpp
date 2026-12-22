#include "viewmodel/PetController.h"

#include "common/PetVisuals.h"
#include "core/ChatRules.h"
#include "core/GameNoticeRules.h"
#include "core/IdleRules.h"
#include "viewmodel/ChatService.h"
#include "viewmodel/DialogueService.h"
#include "viewmodel/GrowthService.h"
#include "viewmodel/PosePresenter.h"
#include "viewmodel/WeatherService.h"

#include <QDateTime>
#include <QDebug>
#include <QElapsedTimer>
#include <QTime>
#include <QTimer>

namespace whalepet {

PetController::PetController(PoseView *view, SpeechBubble *bubble, QObject *parent)
    : QObject(parent)
    , m_sm(&m_rng)
    , m_presenter(new PosePresenter(view, bubble, this))
{
    m_presenter->setRandom(&m_rng);
    m_presenter->setLineTable(&m_lines);

    // 台词语料加载一次：缺失只降级（不说话），不影响立绘与动效
    PosePresenter::loadBundledLines(m_lines);

    // 梗聊天编排（P5）：与 Presenter 共用同一份台词表；场景决策 + 关键词感知
    m_chat = new viewmodel::ChatService(&m_lines, this);

    m_tickTimer = new QTimer(this);
    m_tickTimer->setInterval(static_cast<int>(core::kTickMs));
    connect(m_tickTimer, &QTimer::timeout, this, &PetController::onTick);

    m_clockTimer = new QTimer(this);
    m_clockTimer->setInterval(2'000); // 时钟轮询：每 2s 检查一次系统小时（仅变化时才驱动状态机）
    connect(m_clockTimer, &QTimer::timeout, this, &PetController::onClockTick);

    // P8：预设对话（与 ChatService 共用同一份台词表；回答文本以 dialogue.<id>.<slot> 登记）
    m_weather = new viewmodel::WeatherService(this);
    m_dialogue = new viewmodel::DialogueService(&m_lines, this);
    m_dialogue->setWeatherService(m_weather);
    m_dialogue->loadBundled(); // 语料缺失只降级为空池（不提问），不影响既有表现

    // EX10：启动时把语料规模打进日志（便于确认 JSON 迁移结果与外部语料是否生效）
    qInfo() << "[PetController] 语料加载完成: 台词" << m_lines.size() << "条 / 问答"
            << m_dialogue->questionCount() << "道";

    // 用户选择回答 → 立绘 + 台词走既有 speak 管线（用户主动交互，不受节流/深夜静默限制）。
    // ttl 用好奇窗口：回答后保持一小会儿，到期自动回落到上下文常驻立绘。
    connect(m_dialogue, &viewmodel::DialogueService::answered, this,
            [this](const QString &pose, const QString &sceneKey) {
                presentGame(pose, sceneKey, static_cast<int>(core::kCuriousWindowMs));
            });
}

qint64 PetController::nowMs() const
{
    // 内容层（成就 / 任务 / 签到 / 成长日记）需要真实 Unix 时间戳落库，
    // 统一以系统墙钟为基准；状态机内部只使用时间差，兼容该基准。
    return QDateTime::currentMSecsSinceEpoch();
}

void PetController::setVoiceSink(viewmodel::IVoiceSink *sink)
{
    if (m_presenter != nullptr) {
        m_presenter->setVoiceSink(sink);
    }
}

void PetController::setVoicePack(viewmodel::VoicePackLoader *pack)
{
    if (m_presenter != nullptr) {
        m_presenter->setVoicePack(pack);
    }
}

void PetController::setVoiceSettings(bool enabled, int volume, int clickDebounceMs, bool nightQuiet)
{
    if (m_presenter == nullptr) {
        return;
    }
    m_presenter->setVoiceEnabled(enabled);
    m_presenter->setVoiceVolume(volume);
    m_presenter->setVoiceClickDebounceMs(clickDebounceMs);
    m_presenter->setVoiceNightQuiet(nightQuiet);
}

void PetController::setGrowthService(viewmodel::GrowthService *growth)
{
    m_growth = growth;
    if (m_growth == nullptr) {
        return;
    }

    // 升级 / 羁绊提升 → 庆祝姿态（状态机在 P2 已实现 LevelUp 事件分支）
    connect(m_growth, &viewmodel::GrowthService::levelUp, this, [this](int level) {
        Q_UNUSED(level);
        m_presenter->present(m_sm.handle(core::Event::simple(core::EventType::LevelUp, nowMs())));
    });
    connect(m_growth, &viewmodel::GrowthService::bondUp, this, [this](int level) {
        if (core::bondUnlocks(level).badge) {
            // Lv5 起羁绊提升额外播一次庆祝（同一事件类型，语义差异留给台词表）
            m_presenter->present(m_sm.handle(core::Event::simple(core::EventType::LevelUp, nowMs())));
        }
        // 羁绊专属台词（CHAT.md §3）：跨过 Lv3 / Lv5 / Lv7 时播报一次
        if (m_chat != nullptr) {
            const std::string scene = m_chat->bondSceneFor(level);
            if (!scene.empty()) {
                presentSpeak({}, scene, 0, true);
            }
        }
    });

    // 心情分层（CHAT.md §3）：心情档位变化（Low / High）时播报专属台词
    connect(m_growth, &viewmodel::GrowthService::stateChanged, this,
            &PetController::onGrowthChanged);
    onGrowthChanged(); // 建立心情基线：首次观察只记录，不发言
}

void PetController::onGrowthChanged()
{
    if (m_growth == nullptr) {
        return;
    }
    // 2026-10-04 立绘激活：养成数值注入状态机
    //   - affinity → wink 是否参与日间待机池（门槛 5000）
    //   - mood / satiety → 同时满值时持续摇尾巴（tail-swing）
    const auto &state = m_growth->state();
    m_sm.setAffinity(state.affinity);
    m_sm.setVitals(state.mood, state.satiety);

    if (m_chat == nullptr) {
        return;
    }
    const std::string scene = m_chat->moodSceneFor(state.mood);
    if (!scene.empty()) {
        presentSpeak({}, scene, 0, true);
    }
}

void PetController::presentSpeak(const std::string &pose, const std::string &scene, int ttlMs,
                                 bool proactive)
{
    // 经状态机 speak()：统一走深夜静默 / 面板抑制 / ≥6s 节流，并统一分配表现序号
    const core::PoseResult result = m_sm.speak(
        pose, scene, ttlMs, core::Event::simple(core::EventType::Tick, nowMs()), proactive);
    if (!result.lineKey.empty()) {
        m_presenter->present(result);
    }
}

void PetController::applyGrowthForZone(core::Zone zone)
{
    core::Interaction type;
    switch (zone) {
    case core::Zone::Head:
    case core::Zone::Body:
        type = core::Interaction::Pat;
        break;
    case core::Zone::Belly:
        type = core::Interaction::Belly;
        break;
    case core::Zone::Tail:
        type = core::Interaction::Tail;
        break;
    case core::Zone::None:
        return; // 未命中任何区域：不是一次交互
    }

    emit interactionOccurred(type, nowMs());
    if (m_growth != nullptr) {
        m_growth->applyInteraction(type);
    }
}

void PetController::applyGrowthForEvent(core::EventType type)
{
    core::Interaction interaction;
    switch (type) {
    case core::EventType::Feed:
        interaction = core::Interaction::Feed;
        break;
    case core::EventType::Tease:
        interaction = core::Interaction::Poke;
        break;
    case core::EventType::Praise:
        interaction = core::Interaction::Praise;
        break;
    case core::EventType::TripleClick:
        interaction = core::Interaction::Triple;
        break;
    default:
        return; // 非交互类事件（LevelUp 等）
    }

    emit interactionOccurred(interaction, nowMs());
    if (m_growth != nullptr) {
        m_growth->applyInteraction(interaction);
    }
}

void PetController::start()
{
    if (running()) {
        return;
    }
    m_sm.reset(nowMs());
    if (m_chat != nullptr) {
        m_chat->reset();
    }
    m_lastHour = -1;
    m_lastClickMs = -1;
    m_clickStreak = 0;
    // P12：每次启动重新累计 tick 统计（maxUs / overBudget 不跨会话复用）
    m_tickStats = TickStats{};
    m_lastTickWarnMs = 0;

    onClockTick();   // 启动即以当前时段初始化（深夜 → sleep）
    presentCurrent();

    m_tickTimer->start();
    m_clockTimer->start();
}

void PetController::stop()
{
    m_tickTimer->stop();
    m_clockTimer->stop();
}

bool PetController::running() const
{
    return m_tickTimer != nullptr && m_tickTimer->isActive();
}

void PetController::presentCurrent()
{
    m_presenter->present(m_sm.current());
}

void PetController::onTick()
{
    QElapsedTimer tickClock;
    tickClock.start();

    presentCurrent();
    m_presenter->present(m_sm.handle(core::Event::tick(nowMs())));

    const qint64 micros = tickClock.nsecsElapsed() / 1000;
    ++m_tickStats.count;
    m_tickStats.lastUs = micros;
    if (micros > m_tickStats.maxUs) {
        m_tickStats.maxUs = micros;
    }
    if (micros > kTickBudgetUs) {
        ++m_tickStats.overBudget;
        // 节流告警：最多每 30s 一条（200ms 周期下不得每 tick 刷屏）
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        if (now - m_lastTickWarnMs >= 30'000) {
            m_lastTickWarnMs = now;
            qWarning() << "[PetController] tick 超过预算:" << micros << "us /"
                       << kTickBudgetUs << "us，累计" << m_tickStats.overBudget << "次";
        }
    }
    // 每次会话只输出一行汇总（第 50 次 tick ≈ 启动后 10s），用于在没有调试器的情况下
    // 采集 M13 基线；不要改成按周期输出，否则 200ms 周期会刷屏。
    if (m_tickStats.count == 50) {
        qInfo() << "[PetController] tick 统计（前 50 次）: max =" << m_tickStats.maxUs
                << "us, last =" << m_tickStats.lastUs << "us, 超预算 =" << m_tickStats.overBudget
                << "次 / 预算" << kTickBudgetUs << "us";
    }
    emit tickMeasured(micros);
}

void PetController::onClockTick()
{
    const int hour = QTime::currentTime().hour();
    if (hour == m_lastHour) {
        return;
    }
    m_lastHour = hour;
    m_presenter->present(m_sm.handle(core::Event::clock(hour, nowMs())));

    // 分时问候（CHAT.md §2）：同一时段只问候一次，深夜静默（由 ChatService 判定，
    // 节流/静默再经状态机 speak 统一把关）。2026-10-04 立绘激活 17：问候时显示 greet 立绘。
    if (m_chat != nullptr) {
        const std::string scene = m_chat->greetScene(hour);
        if (!scene.empty()) {
            presentSpeak(core::kGreetPose, scene, 0, true);
        }
    }
}

bool PetController::lateNightWeak() const
{
    return m_sm.lateNightWeak(nowMs());
}

bool PetController::handleClick(core::Zone zone)
{
    // 深夜虚弱（2026-10-04）：角色不再响应鼠标 —— 直接返回 false：
    // 不换立绘 / 不播台词 / **不涨养成** / 不广播 interactionOccurred
    // （状态机侧再兜一层同样的早退）。
    // View 依据返回值决定是否播放点击反馈动画（PetWindow::mouseReleaseEvent）。
    if (lateNightWeak()) {
        return false;
    }

    const qint64 now = nowMs();

    // 三连击判定（窗口见 PetVisuals.h）
    if (m_lastClickMs >= 0 && (now - m_lastClickMs) <= kMultiClickWindowMs) {
        ++m_clickStreak;
    } else {
        m_clickStreak = 1;
    }
    m_lastClickMs = now;

    m_presenter->present(m_sm.handle(core::Event::click(zone, now)));
    applyGrowthForZone(zone);

    if (m_clickStreak >= kMultiClickCount) {
        m_clickStreak = 0;
        m_presenter->present(
            m_sm.handle(core::Event::simple(core::EventType::TripleClick, now)));
        applyGrowthForEvent(core::EventType::TripleClick);
    }
    return true;
}

viewmodel::CorpusLoadResult PetController::reloadCorpus(const QString &directory, bool useExternal)
{
    // 1) 台词表整体重建：先内置，再外部（外部只追加，不覆盖内置）
    m_lines.clear();
    PosePresenter::loadBundledLines(m_lines);

    viewmodel::CorpusLoadResult external;
    if (useExternal) {
        external = viewmodel::CorpusLoader::loadDirectory(directory);
        PosePresenter::applyExternalLines(m_lines, external);
        for (const QString &warning : external.warnings) {
            qWarning() << "[PetController] 外部语料告警:" << warning;
        }
    }

    // 2) 问答重建：内置题库重新登记（loadBundled 会清表），外部问答随后追加
    if (m_dialogue != nullptr) {
        m_dialogue->loadBundled();
        if (useExternal) {
            QStringList warnings;
            const std::size_t added = m_dialogue->applyCorpus(external, &warnings);
            for (const QString &warning : warnings) {
                qWarning() << "[PetController] 外部问答跳过:" << warning;
            }
            qInfo() << "[PetController] 外部语料:" << external.filesOk() << "个文件 /"
                    << external.lineCount() << "条台词 /" << added << "道新增问答";
        }
    }

    // 说明：状态机侧按行序列（lineSerial）去重，无需手动失效；下一次 present 即用新语料。
    return external;
}

bool PetController::handleDoubleClick(core::Zone zone)
{
    Q_UNUSED(zone);
    if (lateNightWeak()) {
        return false; // 深夜虚弱：与单击一致，装死不响应
    }
    // 双击自带一次单击，养成已计过一次；这里只重置三连击，避免「双击 ×2」误触发三连击
    m_clickStreak = 0;
    m_lastClickMs = -1;
    m_presenter->present(
        m_sm.handle(core::Event::simple(core::EventType::DoubleClick, nowMs())));
    return true;
}

bool PetController::handleDragBegin()
{
    if (lateNightWeak()) {
        return false; // 深夜虚弱：不接受拖动（PetWindow 据此不移动窗口、不进拖拽态）
    }
    m_clickStreak = 0;
    m_presenter->present(m_sm.handle(core::Event::simple(core::EventType::DragStart, nowMs())));
    return true;
}

bool PetController::handleDragEnd()
{
    if (lateNightWeak()) {
        return false;
    }
    m_presenter->present(m_sm.handle(core::Event::simple(core::EventType::DragEnd, nowMs())));
    return true;
}

bool PetController::handleMenuAction(core::EventType type)
{
    if (lateNightWeak()) {
        return false; // 深夜虚弱：投喂 / 戳 / 夸夸一律无反应（含不涨养成）
    }
    m_presenter->present(m_sm.handle(core::Event::simple(type, nowMs())));
    applyGrowthForEvent(type);
    return true;
}

void PetController::reportSignIn()
{
    // 只广播交互，不再走 m_growth->applyInteraction：
    // 养成侧 Signin 数值已由 GrowthService::signIn() 落定，重复施加会双倍加心情。
    emit interactionOccurred(core::Interaction::Signin, nowMs());
}

void PetController::handleEvent(core::EventType type)
{
    m_presenter->present(m_sm.handle(core::Event::simple(type, nowMs())));
}

void PetController::presentGame(const QString &pose, const QString &sceneKey, int ttlMs)
{
    // 与 presentSpeak 的差别：无条件把结果交给 Presenter——pose 非空即会切立绘，
    // 即使该场景没有候选台词（Presenter 内 lineKey 为空时只切立绘）。
    const core::PoseResult result = m_sm.speak(
        pose.toStdString(), sceneKey.toStdString(), ttlMs,
        core::Event::simple(core::EventType::Tick, nowMs()), false);
    m_presenter->present(result);
}

void PetController::presentCelebration(const QString &pose, const QString &sceneKey, int ttlMs)
{
    // 只入队、不改当前姿态：由状态机在「停手满 kCelebrationIdleMs」后于 Tick 中兑现
    m_sm.deferCelebration(pose.toStdString(), sceneKey.toStdString(), core::Fx::None, ttlMs, true);
}

void PetController::handleKeywordHit(const QString &keyword)
{
    const std::string id = keyword.toStdString();
    // 立绘映射由 core/ChatRules.h 的 kKeywordPoses 决定（23 项，见 CHAT.md §4）：
    // 如 kyun→meme-kyun、smilepain→meme-smile-pain、deploy→work-deploy。
    // hug / cute / morning 既无立绘、meme.txt 里也没有对应台词 → 无任何可见表现，
    // 故直接跳过（热词录入的下拉里同样不提供这三项，避免「录了却没反应」）。
    const char *pose = core::keywordPose(id);
    if (pose == nullptr) {
        return;
    }
    // 关键词命中源自用户主动输入 → proactive=false，不受深夜静默/节流影响
    presentSpeak(pose, core::keywordSceneKey(id), static_cast<int>(core::kCuriousWindowMs), false);
}

void PetController::handleHotwordInput(const QString &text)
{
    if (m_chat == nullptr) {
        return;
    }
    // 显式录入（全局热键 / 菜单）：**不受 keyword_aware 被动监听开关限制**，
    // 用户主动录入即视为明确意图（理由见 ChatService::matchHotword 注释）
    const std::string id = m_chat->matchHotword(text);
    if (id.empty()) {
        return;
    }
    handleKeywordHit(QString::fromStdString(id));
}

void PetController::handleText(const QString &text)
{
    if (m_chat == nullptr) {
        return;
    }
    const std::string id = m_chat->matchText(text); // keyword_aware 关闭时恒为空
    if (id.empty()) {
        return;
    }
    handleKeywordHit(QString::fromStdString(id));
}

void PetController::setSuppressed(bool suppressed)
{
    m_sm.setSuppressed(suppressed);
}

void PetController::handleWorkState(core::WorkState state, double confidence)
{
    Q_UNUSED(confidence); // 置信度用于 WorkStateService 的阈值判定，表现层不再二次过滤

    // 状态未变：不做任何表现（既避免每 1s 重推，也避免打断正在进行的一次性表现）
    if (state == m_sm.workState()) {
        return;
    }
    m_presenter->present(
        m_sm.handle(core::Event::workStateChanged(static_cast<int>(state), nowMs())));
}

void PetController::handleWorkError()
{
    // 工作侧报错：一次性表现 failure，直接经状态机 → Presenter（不走台词节流）
    m_presenter->present(m_sm.handle(core::Event::simple(core::EventType::WorkError, nowMs())));
}

void PetController::handleMenuInteraction(core::MenuInteraction kind)
{
    // P10（docs/ARCHITECTURE.md 附录 D.3）：与 handleWorkState 同构的「不变则不动」语义——
    // 会话发起方（如 WorkService）可能在开始 / 结束、以及恢复时重复上报，重复推送会打断
    // 正在进行的一次性表现，故只在真的变化时才交给状态机。
    if (kind == m_sm.menuInteraction()) {
        return;
    }
    m_presenter->present(
        m_sm.handle(core::Event::menuInteractionChanged(static_cast<int>(kind), nowMs())));
}

void PetController::presentRecycleBinReminder(int itemCount)
{
    Q_UNUSED(itemCount); // 数量仅用于日志 / 托盘文案，立绘与台词不区分数量
    // 立绘激活 18：展示 sweep 立绘 + sweep.remind 清理提醒（台词见 assets/corpus，docs/CORPUS.md）
    presentGame(QStringLiteral("sweep"), QStringLiteral("sweep.remind"),
                static_cast<int>(core::kCuriousWindowMs));
}

void PetController::handleGameState(const core::GameCompanionSample &stable,
                                    const core::GameMilestoneSet &milestones, int specialScene,
                                    bool ownText)
{
    // EX1.4：与 handleWorkState 同构的「不变则不动」语义——采样为 200ms 高频档，
    // 若每轮都推立绘会与一次性表现/拖拽打架，故仅在**持续态或特殊场景变化**、
    // 或**有里程碑**时才交给状态机（状态机内部再按让位优先级与节流决定是否表现）。
    const bool changed = (stable.mood != m_sm.gameMood())
                         || (specialScene != m_sm.gameSpecialScene());
    if (!changed && !milestones.any()) {
        return;
    }
    m_presenter->present(m_sm.handle(core::Event::gameStateChanged(
        static_cast<int>(stable.mood), specialScene, milestones, nowMs(), ownText)));
}

void PetController::presentGameNotice(const QString &tone, const QString &text, int ttlMs)
{
    if (text.isEmpty()) {
        return;
    }
    // 面板打开 / 静默陪伴：不打断、不排队（下一次轮询会带来新通知）。
    if (m_sm.suppressed() || m_sm.gameCompanionSilent()) {
        return;
    }
    const char *pose = core::gameNoticePose(tone.toStdString());
    const core::PoseResult result =
        m_sm.speak(pose, "__notice", ttlMs,
                   core::Event::simple(core::EventType::Tick, nowMs()), false,
                   text.toStdString());
    m_presenter->present(result);
}

} // namespace whalepet
