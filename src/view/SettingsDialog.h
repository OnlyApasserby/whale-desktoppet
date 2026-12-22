#pragma once

// P6 设置面板（docs/SETTINGS.md）：
//   EX9 起按功能拆页：外观与互动 / 内容与服务 / 智能感知 / 日常·成就·日记（复用 ContentPanel）/
//   小游戏（插件化）/ 外部插件 / 数据与重置，共 9 个页签（顺序由 test_interaction 守卫）。
//   EX7：原右键菜单的全部开关项统一收敛到本面板——关键词感知 / 回收站清理提醒 / 随机闪现 /
//   陪我聊聊（「内容与服务」页），工作状态感知 / 本地 Context API / ACP / IDE 信号（「智能感知」页）。
//
// 边界：
//   - 本类负责「控件 ↔ settings 表」的读写与**即时落库**；
//   - 「应用」（改立绘尺寸 / 气泡 / 深夜静默 / 桌宠显隐等）交给 PetWindow（emit settingsChanged）；
//   - 重置类动作涉及 GrowthService 与窗口位置，同样以信号请求 PetWindow 执行；
//   - 小游戏页**不硬编码任何游戏**：按 MiniGameRegistry 的已注册插件动态生成列表，
//     新增插件无需改动本类。
// 外观仅依赖全局样式表（resources/qt-ui/default.qss），不自行设计样式。

#include "model/SettingsData.h"
#include "plugin/process/ProcessServerSpec.h" // P9-B：外部插件状态（只读展示）

#include <QDialog>
#include <QHash>
#include <QList>

class QCheckBox;
class QComboBox;
class QHideEvent;
class QJsonObject;
class QLabel;
class QLineEdit;
class QShowEvent;
class QSpinBox;
class QTableWidget;

namespace whalepet {

namespace model {
class Database;
} // namespace model

namespace viewmodel {
class AchievementService;
class QuestService;
class SigninService;
} // namespace viewmodel

class ContentPanel;
class MiniGameRegistry;

class SettingsDialog : public QDialog {
    Q_OBJECT
public:
    SettingsDialog(model::Database *db, viewmodel::AchievementService *achievement,
                   viewmodel::QuestService *quest, viewmodel::SigninService *signin,
                   MiniGameRegistry *miniGames, QWidget *parent = nullptr);

    // 从库刷新控件（打开前调用；不触发落库与 settingsChanged）
    void reload();

    // 刷新内嵌的「日常 / 成就墙 / 成长日记」三页。
    // 内嵌页与独立 ContentPanel 是**两个实例**，签到等状态变化时需一并刷新才能保持同步。
    void refreshContent();

    // P9-B：「外部插件」页的只读状态快照（由 PetWindow 在打开面板前注入；不触发落库）。
    void setProcessPluginStatuses(const QList<plugin::ProcessPluginStatus> &statuses);

    // EX14：语音包装载状态（条目数 / 错误原因），由 PetWindow 注入，不触发落库。
    void setVoiceStatus(const QString &text);

    // EX15：外部游戏陪玩的只读状态（是否启用 / 最近读取 / 失败原因），由 PetWindow 注入。
    void setExternalCompanionStatus(const QString &text);

signals:
    // 任一设置变化（已落库）→ PetWindow 应用到界面
    void settingsChanged(const model::SettingsData &data);
    // 面板显隐 → PetWindow 据此抑制/恢复主动说话
    void visibleChanged(bool visible);

    void signInRequested();
    void questClaimRequested(int slotIndex);
    void resetPositionRequested();
    void resetGrowthRequested();
    void openDataDirRequested();
    void openMiniGameRequested(const QString &pluginId); // 「开始××」→ PetWindow 打开对应插件窗口
    // EX10：语料库内容变化（手动追加 / 导入 / 点「重新加载」）→ PetWindow 重载语料
    void corpusReloadRequested();
    // EX14：语音包目录 / 开关变化 → PetWindow 重新装载语音包
    void voiceReloadRequested();

protected:
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    QWidget *buildAppearanceTab(); // EX9：外观与互动（陪伴表现 + 交互手感）
    QWidget *buildContentTab();    // EX9：内容与服务（预设对话 + 工作台）
    QWidget *buildSensingTab(); // EX7：智能感知与外部接入（由右键菜单开关迁入）
    QWidget *buildMiniGameTab();
    QWidget *buildProcessPluginTab(); // P9-B：外部插件（只读状态展示）
    QWidget *buildDataTab();
    QWidget *buildCorpusTab(); // EX10：语料库（外部目录 + 手动新增 + 导入）

    // 从控件读回并落库；m_loading 期间为空操作
    void persist();

    // EX10：语料库页的辅助
    QString effectiveCorpusDir() const; // 控件为空时回落到默认目录
    QString defaultCorpusDir() const;   // 数据目录下的 corpus/
    void refreshCorpusStatus();         // 重新统计内置 / 外部条目数
    void appendCorpusEntry(const QJsonObject &entry); // 写文件 + 状态反馈 + 触发重载

    model::Database *m_db = nullptr;
    ContentPanel *m_content = nullptr;
    MiniGameRegistry *m_miniGames = nullptr; // 已注册插件（只读；不接管所有权）

