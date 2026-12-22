#include "view/SettingsDialog.h"

#include "contextapi/ContextApiService.h" // P12：令牌重新生成
#include "minigame/MiniGameRegistry.h"
#include "model/Database.h"
#include "model/SettingsRepo.h"
#include "view/ContentPanel.h"
#include "view/PoseView.h"
#include "viewmodel/CorpusLoader.h" // EX10：语料库统计 / 追加 / 导入
#include "viewmodel/WorkService.h" // P10：工作台时长预设（设置项与工作台面板共用同一真源）

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDebug>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonObject>
#include <QStandardPaths>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QHideEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QShowEvent>
#include <QSpinBox>
#include <QTabWidget>
#include <QTableWidget>
#include <QVBoxLayout>

namespace whalepet {

SettingsDialog::SettingsDialog(model::Database *db, viewmodel::AchievementService *achievement,
                               viewmodel::QuestService *quest, viewmodel::SigninService *signin,
                               MiniGameRegistry *miniGames, QWidget *parent)
    : QDialog(parent)
    , m_db(db)
    , m_miniGames(miniGames)
{
    // 构造期间构建控件会触发 toggled/valueChanged，先抑制持久化，末尾 reload() 统一放开
    m_loading = true;

    setWindowTitle(QStringLiteral("鲸鱼娘 · 设置"));
    setModal(false);
    setMinimumSize(460, 520);

    auto *tabs = new QTabWidget(this);
    // EX9（B7）：原「陪伴表现」页过载（8 开关 + 尺寸 + 手感 + 预设对话 + 工作台），
    // 按「外观互动 / 内容服务」拆成两页；控件与落库逻辑不变，只调整信息架构。
    tabs->addTab(buildAppearanceTab(), QStringLiteral("外观与互动"));
    tabs->addTab(buildContentTab(), QStringLiteral("内容与服务"));
    // EX10：语料库（外部 JSON 目录 + 手动新增 + 导入）
    tabs->addTab(buildCorpusTab(), QStringLiteral("语料库"));
    // EX7：智能感知与外部接入（工作状态感知 / 本地 Context API / ACP / IDE 信号；
    // 由右键菜单开关迁入，按功能独立成页）
    tabs->addTab(buildSensingTab(), QStringLiteral("智能感知"));

    // 日常 / 成就墙 / 成长日记：复用 ContentPanel 的三个页面（内嵌进本面板）
    m_content = new ContentPanel(achievement, quest, signin, db, this);
    connect(m_content, &ContentPanel::signInRequested, this, &SettingsDialog::signInRequested);
    connect(m_content, &ContentPanel::questClaimRequested, this,
            &SettingsDialog::questClaimRequested);
    m_content->embedInto(tabs);

    tabs->addTab(buildMiniGameTab(), QStringLiteral("小游戏"));
    // P9-B：外部进程插件（MCP Server）只读状态展示
    tabs->addTab(buildProcessPluginTab(), QStringLiteral("外部插件"));
    tabs->addTab(buildDataTab(), QStringLiteral("数据与重置"));

    auto *root = new QVBoxLayout(this);
    root->addWidget(tabs);

    auto *close = new QPushButton(QStringLiteral("关闭"), this);
    connect(close, &QPushButton::clicked, this, &QDialog::hide);
    root->addWidget(close);

    reload();
}

QWidget *SettingsDialog::buildAppearanceTab()
{
    auto *page = new QWidget;
    auto *outer = new QVBoxLayout(page);

    auto *box = new QGroupBox(QStringLiteral("陪伴表现"), page);
    auto *form = new QFormLayout(box);

    const auto addToggle = [this, box, form](const QString &text, QCheckBox *&slot) {
        auto *cb = new QCheckBox(text, box);
        connect(cb, &QCheckBox::toggled, this, [this](bool) { persist(); });
        form->addRow(cb);
        slot = cb;
    };

    addToggle(QStringLiteral("显示桌宠"), m_petEnabled);
    addToggle(QStringLiteral("台词气泡"), m_bubbleEnabled);
    addToggle(QStringLiteral("粒子 / 特效"), m_particlesEnabled);
    addToggle(QStringLiteral("关键词感知（梗表情）"), m_keywordAware);
    addToggle(QStringLiteral("深夜静默（23:00–05:59 不主动发言）"), m_nightQuiet);
    addToggle(QStringLiteral("拖拽惯性"), m_dragInertia);
    addToggle(QStringLiteral("回收站清理提醒（sweep）"), m_recycleBinReminder);
    addToggle(QStringLiteral("随机闪现（每 2–8 分钟换一次位置）"), m_flickerEnabled);
    addToggle(QStringLiteral("鲸鱼娘的日记本（每日空闲 100 秒后写一次）"), m_diaryEnabled);
    if (m_diaryEnabled != nullptr) {
        m_diaryEnabled->setToolTip(
            QStringLiteral("开启后每天最多触发一次：空闲 100 秒时打开记事本，由外部 KeyboardInputEmulator 输入日记，完成后落盘到 <数据目录>/diary/"));
    }

    auto *diaryRow = new QWidget(box);
    auto *diaryRowLayout = new QHBoxLayout(diaryRow);
    diaryRowLayout->setContentsMargins(0, 0, 0, 0);
    diaryRowLayout->setSpacing(6);
    m_diaryEmulatorPath = new QLineEdit(diaryRow);
    m_diaryEmulatorPath->setPlaceholderText(
        QStringLiteral("KeyboardInputEmulator.exe 或 launch.py（留空 = 自动查找 tools/）"));
    connect(m_diaryEmulatorPath, &QLineEdit::editingFinished, this, [this]() { persist(); });
    diaryRowLayout->addWidget(m_diaryEmulatorPath);
    auto *diaryBrowse = new QPushButton(QStringLiteral("浏览…"), diaryRow);
    connect(diaryBrowse, &QPushButton::clicked, this, [this] {
        const QString file = QFileDialog::getOpenFileName(
            this, QStringLiteral("选择 KeyboardInputEmulator"),
            m_diaryEmulatorPath->text(),
            QStringLiteral("可执行程序或启动脚本 (*.exe *.py *.cmd *.bat);;所有文件 (*)"));
        if (!file.isEmpty()) {
            m_diaryEmulatorPath->setText(file);
            persist();
        }
    });
    diaryRowLayout->addWidget(diaryBrowse);
    form->addRow(QStringLiteral("外部输入工具"), diaryRow);

    m_poseSize = new QSpinBox(box);
    m_poseSize->setRange(PoseView::kMinDisplaySize, PoseView::kMaxDisplaySize);
    m_poseSize->setSingleStep(20);
    m_poseSize->setSuffix(QStringLiteral(" px"));
    connect(m_poseSize, &QSpinBox::valueChanged, this, [this](int) { persist(); });
    form->addRow(QStringLiteral("立绘尺寸"), m_poseSize);

    outer->addWidget(box);

    // ---- EX9：交互手感（贴边阈值 / 打字速度 / 气泡停留）----
    auto *feelBox = new QGroupBox(QStringLiteral("交互手感"), page);
    auto *feelForm = new QFormLayout(feelBox);

    m_edgeSnapPx = new QSpinBox(feelBox);
    m_edgeSnapPx->setRange(0, 100);
    m_edgeSnapPx->setSingleStep(5);
    m_edgeSnapPx->setSuffix(QStringLiteral(" px"));
    m_edgeSnapPx->setSpecialValueText(QStringLiteral("关闭贴边"));
    m_edgeSnapPx->setToolTip(
        QStringLiteral("窗口距屏幕边框多少像素内判定为贴合（0 = 关闭贴边，不吸附、不换探头立绘）"));
    connect(m_edgeSnapPx, &QSpinBox::valueChanged, this, [this](int) { persist(); });
    feelForm->addRow(QStringLiteral("贴边判定"), m_edgeSnapPx);

    m_bubbleStreamMs = new QSpinBox(feelBox);
    m_bubbleStreamMs->setRange(10, 500);
    m_bubbleStreamMs->setSingleStep(5);
    m_bubbleStreamMs->setSuffix(QStringLiteral(" ms/字"));
    m_bubbleStreamMs->setToolTip(QStringLiteral("台词打字速度（每字间隔，越小越快）"));
    connect(m_bubbleStreamMs, &QSpinBox::valueChanged, this, [this](int) { persist(); });
    feelForm->addRow(QStringLiteral("打字速度"), m_bubbleStreamMs);

    m_bubbleTtlMs = new QSpinBox(feelBox);
    m_bubbleTtlMs->setRange(500, 60000);
    m_bubbleTtlMs->setSingleStep(500);
    m_bubbleTtlMs->setSuffix(QStringLiteral(" ms"));
    m_bubbleTtlMs->setToolTip(QStringLiteral("台词打完后的默认停留时长（台词自带时长时以台词为准）"));
    connect(m_bubbleTtlMs, &QSpinBox::valueChanged, this, [this](int) { persist(); });
    feelForm->addRow(QStringLiteral("气泡停留"), m_bubbleTtlMs);

    outer->addWidget(feelBox);

    auto *hint = new QLabel(
        QStringLiteral("关键词感知默认关闭；开启后仅在你主动录入热词 / 复制文本时匹配梗词。\n"
                       "「显示桌宠」关闭后窗口隐藏，可通过托盘或左下角入口唤回。\n"
                       "交互手感：贴边判定设为 0 即完全关闭贴边；打字速度与气泡停留即时生效。"),
        page);
    hint->setWordWrap(true);
    outer->addWidget(hint);
    outer->addStretch();
    return page;
}

QWidget *SettingsDialog::buildContentTab()
{
    auto *page = new QWidget;
    auto *outer = new QVBoxLayout(page);

    // ---- P8：预设对话 + 彩云天气 ----
    auto *talkBox = new QGroupBox(QStringLiteral("预设对话"), page);
    auto *talkForm = new QFormLayout(talkBox);

    m_dialogueEnabled = new QCheckBox(QStringLiteral("陪我聊聊（低频主动提问）"), talkBox);
    connect(m_dialogueEnabled, &QCheckBox::toggled, this, [this](bool) { persist(); });
    talkForm->addRow(m_dialogueEnabled);

    m_weatherKey = new QLineEdit(talkBox);
    m_weatherKey->setPlaceholderText(QStringLiteral("彩云天气 API key（留空 = 不联网）"));
    connect(m_weatherKey, &QLineEdit::editingFinished, this, [this]() { persist(); });
    talkForm->addRow(QStringLiteral("天气 key"), m_weatherKey);

    m_weatherLocation = new QLineEdit(talkBox);
    m_weatherLocation->setPlaceholderText(QStringLiteral("城市名（如 上海）或经纬度（如 116.23,39.93）"));
    connect(m_weatherLocation, &QLineEdit::editingFinished, this, [this]() { persist(); });
    talkForm->addRow(QStringLiteral("天气城市"), m_weatherLocation);

    outer->addWidget(talkBox);

    // ---- P10 工作台（工作能力插件）：勾选预制 Python 功能块 → 到时产出脚本 ----
    auto *workBox = new QGroupBox(QStringLiteral("工作台"), page);
    auto *workForm = new QFormLayout(workBox);

    m_workEnabled = new QCheckBox(
        QStringLiteral("工作期间「戳一戳」，在生成的脚本里插一句俏皮话（每次工作至多一次）"), workBox);
    connect(m_workEnabled, &QCheckBox::toggled, this, [this](bool) { persist(); });
    workForm->addRow(m_workEnabled);

    auto *workRow = new QWidget(workBox);
    auto *workRowLayout = new QHBoxLayout(workRow);
    workRowLayout->setContentsMargins(0, 0, 0, 0);
    workRowLayout->setSpacing(6);
    m_workOutputDir = new QLineEdit(workRow);
    m_workOutputDir->setPlaceholderText(QStringLiteral("脚本产出目录（留空 = 不能开工）"));
    connect(m_workOutputDir, &QLineEdit::editingFinished, this, [this]() { persist(); });
    workRowLayout->addWidget(m_workOutputDir);
    auto *workBrowse = new QPushButton(QStringLiteral("浏览…"), workRow);
    connect(workBrowse, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(
            this, QStringLiteral("选择脚本产出目录"), m_workOutputDir->text());
        if (!dir.isEmpty()) {
            m_workOutputDir->setText(dir);
            persist();
        }
    });
    workRowLayout->addWidget(workBrowse);
    workForm->addRow(QStringLiteral("产出目录"), workRow);

