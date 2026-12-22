#include "core/PetStateMachine.h"

#include "core/FestivalRules.h"
#include "core/GrowthRules.h"
#include "core/IdleRules.h"
#include "core/PoseCatalog.h"

#include <cstring>
#include <utility>

namespace whalepet::core {

namespace {
// 逗弄小剧场姿态保持时长
constexpr int kTeaseTtlMs = 1500;
// 长时间无输入的上下文姿态阈值以外的兜底
constexpr const char *kDefaultPose = "idle-cute";
// 工作状态播报的场景前缀（专注态静默的唯一豁免，见 makeLine）
constexpr const char *kWorkScenePrefix = "work.";
// 静息态的第二档（默认待机 → 等待），两档都参与节日换装
constexpr const char *kWaitingPose = "waiting";
// EX1.4 游戏里程碑主动播报的立绘保持时长（与既有一次性表现同量级）
constexpr int kGameMilestoneTtlMs = 2500;
// 延迟庆祝队列上限（成就 / 升级 / 任务完成 / 全成就各一条即可，超限丢最旧的）
constexpr std::size_t kCelebrationQueueMax = 4;

// 判定「鼠标交互事件」：深夜**虚弱**期间这类事件被整体忽略（角色装死）。
// 刻意不含 Tick（要推进窗口到期）与系统事件（升级 / 成就 / 工作态 / 游戏态 / 热词）。
bool isMouseInteractionEvent(EventType type)
{
    switch (type) {
    case EventType::Click:
    case EventType::DoubleClick:
    case EventType::TripleClick:
    case EventType::DragStart:
    case EventType::DragEnd:
    case EventType::Feed:
    case EventType::Tease:
    case EventType::Praise:
        return true;
    default:
        return false;
    }
}
} // namespace

PetStateMachine::PetStateMachine(IRandom *rng)
    : m_rng(rng)
{
    m_current.pose = kDefaultPose;
}

bool PetStateMachine::isNight(int hour)
{
    return hour >= kNightStartHour || hour < kNightEndHour;
}

void PetStateMachine::reset(std::int64_t nowMs)
{
    m_oneShotUntilMs = 0;
    m_pending.clear();           // 延迟庆祝队列随复位清空（避免旧会话的成就垫底重播）
    m_lastSpeechMs = -1000000;
    m_lastInputMs = nowMs;
    m_dragging = false;
    m_suppressed = false;
    m_lateNightClickCount = 0;   // 深夜独立阶段：点击计数 / 虚弱窗口随复位清空
    m_lateNightWeakUntilMs = 0;
    m_nextIdlePoolMs = 0;        // 日间待机小剧场重新武装
    m_sleepStartMs = 0;          // 睡眠循环复位
    m_workPool.reset();
    m_workPoolNextMs = 0;
    m_workState = WorkState::Unknown; // 感知状态随复位清空（上报方需重新上报，见 WorkStateService::reset）
    clearGameState();                 // 游戏陪玩态同理（见 GameCompanionService::reset）
    clearMenuInteraction();           // P10：菜单互动同理（会话发起方 WorkService 需重新上报）
    m_current = PoseResult{kDefaultPose, "", Fx::None, 0};
}

bool PetStateMachine::canSpeak(std::int64_t nowMs) const
{
    return (nowMs - m_lastSpeechMs) >= kSpeechGapMs;
}

void PetStateMachine::touchInput(std::int64_t nowMs)
{
    m_lastInputMs = nowMs;
    // 2026-10-04 重构：**移除深夜唤醒窗口**。用户操作只刷新「最后输入时刻」
    // （供挂机 / 思考 / 睡眠循环判定），不再影响深夜常驻立绘 ——
    // 深夜常驻恒为 daily-pajama，点击仅在 Click 分支累计计数（满阈值转虚弱）。
    // 这样也彻底消除了原「唤醒窗口跨时段泄漏」：窗口不再存在，跨 23:00 不会被上一时段的操作续期。
}

bool PetStateMachine::lateNightWeak(std::int64_t nowMs) const
{
    if (daySlotOf(m_hour) != DaySlot::LateNight) {
        return false; // 只有深夜才有「虚弱」之分
    }
    return m_lateNightWeakUntilMs > nowMs;
}

// 优先级（2026-10-04 二次修订；2026-10-11 P10 增补「菜单互动」档，见 docs/STATE-MACHINE.md §1.2）：
//   一次性事件（Tick 侧覆盖）> 深夜独立阶段（**最高常驻档**）> **菜单互动（P10）** > 工作态
//   > 睡眠循环（日间/傍晚）> 时段态（傍晚 night）> 满值特殊常驻（tail-swing）> 挂机态
//   > 游戏陪玩态 > 静息态
// 四条硬约束：
//   - **深夜最高优先级**：23:00–06:59 由深夜独立阶段整体接管，**覆盖菜单互动 / 工作态**等一切常驻态
//     （深夜不再因编程 / 会议 / 工作会话等切走立绘；播报同样被深夜静默，见 handle）；
//   - **菜单互动仅低于深夜**（P10 口径）：菜单触发的常驻互动（如工作会话）高于工作态与其余常驻档，
//     但让位于深夜（docs/ARCHITECTURE.md 附录 D.3）；
//   - **时段态优先于满值常驻**：傍晚不被 tail-swing 顶掉
//     （2026-10-04 修复：原「满值」块位于时段态之前，导致满值时深夜永不显示睡衣，见 docs/pitfalls/pP8/）；
//   - **深夜是独立阶段**：不参与任何随机立绘池（待机小剧场 / 睡眠循环 / 逗弄 / 满值），
//     常驻恒为 daily-pajama；点击**不切立绘**（仅累计 + 回应台词），
//     「点击累计 10 次 → meme-smile-pain 虚弱 20s」为唯一一次性立绘；
//     **虚弱期间连点击也不再响应**（见 handle 的鼠标交互早退）。
// 工作态为 Unknown（无感知数据）时完全跳过 → 行为与 P6 一致（零回归）。
// 菜单互动为 None（无菜单互动）时完全跳过 → 行为与 P10 之前一致（零回归）。
//
// 静息换装（docs/STATE-MACHINE.md §5.1）：走到最后一档待机链（默认待机 / 等待）时，
// 若当日命中节日则换成节日立绘。工作态（busy）、浏览 / 游戏 / 离开、深夜与思考都有
// 各自的立绘，不会进入这一档 —— 与参考项目「忙时情绪（含节日）一律让位」一致。
std::string PetStateMachine::contextPose(std::int64_t nowMs) const
{
    // 0) 深夜独立阶段（**最高优先级**）：深夜立绘是封闭集合 ——
    //    虚弱 meme-smile-pain > 空闲 daily-pajama（2026-10-04 起无「交互唤醒 night」态）。
    //    放在最前意味着它**覆盖菜单互动 / 工作态 / 睡眠循环 / 满值 / 挂机 / 游戏 / 静息**等一切常驻态。
    if (daySlotOf(m_hour) == DaySlot::LateNight) {
        return lateNightWeak(nowMs) ? kLateNightWeakPose : daySlotPoseOf(DaySlot::LateNight);
    }

    // 1) 菜单互动（P10「桌宠互动（菜单选项）」通道，docs/ARCHITECTURE.md 附录 D）：
    //    **仅低于深夜**，高于工作态与一切其余常驻档；None 时 menuInteractionPose() 返回 nullptr
    //    → 完全跳过（零回归）。Work 复用 work-* 立绘池（与感知工作态同源，池节奏在 Tick 侧推进）。
    if (const char *menuPose = menuInteractionPose(); menuPose != nullptr && poseExists(menuPose)) {
        return menuPose;
    }

    // 2) 工作态立绘（选图逻辑集中在 contextWorkPose，与工作态播报共用同一口径）：
    //    - 编程族（Coding / VibeCoding / Debugging）→ 常驻 `running`（P8）；
    //    - 其余工作态（Reading / Meeting）→ 从 work-* 立绘池取一张（P8，池见 WorkPosePool.h）；
    //    - 唯独 WorkState::Idle（在电脑前但未产出，对齐参考 idle）映射为默认待机立绘，
    //      放进下面的静息链，使节日换装得以生效。
    if (const char *pose = contextWorkPose(); pose != nullptr && poseExists(pose)) {
        return pose;
    }

    // 3) 长时间待机睡眠循环（日间/傍晚）：待机 >= 20min 时接管
    //    （深夜已在第 0 档整体接管，不会走到这里）。
    {
        const DaySlot idleSlot = daySlotOf(m_hour);
        if (idleSlot != DaySlot::LateNight && (nowMs - m_lastInputMs) >= kSleepIdleMs) {
            return sleepLoopPose(nowMs);
        }
    }

    // 4) 时段态（P8）：深夜已在第 0 档接管 → 此处只剩**傍晚**（18:00–22:59）→ night
    const DaySlot slot = daySlotOf(m_hour);
    if (slot != DaySlot::Day) {
        return daySlotPoseOf(slot);
    }

    // 5) 满值特殊常驻（2026-10-04）：心情与饱腹同时满 → 摇尾巴，持续到任一不满。
    //    **位置在时段态之后**（方案 A）：深夜 / 傍晚由时段态接管，本档只在日间可达。
    if (m_mood >= kMoodMax && m_satiety >= kSatietyMax) {
        return kVitalsFullPose;
    }

    // 5) 挂机态（离开 / 思考）
    const std::int64_t idle = nowMs - m_lastInputMs;
    if (idle >= kAfkMs) {
        return "afk";
    }
    if (idle >= kThinkingMs) {
        return "thinking";
    }

    // 6) 游戏陪玩态（EX1.4）：优先级低于工作态/时段/挂机态，仅高于静息态。
    //    Unknown 时 gameMoodPose 返回 nullptr → 完全跳过（零回归）。
    if (const char *gamePose = gameMoodPose(m_gameMood);
        gamePose != nullptr && poseExists(gamePose)) {
        return gamePose;
    }

    // 7) 静息态（默认待机 / 等待）：命中节日则换装
    const char *festival = festivalPoseOf(nowMs);
    if (festival != nullptr && poseExists(festival)) {
        return festival;
    }
    return (idle >= kWaitingMs) ? kWaitingPose : kDefaultPose;
}

bool PetStateMachine::workPoolActive() const
{
    // P10：池有两个来源 —— 感知工作态（busy 且非编程族）与菜单互动 Work（工作会话）。
    // 两者共享同一份池与同一 60s 节奏（docs/ARCHITECTURE.md 附录 D.3）。
    return workStateUsesPool(m_workState) || menuInteractionUsesWorkPool(m_menuInteraction);
}

void PetStateMachine::advanceWorkPool(std::int64_t nowMs)
{
    if (!workPoolActive()) {
        m_workPoolNextMs = 0; // 退出池态：下次进入时重新从第一张起轮
        return;
    }
    if (m_workPoolNextMs == 0) {
        m_workPool.next();
        m_workPoolNextMs = nowMs + kWorkPoseDwellMs;
        return;
    }
    if (nowMs >= m_workPoolNextMs) {
        m_workPool.next();
        m_workPoolNextMs = nowMs + kWorkPoseDwellMs;
    }
}

const char *PetStateMachine::contextWorkPose() const
{
    if (m_workState == WorkState::Unknown) {
        return nullptr; // 无感知数据：完全跳过（零回归）
    }
    if (workStateIsCoding(m_workState)) {
        return kCodingPose; // 编程族 → 常驻 running
    }
    if (workStateUsesPool(m_workState)) {
        return m_workPool.current(); // busy 非编程族 → work-* 池
    }
    const char *pose = workStatePose(m_workState);
    if (pose == nullptr) {
        return nullptr;
    }
    // Idle（在电脑前但未产出）映射为默认待机立绘 → 交回静息链，使节日换装生效
    if (!workStateIsBusy(m_workState) && std::strcmp(pose, kDefaultPose) == 0) {
        return nullptr;
    }
    return pose;
}

const char *PetStateMachine::menuInteractionPose() const
{
    // P10（docs/ARCHITECTURE.md 附录 D.3）：菜单互动是「仅低于深夜」的常驻档。
    // None（默认）→ nullptr：完全跳过，行为与 P10 之前一致（零回归）。
    switch (m_menuInteraction) {
    case MenuInteraction::Work:
        // 工作会话：复用 work-* 立绘池（与感知工作态同源；池尚未取过任何一张时
        // 返回池首张，见 WorkPosePool::current()）。
        return m_workPool.current();
    case MenuInteraction::None:
        break;
    }
    return nullptr;
}

void PetStateMachine::advanceIdle(std::int64_t nowMs)
{
    const DaySlot slot = daySlotOf(m_hour);
    const std::int64_t idle = nowMs - m_lastInputMs;

    // 深夜独立阶段（2026-10-04）：离开深夜即清空「点击计数 / 虚弱窗口」，跨时段不残留
    if (slot != DaySlot::LateNight) {
        m_lateNightClickCount = 0;
        m_lateNightWeakUntilMs = 0;
    }

    // 睡眠循环计时：日间 / 傍晚 + 待机 >= 20min 才生效；其余情况复位（含深夜停止循环）
    const bool sleepActive = (slot == DaySlot::Day || slot == DaySlot::Evening)
                             && idle >= kSleepIdleMs;
    if (!sleepActive) {
        m_sleepStartMs = 0;
    } else if (m_sleepStartMs == 0) {
        m_sleepStartMs = nowMs;
    }

    // 日间待机小剧场池：仅日间、静息（尚未升级为 thinking/afk）、非拖拽 / 面板抑制 /
    // 睡眠 / 工作忙态 / **菜单互动（P10：工作会话期间不插播小剧场）** / 游戏陪玩。
    // 与「当前是否正处于一次性表现」解耦：后者只暂停触发，
    // 但**不重置 15s 周期**，保证节奏严格为「每 15s 播一张，维持 3s」。
    // 注：一旦待机进入 thinking（60s）/ afk（180s），立绘表达其"心境"，小剧场让位。
    const bool contextEligible = (slot == DaySlot::Day) && idle < kThinkingMs && !m_dragging
                                 && !m_suppressed && !sleepActive
                                 && !workStateIsBusy(m_workState)
                                 && m_menuInteraction == MenuInteraction::None
                                 && m_gameMood == GameMood::Unknown;
    if (!contextEligible) {
        m_nextIdlePoolMs = 0; // 离开日间静息上下文：重新武装（下次满足时重新计时）
        return;
    }
    if (m_oneShotUntilMs != 0) {
        return; // 正在表现中：保持周期计时不变
    }
    if (m_nextIdlePoolMs == 0) {
        m_nextIdlePoolMs = nowMs + kIdlePoolIntervalMs;
        return;
    }
    if (nowMs >= m_nextIdlePoolMs) {
        const char *pose = pickIdlePoolPose();
        if (pose != nullptr) {
            // 纯立绘表现：scene 留空，避免产生无对应语料的台词批次
            Event e = Event::simple(EventType::Tick, nowMs);
            applyOneShot(pose, "", Fx::None, static_cast<int>(kIdlePoolHoldMs), e, false);
        }
        m_nextIdlePoolMs = nowMs + kIdlePoolIntervalMs;
    }
}

const char *PetStateMachine::sleepLoopPose(std::int64_t nowMs) const
{
    if (m_sleepStartMs <= 0) {
        return kSleepPose;
    }
    const std::int64_t cycle = kSleepHoldMs + kSleepStretchHoldMs;
    const std::int64_t phase = (nowMs - m_sleepStartMs) % cycle;
    return (phase < kSleepHoldMs) ? kSleepPose : kSleepStretchPose;
}

const char *PetStateMachine::pickIdlePoolPose()
{
    const std::size_t count = idlePoolEligibleCount(m_affinity);
    if (count == 0) {
        return nullptr;
    }
    std::size_t index = 0;
    if (m_rng != nullptr) {
        const int raw = m_rng->nextInt(static_cast<int>(count));
        if (raw > 0) {
            index = static_cast<std::size_t>(raw) % count;
        }
    }
    return kIdlePoolPoses[index];
}

PoseResult PetStateMachine::fallback(std::int64_t nowMs) const
{
    const std::string pose = contextPose(nowMs);
    return PoseResult{pose, "", Fx::None, 0};
}

std::string PetStateMachine::makeLine(const std::string &scene, const Event &event, bool proactive)
{
    if (scene.empty()) {
        return {};
    }
    // 用户交互（proactive=false）永不节流：一次操作必须有一次回应。
    // 「连点不刷屏」由 Presenter 的「序号去重 + 流式打断（最后一次为准）」保证，
    // 而不是靠吞掉用户的后续操作（见 docs/ROADMAP-P2.md 增补 §B）。
    if (!proactive) {
        return scene;
    }
    // 深夜静默（可经设置项 night_quiet 关闭）：仅抑制「主动」发言，用户主动交互仍可回应
    if (m_nightQuiet && isNight(m_hour)) {
        return {};
    }
    // 面板打开时不主动打断
    if (m_suppressed) {
        return {};
    }
    // 特殊场景「静默陪伴」（EX1.4，docs/ROADMAP-ex1.md §2.5）：CG / 影片 / 专用场景 / 对话演出中
    // 一律不主动播报（含里程碑），仅保留立绘与既有点击交互；离开后自动恢复。
    if (gameCompanionSilent()) {
        return {};
    }
    // 工作态专注期主动静默（P7，docs/PLUGIN-ARCHITECTURE.md §6.2）：
    // 唯一豁免是工作状态自身的播报（work.*），否则「状态显著变化时出现」会被自己静默掉。
    if (workStateIsFocus(m_workState) && scene.compare(0, 5, kWorkScenePrefix) != 0) {
        return {};
    }
    // 台词节流：只约束主动说话，且只有主动说话消耗额度
    if (!canSpeak(event.nowMs)) {
        return {};
    }
    m_lastSpeechMs = event.nowMs;
    return scene;
}

PoseResult PetStateMachine::compose(const std::string &pose, const std::string &scene, Fx fx,
                                    int ttlMs, const Event &event, bool proactive)
{
    // 立绘不存在时退化为通用好奇表情，避免出现空白
    const std::string safePose = poseExists(pose.c_str()) ? pose : std::string("curious");

    PoseResult result;
    result.pose = safePose;
    result.lineKey = makeLine(scene, event, proactive);
    result.fx = fx;
    result.ttlMs = ttlMs;
    // 序号只在「真有新表现」时自增：Presenter 据此去重，
    // 使「每 tick 重放缓存态」不再重复播特效与台词。
    if (fx != Fx::None) {
        result.fxSerial = ++m_fxSerial;
    }
    if (!result.lineKey.empty()) {
        result.lineSerial = ++m_lineSerial;
    }
    return result;
}

void PetStateMachine::applyOneShot(const std::string &pose, const std::string &scene, Fx fx,
                                   int ttlMs, const Event &event, bool proactive)
{
    m_current = compose(pose, scene, fx, ttlMs, event, proactive);
    m_oneShotUntilMs = (ttlMs > 0) ? (event.nowMs + ttlMs) : 0;
}

void PetStateMachine::deferCelebration(const std::string &pose, const std::string &scene, Fx fx,
                                       int ttlMs, bool proactive)
{
    if (pose.empty() && scene.empty()) {
        return; // 无内容可播
    }
    // 去重：同一条表现已在队列里就不再入队（批量解锁 39 项 / 同帧重复上报只播一次）
    for (const PendingCelebration &pending : m_pending) {
        if (pending.pose == pose && pending.scene == scene) {
            return;
        }
    }
    if (m_pending.size() >= kCelebrationQueueMax) {
        m_pending.erase(m_pending.begin()); // 有界队列：丢最旧的，保证不会无限堆积
    }
    PendingCelebration pending;
    pending.pose = pose;
    pending.scene = scene;
    pending.fx = fx;
    pending.ttlMs = ttlMs;
    pending.proactive = proactive;
    m_pending.push_back(std::move(pending));
}

void PetStateMachine::flushCelebration(std::int64_t nowMs)
{
    if (m_pending.empty()) {
        return;
    }
    // 三条硬条件：不打断拖拽表现 / 不打断正在播的一次性姿态 / 停手满 3s
    if (m_dragging || m_oneShotUntilMs != 0 || (nowMs - m_lastInputMs) < kCelebrationIdleMs) {
        return;
    }

    // 兑现队首一条；后续条目等下一次「无一次性姿态且仍空闲」的 Tick 自然接续
    PendingCelebration pending = std::move(m_pending.front());
    m_pending.erase(m_pending.begin());
    applyOneShot(pending.pose, pending.scene, pending.fx, pending.ttlMs,
                 Event::simple(pending.type, nowMs), pending.proactive);
}

PoseResult PetStateMachine::handle(const Event &event)
{
    // 深夜虚弱（2026-10-04）：**角色不再响应鼠标** —— 鼠标交互事件整体忽略：
    // 不换立绘、不播台词、不累加点击计数，也**不刷新唤醒窗口**（因此 20s 后直接回睡衣，
    // 而不是被后续点击不断续期）。Tick 不受影响，虚弱窗口照常到期回落到常驻链。
    if (isMouseInteractionEvent(event.type) && lateNightWeak(event.nowMs)) {
        return m_current;
    }

    switch (event.type) {
    case EventType::Tick: {
        // 一次性姿态到期 → 回落到上下文态
        if (m_oneShotUntilMs > 0 && event.nowMs >= m_oneShotUntilMs) {
            m_oneShotUntilMs = 0;
            m_current = fallback(event.nowMs);
        }

        // 2026-11-14：延迟庆祝兑现（成就 / 任务完成 / 升级）。
        // 放在此处：一次性姿态已到期回收、交互反馈已完整播完；兑现后
        // `m_oneShotUntilMs != 0`，下方上下文刷新与待机小剧场自然让位。
        flushCelebration(event.nowMs);

        // 闲置行为推进（日间待机小剧场池 / 睡眠循环计时）；可能产生一次性表现，
        // 若产生则下方 `m_oneShotUntilMs == 0` 判定为假，不再被上下文覆盖。
        advanceIdle(event.nowMs);

        // 无一次性姿态时按上下文刷新（时段/挂机变化会在此反映）
        if (m_oneShotUntilMs == 0 && !m_dragging) {
            // 工作立绘池的轮转节奏在**刷新上下文之前**推进，
            // 保证「到点换一张」与本 tick 的立绘输出是同一张（不多延迟一个 tick）。
            advanceWorkPool(event.nowMs);
            m_current = fallback(event.nowMs);

            // 待机小剧场：低概率逗弄（深夜独立阶段不参与随机池 → 深夜不触发；
            // 短路判定放在 next01() 之前，日间仍消费同一 rng 序列，既有测试不受影响）
            if (!m_suppressed && m_rng != nullptr
                && daySlotOf(m_hour) != DaySlot::LateNight
                && m_rng->next01() < kTeaseChance) {
                m_current = compose("teasing", "idle.tease", Fx::None, kTeaseTtlMs, event, true);
                m_oneShotUntilMs = event.nowMs + kTeaseTtlMs;
            }
        }
        return m_current;
    }

    case EventType::Clock: {
        const DaySlot prevSlot = daySlotOf(m_hour);
        if (event.hour >= 0) {
            m_hour = event.hour;
        }
        // 跨时段（2026-10-04 重构）：**检测到即立即刷新** —— 不再等后续 Tick。
        //   - 清空上一时段的深夜态（点击计数 / 虚弱窗口），避免跨时段残留；
        //   - 中断未到期的一次性姿态并立刻按新时段重算常驻立绘，
        //     消除「进入深夜后仍停留在上一时段立绘（最长 60s）」的延迟。
        if (daySlotOf(m_hour) != prevSlot) {
            if (daySlotOf(m_hour) != DaySlot::LateNight) {
                m_lateNightClickCount = 0;
                m_lateNightWeakUntilMs = 0;
            }
            if (!m_dragging) {
                m_oneShotUntilMs = 0;
                m_current = fallback(event.nowMs);
            }
            return m_current;
        }
        if (m_oneShotUntilMs == 0 && !m_dragging) {
            m_current = fallback(event.nowMs);
        }
        return m_current;
    }

    case EventType::IdleTimeout: {
        touchInput(event.nowMs - kAfkMs); // 直接置为已挂机
        if (m_oneShotUntilMs == 0) {
            m_current = fallback(event.nowMs);
        }
        return m_current;
    }

    case EventType::DragStart: {
        touchInput(event.nowMs);
        m_dragging = true;
        m_oneShotUntilMs = 0;
        m_current = compose("pick-up", "drag.pickup", Fx::None, 0, event, false);
        return m_current;
    }

    case EventType::DragEnd: {
        touchInput(event.nowMs);
        m_dragging = false;
        m_oneShotUntilMs = 0;
        m_current = fallback(event.nowMs);
        return m_current;
    }

    case EventType::Click: {
        touchInput(event.nowMs);
        // 区域 → 立绘 / 台词（既有映射；深夜抑制换立绘时仍需其中的台词场景）
        std::string pose = "curious";
        std::string scene = "click.body";
        switch (event.zone) {
        case Zone::Head:
            pose = "react-head";
            scene = "click.head";
            break;
        case Zone::Belly:
            pose = "react-belly";
            scene = "click.belly";
            break;
        case Zone::Tail:
            pose = "react-tail";
            scene = "click.tail";
            break;
        case Zone::Body:
        case Zone::None:
        default:
            break;
        }

        // 深夜独立阶段（2026-10-04 重构）：点击**不参与任何随机池，也不切换立绘**。
        //   - 仅累计点击；达 kLateNightWeakClickCount 次 → 虚弱立绘 meme-smile-pain
        //     保持 20s + 虚弱台词（proactive=false：用户主动交互，深夜静默不拦）；触发后计数清零；
        //   - 未达阈值（一轮 < 10 次）：常驻立绘保持不变（daily-pajama），
        //     只回应台词、不产生新姿态（借 compose 走台词规则并分配序号，不动 m_oneShotUntilMs）。
        if (daySlotOf(m_hour) == DaySlot::LateNight) {
            ++m_lateNightClickCount;
            if (m_lateNightClickCount >= kLateNightWeakClickCount) {
                m_lateNightClickCount = 0;
                m_lateNightWeakUntilMs = event.nowMs + kLateNightWeakHoldMs;
                applyOneShot(kLateNightWeakPose, kLateNightWeakScene, Fx::None,
                             static_cast<int>(kLateNightWeakHoldMs), event, false);
                return m_current;
            }
            m_current = compose(m_current.pose, scene, Fx::None, m_current.ttlMs, event, false);
            return m_current;
        }

        applyOneShot(pose, scene, Fx::None, static_cast<int>(kCuriousWindowMs), event, false);
        return m_current;
    }

    case EventType::DoubleClick:
        // EX9：双击是独立的「亲昵」表现（wink + 台词），与三连击（star + 粒子）区分。
        // 只做表现，不参与养成计数——双击在 Qt 事件序列里已经先产生过一次 Click。
        touchInput(event.nowMs);
        applyOneShot("wink", "click.double", Fx::Heart,
                     static_cast<int>(kCuriousWindowMs), event, false);
        return m_current;

    case EventType::TripleClick:
        touchInput(event.nowMs);
        applyOneShot("star", "click.triple", Fx::Particle,
                     static_cast<int>(kSuccessWindowMs), event, false);
        return m_current;

    case EventType::Feed:
        touchInput(event.nowMs);
        applyOneShot("eat", "menu.feed", Fx::None,
                     static_cast<int>(kSuccessWindowMs), event, false);
        return m_current;

    case EventType::Tease:
        touchInput(event.nowMs);
        applyOneShot("angry", "menu.tease", Fx::None,
                     static_cast<int>(kSuccessWindowMs), event, false);
        return m_current;

    case EventType::Praise:
        touchInput(event.nowMs);
        applyOneShot("blush", "menu.praise", Fx::Heart,
                     static_cast<int>(kCuriousWindowMs), event, false);
        return m_current;

    case EventType::LevelUp:
        // 2026-11-14：升级 / 成就 / 任务完成统一走**延迟庆祝**（见 deferCelebration）。
        // 这三类事件几乎都由同一次用户交互派生，立即 applyOneShot 会把刚写入的
        // 交互姿态（react-* / wink / star）直接覆盖掉，用户看不到交互反馈。
        deferCelebration("levelup", "evt.levelup", Fx::Star,
                         static_cast<int>(kSuccessWindowMs) + 1000, true);
        return m_current;

    case EventType::AchievementUnlocked:
        deferCelebration("achievement", "evt.achievement", Fx::Star, 3000, true);
        return m_current;

    case EventType::QuestDone:
        // 每日任务完成（2026-10-04）：显示 daily-done，维持 5s 后回落常驻立绘
        deferCelebration(kDailyDonePose, "evt.quest", Fx::None,
                         static_cast<int>(kDailyDoneTtlMs), true);
        return m_current;

    case EventType::WorkError:
        // 工作侧报错（ACP/宿主显式信号）：显示 failure，一次性表现后回落上下文常驻
        applyOneShot(kWorkErrorPose, "work.error", Fx::None,
                     static_cast<int>(kWorkErrorTtlMs), event, true);
        return m_current;

    case EventType::WorkStateChanged: {
        // P7 工作状态：优先级位于一次性事件之下、时段态与挂机态之上（见 contextPose）。
        // event.workState < 0 视为 Unknown（无数据）→ 立即退出工作态分支，行为回到 P6。
        const WorkState next = (event.workState < 0) ? WorkState::Unknown
                                                   : static_cast<WorkState>(event.workState);
        const bool changed = (next != m_workState);
        m_workState = next;

        // P10：菜单互动（工作会话）期间由会话独占表现 —— 感知工作态**只记录不表现**：
        // 不覆盖立绘、不播报，也不重置会话的池节奏（菜单互动优先级仅低于深夜、高于工作态，
        // 见 contextPose 第 1 档与 docs/ARCHITECTURE.md 附录 D.3）。
        if (m_menuInteraction != MenuInteraction::None) {
            return m_current;
        }

        // P8：工作态切换时重置立绘池节奏 —— 新状态立即取一张（编程族直接 running）。
        // 这一条同时是 **ACP 联动的落点**：ACP 显式信号经 WorkStateService::applyExternalState
        // 覆盖工作态后，同样走本事件（见 docs/STATE-MACHINE.md §1.3）。
        if (changed) {
            m_workPoolNextMs = 0;
        }

        // 「不打断」：一次性姿态未过期或正在拖拽时，不覆盖当前立绘、也不播报
        // （工作态仍然被记下，待一次性姿态到期后由 fallback 自然生效）
        const bool busy = (m_oneShotUntilMs > 0) || m_dragging;
        if (!busy) {
            advanceWorkPool(event.nowMs);
            m_current = fallback(event.nowMs);
        }

        // 状态显著变化 → 播报一句：走 proactive 的深夜静默 / 面板抑制 / ≥6s 节流规则，
        // 但**不受专注态静默限制**（work.* 场景是唯一豁免，见 makeLine）。
        // P8：播报立绘与常驻立绘同源（contextWorkPose），避免「编程时闪一下 work-ram」。
        // 2026-10-04：**深夜最高优先级** —— 深夜连播报也跳过，否则 work-* 立绘会闪现一帧
        // （常驻链已由 contextPose 第 0 档接管为深夜立绘）。
        if (changed && !busy && next != WorkState::Unknown
            && daySlotOf(m_hour) != DaySlot::LateNight) {
            const char *pose = contextWorkPose();
            const char *scene = workStateScene(next);
            if (pose != nullptr && scene != nullptr) {
                applyOneShot(pose, scene, Fx::None, 0, event, true);
            }
        }
        return m_current;
    }

    case EventType::MenuInteractionChanged: {
        // P10「桌宠互动（菜单选项）」通道（docs/ARCHITECTURE.md 附录 D.3）：
        // 优先级**仅低于深夜**（见 contextPose 第 1 档），高于工作态与一切其余常驻档。
        // event.menuInteraction < 0 视为 None（退出互动）→ 立即退出本档，行为回到 P10 之前。
        const MenuInteraction next =
            (event.menuInteraction < 0) ? MenuInteraction::None
                                        : static_cast<MenuInteraction>(event.menuInteraction);
        const bool changed = (next != m_menuInteraction);
        m_menuInteraction = next;

        // 进入 / 切换工作会话：立即取一张池立绘（与工作态切换同口径；池与感知工作态共享）
        if (changed && menuInteractionUsesWorkPool(next)) {
            m_workPoolNextMs = 0;
        }

        // 「不打断」：一次性姿态未过期或正在拖拽时，不覆盖当前立绘、也不播报
        // （互动态仍被记下，待一次性姿态到期后由 fallback 自然生效）
        const bool busy = (m_oneShotUntilMs > 0) || m_dragging;
        if (!busy) {
            advanceWorkPool(event.nowMs);
            m_current = fallback(event.nowMs);
        }

        // 进入（非 None）或切换时播报一句：走 proactive 的深夜静默 / 面板抑制 / ≥6s 节流规则。
        // 深夜不播报（深夜最高优先级，与工作态同口径，见 WorkStateChanged 分支）。
        if (changed && !busy && next != MenuInteraction::None
            && daySlotOf(m_hour) != DaySlot::LateNight) {
            const char *pose = menuInteractionPose();
            const char *scene = menuInteractionScene(next);
            if (pose != nullptr && scene != nullptr) {
                applyOneShot(pose, scene, Fx::None, 0, event, true);
            }
        }
        return m_current;
    }

    case EventType::GameStateChanged: {
        // EX1.4 游戏陪玩：优先级**最低**（contextPose 第 4 档，仅高于静息态）。
        // event.gameMood < 0 视为 Unknown（无陪玩数据）→ 立即退出游戏分支，行为回到 EX1 前。
        m_gameMood = (event.gameMood < 0) ? GameMood::Unknown
                                         : static_cast<GameMood>(event.gameMood);
        m_gameSpecialScene = event.gameSpecialScene;

        // P10：菜单互动（工作会话）期间由会话独占表现 —— 陪玩态只记录、不做里程碑播报
        // （菜单互动优先级仅低于深夜、高于陪玩态，见 contextPose 第 1 / 7 档）。
        if (m_menuInteraction != MenuInteraction::None) {
            return m_current;
        }

        // 「不打断」：一次性姿态未过期或正在拖拽时，不覆盖当前立绘、也不播报
        // （陪玩态仍被记下，待一次性姿态到期后由 fallback 自然生效）
        const bool busy = (m_oneShotUntilMs > 0) || m_dragging;
        if (!busy) {
            m_current = fallback(event.nowMs);
        }

        // 仅**高置信度里程碑**（升级/BOSS/濒死/恢复/通关）主动播报；静默陪伴期间一律不播报。
        // 其余状态变化只由立绘体现，等用户交互时再说话——遵循「不打扰」（§2.5）。
        if (!busy && event.gameMilestones.any() && !gameCompanionSilent()) {
            const char *pose = gameMilestonePose(event.gameMilestones);
            const char *scene = gameMilestoneScene(event.gameMilestones);
            // EX15：外部源自述文本时只切立绘（文本由 notices 提供，避免与本地说法重复）。
            const std::string lineScene = event.gameOwnText ? std::string() : std::string(scene ? scene : "");
            if (pose != nullptr) {
                const Fx fx = event.gameMilestones.clear ? Fx::Star : Fx::None;
                applyOneShot(pose, lineScene, fx, kGameMilestoneTtlMs, event, true);
            }
        }
        return m_current;
    }

    case EventType::KeywordHit: {
        touchInput(event.nowMs);
        std::string pose = "meme-omg";
        if (!event.keyword.empty()) {
            const std::string candidate = "meme-" + event.keyword;
            if (poseExists(candidate.c_str())) {
                pose = candidate;
            }
        }
        // P8：热词命中的工作向立绘（work-deadline / work-boss / work-deploy / work-review …）
        // 记入工作立绘池的「最近」，使随后的池轮转避开刚出现过的这一张。
        m_workPool.note(pose.c_str());
        applyOneShot(pose, "meme." + event.keyword, Fx::None,
                     static_cast<int>(kCuriousWindowMs), event, true);
        return m_current;
    }
    }

    return m_current;
}

PoseResult PetStateMachine::speak(const std::string &pose, const std::string &scene, int ttlMs,
                                  const Event &event, bool proactive,
                                  const std::string &lineText)
{
    touchInput(event.nowMs);
    // P8：热词 / 外部播报指定的立绘若属工作池成员，记入「最近」，
    // 使随后的工作池轮转避开它（热词与工作池的联动落点，见 docs/STATE-MACHINE.md §1.3）。
    m_workPool.note(pose.c_str());
    if (pose.empty()) {
        // 不改立绘：仅借 compose 走一遍节流/静默规则并分配台词序号，姿态保持上下文态。
        m_current = compose(contextPose(event.nowMs), scene, Fx::None, 0, event, proactive);
    } else {
        applyOneShot(pose, scene, Fx::None, ttlMs, event, proactive);
    }
    // EX15：外部文本直出。文本非空但 scene 为空时补一个稳定 key，保证序号分配与去重成立。
    if (!lineText.empty()) {
        m_current.lineText = lineText;
        if (m_current.lineKey.empty()) {
            m_current.lineKey = "__notice";
            m_current.lineSerial = ++m_lineSerial;
        }
    }
    return m_current;
}

} // namespace whalepet::core