    // 陪伴表现
    QCheckBox *m_petEnabled = nullptr;
    QCheckBox *m_bubbleEnabled = nullptr;
    QCheckBox *m_particlesEnabled = nullptr;
    QCheckBox *m_keywordAware = nullptr;
    QCheckBox *m_nightQuiet = nullptr;
    QCheckBox *m_dragInertia = nullptr;
    QCheckBox *m_recycleBinReminder = nullptr; // 立绘激活 18：回收站清理提醒
    QCheckBox *m_flickerEnabled = nullptr;     // EX6：随机闪现（默认关）
    QCheckBox *m_diaryEnabled = nullptr;       // 鲸鱼娘的日记本（默认关）
    QLineEdit *m_diaryEmulatorPath = nullptr;  // 外部 KeyboardInputEmulator 路径（空 = 自动查找）
    QSpinBox *m_poseSize = nullptr;

    // EX7：智能感知与外部接入（由右键菜单开关迁入；默认关）
    QCheckBox *m_workAware = nullptr;         // 工作状态感知（只计数不含内容）
    QCheckBox *m_contextApiEnabled = nullptr; // 本地 Context API
    QCheckBox *m_acpEnabled = nullptr;        // ACP / IDE 显式信号

    // P12：把「有键无控件」的接入参数补齐（docs/SETTINGS.md §2 的差集收口）
    //   context_api_port / context_api_token / acp_signal_path / acp_dsh_path /
    //   acp_profile / acp_workspace
    QSpinBox *m_contextApiPort = nullptr;   // 0 = 由系统分配（仍只绑 127.0.0.1）
    QLineEdit *m_contextApiToken = nullptr; // 留空 = 开启时自动生成
    QCheckBox *m_contextApiTokenVisible = nullptr;
    QLineEdit *m_acpSignalPath = nullptr; // 留空 = 数据目录下 acp-signals.jsonl
    QLineEdit *m_acpDshPath = nullptr;    // 留空 = 不启动 ACP 子进程
    QLineEdit *m_acpProfile = nullptr;    // 留空 = acp
    QLineEdit *m_acpWorkspace = nullptr;  // 留空 = 数据目录

    // EX9 交互手感：贴边阈值 / 打字速度 / 气泡停留
    QSpinBox *m_edgeSnapPx = nullptr;
    QSpinBox *m_bubbleStreamMs = nullptr;
    QSpinBox *m_bubbleTtlMs = nullptr;

    // EX12：运行日志级别（debug / info / warning / error）
    QComboBox *m_logLevel = nullptr;

    // EX14 语音播报
    QCheckBox *m_voiceEnabled = nullptr;
    QLineEdit *m_voicePackDir = nullptr;
    QSpinBox *m_voiceVolume = nullptr;
    QSpinBox *m_voiceClickDebounceMs = nullptr;
    QLabel *m_voiceStatus = nullptr;

    // EX15 外部游戏陪玩（仅自研游戏；docs/EXTERNAL-BRIDGE.md）
    QCheckBox *m_externalCompanionEnabled = nullptr;
    QLineEdit *m_externalCompanionPath = nullptr;
    QSpinBox *m_externalCompanionPollSeconds = nullptr;
    QCheckBox *m_externalCompanionShowNotices = nullptr;
    QLabel *m_externalCompanionStatus = nullptr;

    // EX10 语料库
    QCheckBox *m_corpusEnabled = nullptr;
    QLineEdit *m_corpusDir = nullptr;
    QLabel *m_corpusStatus = nullptr;
    QLabel *m_corpusFeedback = nullptr;
    QLineEdit *m_corpusScene = nullptr;
    QLineEdit *m_corpusLineText = nullptr;
    QLineEdit *m_corpusQuestion = nullptr;
    QComboBox *m_corpusCategory = nullptr;
    QLineEdit *m_corpusAnswer0 = nullptr;
    QLineEdit *m_corpusAnswer1 = nullptr;
    QLineEdit *m_corpusAnswer2 = nullptr;

    // P8：预设对话 + 彩云天气（docs/DIALOGUE.md §4）
    QCheckBox *m_dialogueEnabled = nullptr;
    QLineEdit *m_weatherKey = nullptr;
    QLineEdit *m_weatherLocation = nullptr;

    // P10 工作台（工作能力插件）：俏皮话开关 + 产出目录 + 会话时长
    QCheckBox *m_workEnabled = nullptr;
    QLineEdit *m_workOutputDir = nullptr;
    QComboBox *m_workDuration = nullptr;

    // 小游戏（插件化）
    QCheckBox *m_minigameEnabled = nullptr;              // 全局开关（门控所有插件入口）
    QHash<QString, QLabel *> m_miniGameConfigLabels;     // 按插件 id 显示上次配置摘要

    // P9-B：外部进程插件（只读状态快照 + 表格）
    QTableWidget *m_processTable = nullptr;
    QList<plugin::ProcessPluginStatus> m_processStatuses;

    bool m_loading = false; // 刷新控件期间抑制 persist / settingsChanged
};

} // namespace whalepet