    m_workDuration = new QComboBox(workBox);
    for (const int minutes : viewmodel::WorkService::durationPresets()) {
        m_workDuration->addItem(QString::number(minutes) + QStringLiteral(" 分钟"), minutes);
    }
    connect(m_workDuration, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { persist(); });
    workForm->addRow(QStringLiteral("工作时长"), m_workDuration);

    outer->addWidget(workBox);

    // ---- EX14：语音播报（离线扩展包；docs/VOICE.md §5）----
    auto *voiceBox = new QGroupBox(QStringLiteral("语音"), page);
    auto *voiceForm = new QFormLayout(voiceBox);

    m_voiceEnabled = new QCheckBox(QStringLiteral("启用语音播报（需先指定语音包目录）"), voiceBox);
    connect(m_voiceEnabled, &QCheckBox::toggled, this, [this](bool) {
        persist();
        emit voiceReloadRequested();
    });
    voiceForm->addRow(m_voiceEnabled);

    auto *voiceDirRow = new QWidget(voiceBox);
    auto *voiceDirLayout = new QHBoxLayout(voiceDirRow);
    voiceDirLayout->setContentsMargins(0, 0, 0, 0);
    voiceDirLayout->setSpacing(6);
    m_voicePackDir = new QLineEdit(voiceDirRow);
    m_voicePackDir->setPlaceholderText(QStringLiteral("含 manifest.json 的语音包目录"));
    connect(m_voicePackDir, &QLineEdit::editingFinished, this, [this] {
        persist();
        emit voiceReloadRequested();
    });
    voiceDirLayout->addWidget(m_voicePackDir);
    auto *voiceBrowse = new QPushButton(QStringLiteral("浏览…"), voiceDirRow);
    connect(voiceBrowse, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(
            this, QStringLiteral("选择语音包目录"), m_voicePackDir->text());
        if (!dir.isEmpty()) {
            m_voicePackDir->setText(dir);
            persist();
            emit voiceReloadRequested();
        }
    });
    voiceDirLayout->addWidget(voiceBrowse);
    voiceForm->addRow(QStringLiteral("语音包"), voiceDirRow);

    m_voiceVolume = new QSpinBox(voiceBox);
    m_voiceVolume->setRange(0, 100);
    m_voiceVolume->setSingleStep(5);
    m_voiceVolume->setSuffix(QStringLiteral(" %"));
    connect(m_voiceVolume, &QSpinBox::valueChanged, this, [this](int) { persist(); });
    voiceForm->addRow(QStringLiteral("音量"), m_voiceVolume);

    m_voiceClickDebounceMs = new QSpinBox(voiceBox);
    m_voiceClickDebounceMs->setRange(0, 2000);
    m_voiceClickDebounceMs->setSingleStep(50);
    m_voiceClickDebounceMs->setSuffix(QStringLiteral(" ms"));
    m_voiceClickDebounceMs->setToolTip(
        QStringLiteral("连点间隔小于该值时只播报最后一条；0 = 关闭去抖（每条都播）"));
    connect(m_voiceClickDebounceMs, &QSpinBox::valueChanged, this, [this](int) { persist(); });
    voiceForm->addRow(QStringLiteral("点击去抖"), m_voiceClickDebounceMs);

    m_voiceStatus = new QLabel(QStringLiteral("未加载语音包"), voiceBox);
    m_voiceStatus->setWordWrap(true);
    voiceForm->addRow(QStringLiteral("状态"), m_voiceStatus);

    outer->addWidget(voiceBox);

    // ---- EX15：外部游戏陪玩（仅自研游戏；docs/EXTERNAL-BRIDGE.md）----
    auto *externalBox = new QGroupBox(QStringLiteral("外部游戏陪玩（仅自研游戏）"), page);
    auto *externalForm = new QFormLayout(externalBox);

    m_externalCompanionEnabled = new QCheckBox(
        QStringLiteral("启用（读取游戏桥接写入的本地快照；不联网、不读进程内存）"), externalBox);
    connect(m_externalCompanionEnabled, &QCheckBox::toggled, this, [this](bool) { persist(); });
    externalForm->addRow(m_externalCompanionEnabled);

    auto *externalPathRow = new QWidget(externalBox);
    auto *externalPathLayout = new QHBoxLayout(externalPathRow);
    externalPathLayout->setContentsMargins(0, 0, 0, 0);
    externalPathLayout->setSpacing(6);
    m_externalCompanionPath = new QLineEdit(externalPathRow);
    m_externalCompanionPath->setPlaceholderText(
        QStringLiteral("留空 = <数据目录>/bridge/vstock.json"));
    connect(m_externalCompanionPath, &QLineEdit::editingFinished, this, [this]() { persist(); });
    externalPathLayout->addWidget(m_externalCompanionPath);
    auto *externalBrowse = new QPushButton(QStringLiteral("选择…"), externalPathRow);
    connect(externalBrowse, &QPushButton::clicked, this, [this] {
        const QString path = QFileDialog::getSaveFileName(
            this, QStringLiteral("选择游戏桥接快照文件"), m_externalCompanionPath->text(),
            QStringLiteral("JSON 文件 (*.json)"));
        if (!path.isEmpty()) {
            m_externalCompanionPath->setText(path);
            persist();
        }
    });
    externalPathLayout->addWidget(externalBrowse);
    externalForm->addRow(QStringLiteral("快照文件"), externalPathRow);

    m_externalCompanionPollSeconds = new QSpinBox(externalBox);
    m_externalCompanionPollSeconds->setRange(5, 300);
    m_externalCompanionPollSeconds->setSingleStep(5);
    m_externalCompanionPollSeconds->setSuffix(QStringLiteral(" 秒"));
    m_externalCompanionPollSeconds->setToolTip(
        QStringLiteral("读取节拍：越小越及时，越大越省电；事件通知最坏延迟约等于该值"));
    connect(m_externalCompanionPollSeconds, &QSpinBox::valueChanged, this,
            [this](int) { persist(); });
    externalForm->addRow(QStringLiteral("轮询间隔"), m_externalCompanionPollSeconds);

    m_externalCompanionShowNotices = new QCheckBox(
        QStringLiteral("显示桥接提供的文本通知（关闭后只切立绘）"), externalBox);
    connect(m_externalCompanionShowNotices, &QCheckBox::toggled, this,
            [this](bool) { persist(); });
    externalForm->addRow(m_externalCompanionShowNotices);

    m_externalCompanionStatus = new QLabel(QStringLiteral("未启用"), externalBox);
    m_externalCompanionStatus->setWordWrap(true);
    externalForm->addRow(QStringLiteral("状态"), m_externalCompanionStatus);

    outer->addWidget(externalBox);

    auto *hint = new QLabel(
        QStringLiteral("预设对话：只在静息（非工作 / 非深夜 / 气泡空闲）时低频提问，回答后自动刷新问题池；"
                       "天气问题按彩云天气类型作答，key 与城市都填写后才会联网。\n"
                       "工作台：勾选预制 Python 功能块后，鲸鱼娘会「工作」一段时间（时长见上），"
                       "到时把脚本写到「产出目录」；脚本不会被自动运行，请自行检查后再用。\n"
                       "工作期间「戳一戳」至多一次，会在生成的脚本里插一句注释俏皮话（开关见上）；"
                       "产出目录留空则不能开工。"),
        page);
    hint->setWordWrap(true);
    outer->addWidget(hint);
    outer->addStretch();
    return page;
}

QWidget *SettingsDialog::buildCorpusTab()
{
    auto *page = new QWidget;
    auto *outer = new QVBoxLayout(page);

    auto *intro = new QLabel(
        QStringLiteral("语料分两层：内置语料随程序打包（只读）；外部语料放在下面指定的目录里，"
                       "启用后按文件名顺序**追加**到内置语料之后。\n"
                       "文件格式见 docs/CORPUS.md：format = whalepet-corpus，version = 1，"
                       "entries 中放 line（场景台词）或 dialogue（预设问答）条目。"),
        page);
    intro->setWordWrap(true);
    outer->addWidget(intro);

    auto *box = new QGroupBox(QStringLiteral("外部语料库"), page);
    auto *form = new QFormLayout(box);

    m_corpusEnabled = new QCheckBox(QStringLiteral("启用外部语料库（只追加，不覆盖内置语料）"), box);
    connect(m_corpusEnabled, &QCheckBox::toggled, this, [this](bool) {
        persist();
        refreshCorpusStatus();
        emit corpusReloadRequested();
    });
    form->addRow(m_corpusEnabled);

    auto *dirRow = new QWidget(box);
    auto *dirLayout = new QHBoxLayout(dirRow);
    dirLayout->setContentsMargins(0, 0, 0, 0);
    dirLayout->setSpacing(6);
    m_corpusDir = new QLineEdit(dirRow);
    m_corpusDir->setPlaceholderText(QStringLiteral("留空 = 数据目录下的 corpus/"));
    connect(m_corpusDir, &QLineEdit::editingFinished, this, [this] {
        persist();
        refreshCorpusStatus();
        emit corpusReloadRequested();
    });
    dirLayout->addWidget(m_corpusDir);
    auto *browse = new QPushButton(QStringLiteral("浏览…"), dirRow);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString dir = QFileDialog::getExistingDirectory(
            this, QStringLiteral("选择语料库目录"), effectiveCorpusDir());
        if (!dir.isEmpty()) {
            m_corpusDir->setText(dir);
            persist();
            refreshCorpusStatus();
            emit corpusReloadRequested();
        }
    });
    dirLayout->addWidget(browse);
    auto *resetDir = new QPushButton(QStringLiteral("默认目录"), dirRow);
    connect(resetDir, &QPushButton::clicked, this, [this] {
        m_corpusDir->clear();
        persist();
        refreshCorpusStatus();
        emit corpusReloadRequested();
    });
    dirLayout->addWidget(resetDir);
    form->addRow(QStringLiteral("目录"), dirRow);

    m_corpusStatus = new QLabel(box);
    m_corpusStatus->setWordWrap(true);
    form->addRow(m_corpusStatus);

    auto *reload = new QPushButton(QStringLiteral("重新加载"), box);
    connect(reload, &QPushButton::clicked, this, [this] {
        persist();
        refreshCorpusStatus();
        emit corpusReloadRequested();
        m_corpusFeedback->setText(QStringLiteral("已请求重新加载"));
    });
    form->addRow(reload);

    outer->addWidget(box);

    // ---- 手动新增（写入 custom-corpus.json，保留既有条目）----
    auto *manual = new QGroupBox(QStringLiteral("手动新增（写入 custom-corpus.json）"), page);
    auto *manualForm = new QFormLayout(manual);

    m_corpusScene = new QLineEdit(manual);
    m_corpusScene->setPlaceholderText(QStringLiteral("场景 key，如 click.head / greet.morning"));
    manualForm->addRow(QStringLiteral("台词 · 场景"), m_corpusScene);
    m_corpusLineText = new QLineEdit(manual);
    m_corpusLineText->setPlaceholderText(QStringLiteral("台词文本（单行）"));
    manualForm->addRow(QStringLiteral("台词 · 文本"), m_corpusLineText);

    auto *addLine = new QPushButton(QStringLiteral("追加一条台词"), manual);
    connect(addLine, &QPushButton::clicked, this, [this] {
        const QString scene = m_corpusScene->text().trimmed();
        const QString text = m_corpusLineText->text().trimmed();
        if (scene.isEmpty() || text.isEmpty()) {
            m_corpusFeedback->setText(QStringLiteral("场景 key 与台词都不能为空"));
            return;
        }
        appendCorpusEntry(QJsonObject{ { QStringLiteral("type"), QStringLiteral("line") },
                                       { QStringLiteral("scene"), scene },
                                       { QStringLiteral("text"), text } });
        m_corpusScene->clear();
        m_corpusLineText->clear();
    });
    manualForm->addRow(addLine);

    m_corpusQuestion = new QLineEdit(manual);
    m_corpusQuestion->setPlaceholderText(QStringLiteral("主人会问的问题，如「今天想吃什么？」"));
    manualForm->addRow(QStringLiteral("问答 · 问题"), m_corpusQuestion);

    m_corpusCategory = new QComboBox(manual);
    m_corpusCategory->addItem(QStringLiteral("日常（normal）"), QStringLiteral("normal"));
    m_corpusCategory->addItem(QStringLiteral("选择（choice）"), QStringLiteral("choice"));
    m_corpusCategory->addItem(QStringLiteral("私密（sensitive）"), QStringLiteral("sensitive"));
    m_corpusCategory->addItem(QStringLiteral("天气（weather）"), QStringLiteral("weather"));
    manualForm->addRow(QStringLiteral("问答 · 类别"), m_corpusCategory);

    m_corpusAnswer0 = new QLineEdit(manual);
    m_corpusAnswer0->setPlaceholderText(QStringLiteral("回答 1（建议三条）"));
    manualForm->addRow(QStringLiteral("问答 · 回答"), m_corpusAnswer0);
    m_corpusAnswer1 = new QLineEdit(manual);
    m_corpusAnswer1->setPlaceholderText(QStringLiteral("回答 2（可留空）"));
    manualForm->addRow(QString(), m_corpusAnswer1);
    m_corpusAnswer2 = new QLineEdit(manual);
    m_corpusAnswer2->setPlaceholderText(QStringLiteral("回答 3（可留空）"));
    manualForm->addRow(QString(), m_corpusAnswer2);

    auto *addQuestion = new QPushButton(QStringLiteral("追加一道问答"), manual);
    connect(addQuestion, &QPushButton::clicked, this, [this] {
        const QString question = m_corpusQuestion->text().trimmed();
        if (question.isEmpty()) {
            m_corpusFeedback->setText(QStringLiteral("问题不能为空"));
            return;
        }
        QJsonObject answers;
        const QLineEdit *edits[] = { m_corpusAnswer0, m_corpusAnswer1, m_corpusAnswer2 };
        int slot = 0;
        for (const QLineEdit *edit : edits) {
            const QString text = edit->text().trimmed();
            if (text.isEmpty()) {
                continue;
            }
            answers.insert(QString::number(slot++), QJsonArray{ text });
        }
        if (answers.isEmpty()) {
            m_corpusFeedback->setText(QStringLiteral("至少填写一条回答"));
            return;
        }
        const QString id =
            QStringLiteral("q-custom-%1").arg(QDateTime::currentMSecsSinceEpoch());
        appendCorpusEntry(QJsonObject{ { QStringLiteral("type"), QStringLiteral("dialogue") },
                                       { QStringLiteral("id"), id },
                                       { QStringLiteral("category"),
                                         m_corpusCategory->currentData().toString() },
                                       { QStringLiteral("question"), question },
                                       { QStringLiteral("answers"), answers } });
        m_corpusQuestion->clear();
        m_corpusAnswer0->clear();
        m_corpusAnswer1->clear();
        m_corpusAnswer2->clear();
    });
    manualForm->addRow(addQuestion);

    outer->addWidget(manual);

    // ---- 导入 ----
    auto *importBox = new QGroupBox(QStringLiteral("导入"), page);
    auto *importForm = new QFormLayout(importBox);
    auto *importButton = new QPushButton(QStringLiteral("从 JSON 文件导入…"), importBox);
    connect(importButton, &QPushButton::clicked, this, [this] {
        const QString source = QFileDialog::getOpenFileName(
            this, QStringLiteral("导入语料 JSON"), QString(), QStringLiteral("JSON (*.json)"));
        if (source.isEmpty()) {
            return;
        }
        QString saved;
        QString error;
        if (!viewmodel::CorpusLoader::importFile(effectiveCorpusDir(), source, &saved, &error)) {
            m_corpusFeedback->setText(QStringLiteral("导入失败：%1").arg(error));
            return;
        }
        if (!m_corpusEnabled->isChecked()) {
            m_corpusEnabled->setChecked(true); // 导入即启用（用户动作为明确意图）
        }
        persist();
        refreshCorpusStatus();
        emit corpusReloadRequested();
        m_corpusFeedback->setText(
            QStringLiteral("已导入 %1 并启用外部语料").arg(QFileInfo(saved).fileName()));
    });
    importForm->addRow(importButton);

    m_corpusFeedback = new QLabel(importBox);
    m_corpusFeedback->setWordWrap(true);
    importForm->addRow(m_corpusFeedback);
    outer->addWidget(importBox);

    outer->addStretch();
    return page;
}

QString SettingsDialog::defaultCorpusDir() const
{
    if (m_db != nullptr && m_db->mode() != model::StorageMode::Memory) {
        const QString dir = QFileInfo(m_db->location()).absolutePath();
        if (!dir.isEmpty() && dir != QStringLiteral(".")) {
            return dir + QStringLiteral("/corpus");
        }
    }
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation)
        + QStringLiteral("/corpus");
}

QString SettingsDialog::effectiveCorpusDir() const
{
    const QString configured = (m_corpusDir != nullptr) ? m_corpusDir->text().trimmed() : QString();
    return configured.isEmpty() ? defaultCorpusDir() : configured;
}

void SettingsDialog::refreshCorpusStatus()
{
    if (m_corpusStatus == nullptr) {
        return;
    }
    const viewmodel::CorpusLoadResult builtin = viewmodel::CorpusLoader::loadBuiltin();
    int warnings = builtin.warnings.size();
    QString text = QStringLiteral("内置：%1 个文件 / %2 条台词 / %3 道问答")
                       .arg(builtin.filesOk())
                       .arg(builtin.lineCount())
                       .arg(builtin.questionCount());

    if (m_corpusEnabled != nullptr && m_corpusEnabled->isChecked()) {
        const viewmodel::CorpusLoadResult external =
            viewmodel::CorpusLoader::loadDirectory(effectiveCorpusDir());
        warnings += external.warnings.size();
        text += QStringLiteral("；外部：%1 个文件 / %2 条台词 / %3 道问答")
                    .arg(external.filesOk())
                    .arg(external.lineCount())
                    .arg(external.questionCount());
        if (!external.warnings.isEmpty()) {
            text += QStringLiteral("\n首个告警：%1").arg(external.warnings.first());
        }
    } else {
        text += QStringLiteral("；外部：未启用");
    }
    if (warnings > 0) {
        text += QStringLiteral("\n共 %1 条告警（详见应用输出）").arg(warnings);
    }
    m_corpusStatus->setText(text);
}

void SettingsDialog::appendCorpusEntry(const QJsonObject &entry)
{
    const QString dir = effectiveCorpusDir();
    QString error;
    if (!viewmodel::CorpusLoader::appendEntry(dir, entry, &error)) {
        m_corpusFeedback->setText(QStringLiteral("写入失败：%1").arg(error));
        return;
    }
    // 写进默认目录时也要落库提示（corpus_dir 仍为空 = 用默认目录，语义不变）
    persist();
    refreshCorpusStatus();
    emit corpusReloadRequested();
    m_corpusFeedback->setText(
        QStringLiteral("已写入 %1（重新加载后生效）").arg(viewmodel::CorpusLoader::customFileName()));
}

QWidget *SettingsDialog::buildSensingTab()
{
    // EX7：原右键菜单的 P7 开关迁入本页（默认关）。
    // 本页只负责落库 + emit settingsChanged；运行期门控由 PetWindow::applyWorkStateSettings 完成。
    auto *page = new QWidget;
    auto *outer = new QVBoxLayout(page);

    auto *box = new QGroupBox(QStringLiteral("智能感知与外部接入"), page);
    auto *form = new QFormLayout(box);

    const auto addToggle = [this, box, form](const QString &text, QCheckBox *&slot) {
        auto *cb = new QCheckBox(text, box);
        connect(cb, &QCheckBox::toggled, this, [this](bool) { persist(); });
        form->addRow(cb);
        slot = cb;
    };

    addToggle(QStringLiteral("工作状态感知（前台应用 + 输入活跃度，只计数不含内容）"), m_workAware);
    addToggle(QStringLiteral("本地 Context API（关闭时不监听任何端口、不注册上下文能力）"),
              m_contextApiEnabled);
    addToggle(QStringLiteral("ACP / IDE 信号（关闭时不轮询信号文件，零开销）"), m_acpEnabled);

    outer->addWidget(box);

    // ---- P12：本地 Context API 高级项（此前只有总开关，端口 / 令牌无控件）----
    auto *apiBox = new QGroupBox(QStringLiteral("本地 Context API · 高级"), page);
    auto *apiForm = new QFormLayout(apiBox);

    m_contextApiPort = new QSpinBox(apiBox);
    m_contextApiPort->setRange(0, 65535);
    m_contextApiPort->setSpecialValueText(QStringLiteral("自动分配"));
    m_contextApiPort->setToolTip(
        QStringLiteral("0 = 由系统分配端口；始终只绑定 127.0.0.1。修改后需重新开关上方总开关才生效。"));
    connect(m_contextApiPort, &QSpinBox::valueChanged, this, [this](int) { persist(); });
    apiForm->addRow(QStringLiteral("监听端口"), m_contextApiPort);

    auto *tokenRow = new QWidget(apiBox);
    auto *tokenLayout = new QHBoxLayout(tokenRow);
    tokenLayout->setContentsMargins(0, 0, 0, 0);
    tokenLayout->setSpacing(6);
    m_contextApiToken = new QLineEdit(tokenRow);
    m_contextApiToken->setEchoMode(QLineEdit::Password);
    m_contextApiToken->setPlaceholderText(QStringLiteral("访问令牌（留空 = 开启时自动生成）"));
    connect(m_contextApiToken, &QLineEdit::editingFinished, this, [this]() { persist(); });
    tokenLayout->addWidget(m_contextApiToken);
    m_contextApiTokenVisible = new QCheckBox(QStringLiteral("显示"), tokenRow);
    connect(m_contextApiTokenVisible, &QCheckBox::toggled, this, [this](bool on) {
        m_contextApiToken->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password);
    });
    tokenLayout->addWidget(m_contextApiTokenVisible);
    auto *tokenRegenerate = new QPushButton(QStringLiteral("重新生成"), tokenRow);
    connect(tokenRegenerate, &QPushButton::clicked, this, [this] {
        m_contextApiToken->setText(contextapi::ContextApiService::generateToken());
        persist();
    });
    tokenLayout->addWidget(tokenRegenerate);
    apiForm->addRow(QStringLiteral("访问令牌"), tokenRow);

    outer->addWidget(apiBox);

    // ---- P12：ACP / IDE 集成高级项（dsh 路径 / profile / 工作区 / 信号文件）----
    auto *acpBox = new QGroupBox(QStringLiteral("ACP / IDE 集成 · 高级"), page);
    auto *acpForm = new QFormLayout(acpBox);

    const auto addPathRow = [this, acpBox](QFormLayout *form, const QString &label, QLineEdit *&slot,
                                           const QString &placeholder, const QString &dialogTitle,
                                           bool directory) {
        auto *row = new QWidget(acpBox);
        auto *rowLayout = new QHBoxLayout(row);
        rowLayout->setContentsMargins(0, 0, 0, 0);
        rowLayout->setSpacing(6);
        auto *edit = new QLineEdit(row);
        edit->setPlaceholderText(placeholder);
        connect(edit, &QLineEdit::editingFinished, this, [this]() { persist(); });
        rowLayout->addWidget(edit);
        // dialogTitle 为空表示该项不需要文件选择器（如 profile 名）
        if (!dialogTitle.isEmpty()) {
            auto *browse = new QPushButton(QStringLiteral("浏览…"), row);
            connect(browse, &QPushButton::clicked, this, [this, edit, dialogTitle, directory] {
                const QString picked =
                    directory ? QFileDialog::getExistingDirectory(this, dialogTitle, edit->text())
                              : QFileDialog::getOpenFileName(this, dialogTitle, edit->text(),
                                                             QStringLiteral("所有文件 (*)"));
                if (!picked.isEmpty()) {
                    edit->setText(picked);
                    persist();
                }
            });
            rowLayout->addWidget(browse);
        }
        form->addRow(label, row);
        slot = edit;
    };

    addPathRow(acpForm, QStringLiteral("信号文件"), m_acpSignalPath,
               QStringLiteral("留空 = 数据目录下的 acp-signals.jsonl"),
               QStringLiteral("选择 ACP 信号文件"), false);
    addPathRow(acpForm, QStringLiteral("dsh 入口"), m_acpDshPath,
               QStringLiteral("留空 = 不启动 ACP 子进程（如 …/dsh/lib/bin.js）"),
               QStringLiteral("选择 dsh 入口文件"), false);
    addPathRow(acpForm, QStringLiteral("profile"), m_acpProfile,
               QStringLiteral("留空 = acp"), QString(), false);
    addPathRow(acpForm, QStringLiteral("工作区"), m_acpWorkspace,
               QStringLiteral("留空 = 数据目录"), QStringLiteral("选择 ACP 会话工作目录"), true);

    outer->addWidget(acpBox);

    auto *hint = new QLabel(
        QStringLiteral("以上开关默认全部关闭：\n"
                       "「工作状态感知」开启后才会采样，只统计前台应用与输入活跃度，不读取输入内容；\n"
                       "「本地 Context API」开启后监听本机回环端口（始终绑定 127.0.0.1）并注册上下文能力，"
                       "首次开启会自动生成访问令牌；端口 / 令牌修改后需重新开关总开关生效。\n"
                       "「ACP / IDE 信号」开启后轮询信号文件，把 IDE / Agent 的显式工作状态作为覆盖性输入；"
                       "dsh 路径 / profile / 工作区修改后会自动重启 ACP 子进程。"),
        page);
    hint->setWordWrap(true);
    outer->addWidget(hint);
    outer->addStretch();
    return page;
}

QWidget *SettingsDialog::buildMiniGameTab()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);

    m_minigameEnabled = new QCheckBox(QStringLiteral("启用小游戏"), page);
    connect(m_minigameEnabled, &QCheckBox::toggled, this, [this](bool) { persist(); });
    layout->addWidget(m_minigameEnabled);

    // 按已注册插件动态生成：每个插件一组（名称 / 上次配置 / 玩法说明 / 开始）
    const int pluginCount = (m_miniGames != nullptr) ? m_miniGames->count() : 0;
    if (pluginCount == 0) {
        auto *empty = new QLabel(QStringLiteral("当前没有已注册的小游戏插件。"), page);
        empty->setWordWrap(true);
        layout->addWidget(empty);
    }
    for (int i = 0; i < pluginCount; ++i) {
        IMiniGamePlugin *plugin = m_miniGames->at(i);
        if (plugin == nullptr) {
            continue;
        }
        const MiniGameInfo info = plugin->info();

        auto *box = new QGroupBox(info.displayName, page);
        auto *boxLayout = new QVBoxLayout(box);

        auto *configLabel = new QLabel(box);
        configLabel->setWordWrap(true);
        boxLayout->addWidget(configLabel);
        m_miniGameConfigLabels.insert(info.id, configLabel);

        auto *description = new QLabel(info.description, box);
        description->setWordWrap(true);
        boxLayout->addWidget(description);

        auto *start = new QPushButton(QStringLiteral("开始%1").arg(info.displayName), box);
        const QString id = info.id;
        connect(start, &QPushButton::clicked, this,
                [this, id] { emit openMiniGameRequested(id); });
        boxLayout->addWidget(start);

        layout->addWidget(box);
    }

    auto *hint = new QLabel(
        QStringLiteral("小游戏按插件接入：关闭本开关后，右键 / 托盘菜单不再显示任何游戏入口。"),
        page);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    layout->addStretch();
    return page;
}

QWidget *SettingsDialog::buildProcessPluginTab()
{
    // P9-B：外部进程插件（MCP Server）的**只读**状态列表。
    // 数据由 PetWindow 在打开面板前经 setProcessPluginStatuses() 注入（不触发落库）。
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);

    m_processTable = new QTableWidget(0, 5, page);
    m_processTable->setHorizontalHeaderLabels({ QStringLiteral("插件"), QStringLiteral("程序"),
                                               QStringLiteral("状态"), QStringLiteral("工具数"),
                                               QStringLiteral("说明") });
    m_processTable->setEditTriggers(QAbstractItemView::NoEditTriggers);
    m_processTable->setSelectionMode(QAbstractItemView::NoSelection);
    m_processTable->verticalHeader()->setVisible(false);
    m_processTable->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
    m_processTable->horizontalHeader()->setStretchLastSection(true);
    layout->addWidget(m_processTable);

    auto *hint = new QLabel(
        QStringLiteral("外部进程插件由数据目录下的 plugins.json 配置，以独立进程运行（崩溃隔离），"
                       "能力 id 前缀为 ext.<插件id>.。本页只读展示运行状态；"
                       "新增 / 修改插件请编辑该文件后重启桌宠。"),
        page);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    layout->addStretch();
    return page;
}

void SettingsDialog::setVoiceStatus(const QString &text)
{
    if (m_voiceStatus != nullptr) {
        m_voiceStatus->setText(text);
    }
}

void SettingsDialog::setExternalCompanionStatus(const QString &text)
{
    if (m_externalCompanionStatus != nullptr) {
        m_externalCompanionStatus->setText(text);
    }
}

void SettingsDialog::setProcessPluginStatuses(const QList<plugin::ProcessPluginStatus> &statuses)
{
    m_processStatuses = statuses;
    if (m_processTable == nullptr) {
        return;
    }

    if (m_processStatuses.isEmpty()) {
        m_processTable->setRowCount(1);
        m_processTable->setItem(0, 0, new QTableWidgetItem(QStringLiteral("（未配置外部插件）")));
        for (int column = 1; column < 5; ++column) {
            m_processTable->setItem(0, column, new QTableWidgetItem(QString()));
        }
        return;
    }

    m_processTable->setRowCount(m_processStatuses.size());
    for (int row = 0; row < m_processStatuses.size(); ++row) {
        const plugin::ProcessPluginStatus &status = m_processStatuses.at(row);
        QString state = QStringLiteral("未运行");
        if (!status.valid) {
            state = QStringLiteral("配置非法");
        } else if (status.running) {
            state = QStringLiteral("运行中");
        }
        const QString note = status.reason.isEmpty() ? QStringLiteral("正常") : status.reason;

        m_processTable->setItem(row, 0, new QTableWidgetItem(status.pluginId));
        m_processTable->setItem(row, 1, new QTableWidgetItem(status.program));
        m_processTable->setItem(row, 2, new QTableWidgetItem(state));
        m_processTable->setItem(row, 3, new QTableWidgetItem(QString::number(status.toolCount)));
        m_processTable->setItem(row, 4, new QTableWidgetItem(note));
    }
}

QWidget *SettingsDialog::buildDataTab()
{
    auto *page = new QWidget;
    auto *layout = new QVBoxLayout(page);

    auto *resetPos = new QPushButton(QStringLiteral("重置位置（回到屏幕中央）"), page);
    connect(resetPos, &QPushButton::clicked, this, &SettingsDialog::resetPositionRequested);
    layout->addWidget(resetPos);

    auto *openDir = new QPushButton(QStringLiteral("打开数据目录"), page);
    connect(openDir, &QPushButton::clicked, this, &SettingsDialog::openDataDirRequested);
    layout->addWidget(openDir);

    // EX12：运行日志级别（日志固定落 <数据目录>/logs/whalepet-YYYYMMDD.log，保留 7 天）
    auto *logRow = new QHBoxLayout;
    logRow->addWidget(new QLabel(QStringLiteral("日志级别："), page));
    m_logLevel = new QComboBox(page);
    const struct {
        const char *key;
        const char *text;
    } kLogLevels[] = {
        {"debug", "调试（最详细，含调试输出）"},
        {"info", "常规（默认）"},
        {"warning", "仅告警与错误"},
        {"error", "仅错误"},
    };
    for (const auto &item : kLogLevels) {
        m_logLevel->addItem(QString::fromUtf8(item.text), QString::fromLatin1(item.key));
    }
    connect(m_logLevel, QOverload<int>::of(&QComboBox::currentIndexChanged), this, [this](int) {
        if (!m_loading) {
            persist();
        }
    });
    logRow->addWidget(m_logLevel, 1);
    layout->addLayout(logRow);

    layout->addSpacing(12);

    auto *resetGrowth = new QPushButton(QStringLiteral("重置养成数据…"), page);
    connect(resetGrowth, &QPushButton::clicked, this, [this] {
        const auto ret = QMessageBox::warning(
            this, QStringLiteral("重置养成数据"),
            QStringLiteral("将把等级 / 经验 / 心情 / 好感 / 饱食 / 羁绊 / 陪伴时长 / 连续签到\n"
                           "全部重置为初始值。\n\n"
                           "成就墙、每日任务与成长日记作为历史记录保留。\n\n"
                           "确定要重置吗？"),
            QMessageBox::Yes | QMessageBox::No, QMessageBox::No);
        if (ret == QMessageBox::Yes) {
            emit resetGrowthRequested();
        }
    });
    layout->addWidget(resetGrowth);

    auto *hint = new QLabel(
        QStringLiteral("「重置位置」把桌宠移回当前主屏正中央（每次启动也会自动居中）；"
                       "「重置养成数据」需二次确认，不可撤销。"),
        page);
    hint->setWordWrap(true);
    layout->addWidget(hint);
    layout->addStretch();
    return page;
}

void SettingsDialog::reload()
{
    model::SettingsData data; // 默认值起底；无记录 / 读失败时即用默认
    if (m_db != nullptr && m_db->isOpen()) {
        model::SettingsRepo repo(m_db);
        repo.load(data);
    }

    m_loading = true;
    m_petEnabled->setChecked(data.petEnabled);
    m_bubbleEnabled->setChecked(data.bubbleEnabled);
    m_particlesEnabled->setChecked(data.particlesEnabled);
    m_keywordAware->setChecked(data.keywordAware);
    m_nightQuiet->setChecked(data.nightQuiet);
    m_dragInertia->setChecked(data.dragInertia);
    m_recycleBinReminder->setChecked(data.recycleBinReminderEnabled);
    m_flickerEnabled->setChecked(data.flickerEnabled);
    m_diaryEnabled->setChecked(data.diaryEnabled);
    m_diaryEmulatorPath->setText(data.diaryEmulatorPath);
    m_poseSize->setValue(data.poseSize);
    // EX9：交互手感
    m_edgeSnapPx->setValue(data.edgeSnapPx);
    m_bubbleStreamMs->setValue(data.bubbleStreamMs);
    m_bubbleTtlMs->setValue(data.bubbleTtlMs);
    // EX14：语音播报
    m_voiceEnabled->setChecked(data.voiceEnabled);
    m_voicePackDir->setText(data.voicePackDir);
    m_voiceVolume->setValue(data.voiceVolume);
    m_voiceClickDebounceMs->setValue(data.voiceClickDebounceMs);
    // EX15：外部游戏陪玩（轮询秒数越界值由控件范围夹取）
    m_externalCompanionEnabled->setChecked(data.externalCompanionEnabled);
    m_externalCompanionPath->setText(data.externalCompanionPath);
    m_externalCompanionPollSeconds->setValue(data.externalCompanionPollSeconds);
    m_externalCompanionShowNotices->setChecked(data.externalCompanionShowNotices);
    // EX7：智能感知与外部接入（由右键菜单开关迁入）
    m_workAware->setChecked(data.workAwareEnabled);
    m_contextApiEnabled->setChecked(data.contextApiEnabled);
    m_acpEnabled->setChecked(data.acpEnabled);
    // P12：接入参数（此前只有存储、没有控件）
    m_contextApiPort->setValue(data.contextApiPort);
    m_contextApiToken->setText(data.contextApiToken);
    m_acpSignalPath->setText(data.acpSignalPath);
    m_acpDshPath->setText(data.acpDshPath);
    m_acpProfile->setText(data.acpProfile);
    m_acpWorkspace->setText(data.acpWorkspace);
    m_minigameEnabled->setChecked(data.minigameEnabled);
    // P8：预设对话 + 彩云天气
    m_dialogueEnabled->setChecked(data.dialogueEnabled);
    m_weatherKey->setText(data.weatherKey);
    m_weatherLocation->setText(data.weatherLocation);
    // EX10：语料库
    m_corpusEnabled->setChecked(data.corpusExternalEnabled);
    m_corpusDir->setText(data.corpusDir);
    refreshCorpusStatus();
    // EX12：日志级别（非法 / 空值回落到 info）
    {
        int index = m_logLevel->findData(data.logLevel);
        if (index < 0) {
            index = m_logLevel->findData(QStringLiteral("info"));
        }
        m_logLevel->setCurrentIndex(index);
    }
    // P10 工作台
    m_workEnabled->setChecked(data.workEnabled);
    m_workOutputDir->setText(data.workOutputDir);
    {
        const int index = m_workDuration->findData(data.workDurationMin);
        m_workDuration->setCurrentIndex(index >= 0 ? index : m_workDuration->findData(25));
    }

    // 小游戏插件：刷新各插件的「上次配置」摘要（摘要内容由插件自己决定）
    for (auto it = m_miniGameConfigLabels.constBegin(); it != m_miniGameConfigLabels.constEnd();
         ++it) {
        IMiniGamePlugin *plugin =
            (m_miniGames != nullptr) ? m_miniGames->find(it.key()) : nullptr;
        it.value()->setText(plugin != nullptr ? plugin->configSummary(m_db) : QString());
    }
    m_loading = false;

    refreshContent();
}

void SettingsDialog::refreshContent()
{
    if (m_content != nullptr) {
        m_content->refreshAll();
    }
}

void SettingsDialog::persist()
{
    if (m_loading || m_db == nullptr || !m_db->isOpen()) {
        return;
    }

    model::SettingsRepo repo(m_db);
    model::SettingsData data;
    repo.load(data); // 保留窗口位置与 jsonExt 中的其它未知键
    data.petEnabled = m_petEnabled->isChecked();
    data.bubbleEnabled = m_bubbleEnabled->isChecked();
    data.particlesEnabled = m_particlesEnabled->isChecked();
    data.keywordAware = m_keywordAware->isChecked();
    data.nightQuiet = m_nightQuiet->isChecked();
    data.dragInertia = m_dragInertia->isChecked();
    data.recycleBinReminderEnabled = m_recycleBinReminder->isChecked();
    data.flickerEnabled = m_flickerEnabled->isChecked();
    data.diaryEnabled = m_diaryEnabled->isChecked();
    data.diaryEmulatorPath = m_diaryEmulatorPath->text().trimmed();
    data.poseSize = m_poseSize->value();
    // EX9：交互手感
    data.edgeSnapPx = m_edgeSnapPx->value();
    data.bubbleStreamMs = m_bubbleStreamMs->value();
    data.bubbleTtlMs = m_bubbleTtlMs->value();
    // EX14：语音播报
    data.voiceEnabled = m_voiceEnabled->isChecked();
    data.voicePackDir = m_voicePackDir->text().trimmed();
    data.voiceVolume = m_voiceVolume->value();
    data.voiceClickDebounceMs = m_voiceClickDebounceMs->value();
    // EX15：外部游戏陪玩（路径留空 = 默认 <数据目录>/bridge/vstock.json）
    data.externalCompanionEnabled = m_externalCompanionEnabled->isChecked();
    data.externalCompanionPath = m_externalCompanionPath->text().trimmed();
    data.externalCompanionPollSeconds = qBound(5, m_externalCompanionPollSeconds->value(), 300);
    data.externalCompanionShowNotices = m_externalCompanionShowNotices->isChecked();
    // EX7：智能感知与外部接入（由右键菜单开关迁入）
    data.workAwareEnabled = m_workAware->isChecked();
    data.contextApiEnabled = m_contextApiEnabled->isChecked();
    data.acpEnabled = m_acpEnabled->isChecked();
    // P12：接入参数（令牌留空 = 开启时由 PetWindow 生成并落盘）
    data.contextApiPort = m_contextApiPort->value();
    data.contextApiToken = m_contextApiToken->text().trimmed();
    data.acpSignalPath = m_acpSignalPath->text().trimmed();
    data.acpDshPath = m_acpDshPath->text().trimmed();
    data.acpProfile = m_acpProfile->text().trimmed();
    data.acpWorkspace = m_acpWorkspace->text().trimmed();
    data.minigameEnabled = m_minigameEnabled->isChecked();
    // P8：预设对话 + 彩云天气（key / 城市都为空的组合即「不联网」）
    data.dialogueEnabled = m_dialogueEnabled->isChecked();
    data.weatherKey = m_weatherKey->text().trimmed();
    data.weatherLocation = m_weatherLocation->text().trimmed();
    // EX10：语料库（目录留空 = 数据目录下 corpus/）
    data.corpusExternalEnabled = m_corpusEnabled->isChecked();
    data.corpusDir = m_corpusDir->text().trimmed();
    // EX12：日志级别
    data.logLevel = m_logLevel->currentData().toString();
    // P10 工作台（产出目录为空 = 不能开工；旧 code_egg_* 键已退役，不再写入）
    data.workEnabled = m_workEnabled->isChecked();
    data.workOutputDir = m_workOutputDir->text().trimmed();
    data.workDurationMin = m_workDuration->currentData().toInt();

    if (!repo.save(data)) {
        qWarning() << "[SettingsDialog] 设置持久化失败";
    }
    emit settingsChanged(data);
}

void SettingsDialog::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    emit visibleChanged(true);
}

void SettingsDialog::hideEvent(QHideEvent *event)
{
    QDialog::hideEvent(event);
    emit visibleChanged(false);
}

} // namespace whalepet
