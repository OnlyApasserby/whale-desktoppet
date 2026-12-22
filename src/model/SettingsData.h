#pragma once

// settings（单例）行数据 —— 字段与 docs/DATA-MODEL.md §3.3、docs/SETTINGS.md §2 对应。

#include <QString>

namespace whalepet::model {

struct SettingsData {
    // 窗口位置；hasPosition == false 表示库中为 NULL（尚未写入过，需回默认位置）
    bool hasPosition = false;
    int posX = 0;
    int posY = 0;

    int poseSize = 200;
    bool bubbleEnabled = true;
    bool particlesEnabled = true;
    bool keywordAware = false;   // 默认关（CHAT.md）
    bool minigameEnabled = true; // 默认开（扫雷已实现；可关闭以隐藏入口）

    // ---- P6 新增设置项：按 SETTINGS.md §3「新增项写入 json_ext（JSON）」落库 ----
    // 不新建列，随 jsonExt 序列化；读写由 SettingsRepo 统一负责（缺省即默认值）。
    bool petEnabled = true;    // 桌宠显示开关（关闭后仍有唤回入口）
    bool nightQuiet = true;    // 深夜静默（23:00–05:59 不主动发言）
    bool dragInertia = true;   // 拖拽松手惯性滑行

    // 小游戏（扫雷）：上次选择的难度（落库 json_ext）
    int minigamePreset = 0;      // core::MinePreset 整数值（0 初级 / 1 中级 / 2 高级 / 3 自定义）
    int minigameCustomWidth = 9; // 自定义网格宽（仅当 preset == 自定义时使用）
    int minigameCustomHeight = 9;
    int minigameCustomMines = 10;

    // 小游戏（鲸鱼娘找小猫）：上次选择的难度（core::RfkDifficulty 整数值，落库 json_ext）
    int kittenDifficulty = 0; // 0 浅滩 / 1 珊瑚湾 / 2 深海遗迹

    // 小游戏（国际象棋）：引擎路径（空 = 回退默认目录）、引擎棋力档位、玩家执白与否
    QString chessEnginePath;      // UCI 引擎可执行文件路径（用户自行准备，落库 json_ext）
    int chessDifficulty = 0;      // core::ChessLevel 下标（0 入门 / 1 休闲 / … / 5 大师）
    bool chessHumanIsWhite = true; // 玩家是否执白（先手）

    // ---- P7 新增设置项：同样落 json_ext（JSON），不新建列 ----
    // 见 docs/SETTINGS.md §2、docs/CONTEXT-API.md §5。
    bool workAwareEnabled = false;  // 工作状态感知（默认**关**：隐私优先，见 README §5.1）
    bool contextApiEnabled = false; // 本地 Context API 总开关（默认**关**：关闭时不监听任何端口）
    int contextApiPort = 0;         // 监听端口；0 = 由系统分配（仍只绑定 127.0.0.1）
    QString contextApiToken;        // 访问令牌；**HTTP 通道强制非空**（空 = 只启用命名管道，
                                   // 不监听 HTTP 端口；见 docs/CONTEXT-API.md §5.1）

    // P7.5：ACP / IDE 显式信号（默认**关**：隐私优先）
    //   acpSignalPath 为空 = 数据目录下的 acp-signals.jsonl（见 docs/CONTEXT-API.md §6）
    bool acpEnabled = false;
    QString acpSignalPath;

    // P7.6：ACP（Agent Client Protocol）客户端——由 DeepSeek Harness 提供实时 agent 状态
    //   acpDshPath 为空 = **不启动** ACP 子进程（仅保留上面的文件信号源）
    QString acpDshPath;   // dsh 入口（如 <npm-global>/@deepseek-ai/dsh/lib/bin.js）
    QString acpProfile;   // dsh profile 名（空 = "acp"，其 ACP 走 stdio）
    QString acpWorkspace; // 会话工作目录（空 = 数据目录）

    // ---- 【EX3 已移除】原 EX1.4 的「外部游戏陪玩」设置项 game_companion_enabled /
    //      game_profile_path 随外部游戏陪玩一并移除；旧库中的这两个键由
    //      SettingsRepo::purgeLegacyGameCompanionKeys() 在启动时清理（见 docs/release.md）。
    //      小游戏陪玩的设置项将在 EX4 需要时新增。 ----

    // ---- P8 新增设置项：同样落 json_ext（JSON），不新建列 ----
    // 预设对话（docs/DIALOGUE.md）：默认**开**（低频主动提问，受「静息 + 非深夜 + 气泡空闲」门槛约束）
    bool dialogueEnabled = true;
    // 天气（彩云天气 v3）：**key 或城市为空 = 完全不联网**（隐私优先，同参考项目口径）
    QString weatherKey;      // 彩云天气 API key（个人免费 key）
    QString weatherLocation; // 城市名（如「上海」）或经纬度（如「116.23,39.93」）

    // ---- P10 工作台（工作能力插件）新增设置项：同样落 json_ext（JSON），不新建列 ----
    //   work_enabled      会话期间「戳一戳」是否在**生成的脚本**里插一句俏皮话（默认**关**）
    //   work_output_dir   脚本产出目录（空 = 未配置：面板提示先选目录，**绝不猜测目录**）
    //   work_duration_min 会话时长（分钟；预设 5 / 15 / 25 / 45，非法值回落 25）
    // 说明：旧 `code_egg_enabled` / `code_egg_workspace`（往**用户源码工作区**藏话）已随 P10 迁移
    //       退役，保留在库中但**不再读写**（见 docs/ARCHITECTURE.md 附录 D.4、docs/SETTINGS.md）。
    bool workEnabled = false;
    QString workOutputDir; // 目标产出目录；空 = 不产出
    int workDurationMin = 25;

    // ---- 2026-10-04 立绘激活 18（sweep）：回收站清理提醒 ----
    // 以随机间隔（5–10 分钟）轮询回收站，非空时展示 sweep 立绘并发送清理提醒。
    // 默认**开**：纯读取系统回收站计数，无副作用、无联网、无写入。
    bool recycleBinReminderEnabled = true;

    // ---- EX6（2026-10-10）随机闪现：以随机间隔（2–8 分钟）把桌宠瞬时换到屏幕另一处 ----
    // 默认**关**：属「主动打扰型」行为（会改变桌宠位置），遵循本项目
    // 「可预期优先，侵入性功能默认关」的口径（与 work_enabled 同）。
    bool flickerEnabled = false;

    // ---- 鲸鱼娘的日记本（docs/DIARY-BOOK.md）：每日空闲 100 秒后触发一次写日记 ----
    // 默认关：会打开记事本并调用外部 KeyboardInputEmulator 模拟输入。
    bool diaryEnabled = false;
    // 外部输入工具路径（空 = 按 <数据目录>/tools 或 <应用目录>/tools 约定查找）
    QString diaryEmulatorPath;

    // ---- EX8（2026-10-11）工作台「学习」栏：已导入的学习条目 ----
    //   study_imported  JSON 数组文本：功能块条目只落 id（元数据 / 正文实时取自内容层），
    //                  外部代码条目另落 title / body。空串 = 尚未导入过任何条目
    //                  （见 docs/STUDY.md §5；由学习页写入、宿主按 applySettings 注入）。
    QString studyImported;

    // ---- EX9（界面与交互优化）：交互手感阈值 ----
    //   edge_snap_px     贴边判定阈值（px）；0 = 关闭贴边（不吸附、不换探头立绘）
    //   bubble_stream_ms 打字速度：每字间隔（ms，10–500）
    //   bubble_ttl_ms    气泡默认停留时长（ms，500–60000；仅当台词没有显式 ttl 时使用）
    int edgeSnapPx = 20;
    int bubbleStreamMs = 40;
    int bubbleTtlMs = 4000;

    // ---- EX10：外部语料库 ----
    //   corpus_external_enabled 是否把外部目录里的 .json 追加进语料（默认**关**：可预期优先）
    //   corpus_dir              外部语料目录；空 = 数据目录下的 corpus/（不猜测其它位置）
    bool corpusExternalEnabled = false;
    QString corpusDir;

    // ---- EX12：运行日志 ----
    //   log_level 落盘级别（debug / info / warning / error；默认 info）
    //   日志文件固定写 <数据目录>/logs/whalepet-YYYYMMDD.log（保留 7 天）
    QString logLevel = QStringLiteral("info");

    // ---- EX14：语音播报（离线扩展包；docs/VOICE.md §5）----
    //   voice_enabled            总开关（默认**关**：避免升级后突然出声）
    //   voice_volume             音量 0–100（默认 70；应用侧做感知线性化）
    //   voice_pack_dir           语音包目录（空 = 无语音；指向含 manifest.json 的目录）
    //   voice_click_debounce_ms  点击去抖阈值（0–2000，默认 500；0 = 关闭去抖）
    bool voiceEnabled = false;
    int voiceVolume = 70;
    QString voicePackDir;
    int voiceClickDebounceMs = 500;

    // ---- EX15：受限外部游戏陪玩（仅自研游戏；docs/EXTERNAL-BRIDGE.md）----
    //   external_companion_enabled       总开关（默认**关**：未启用时不读文件、零开销）
    //   external_companion_path          快照文件；空 = <数据目录>/bridge/vstock.json
    //   external_companion_poll_seconds  轮询秒数（夹取 5–300，默认 30）
    //   external_companion_show_notices  是否展示桥接提供的文本通知（默认开）
    bool externalCompanionEnabled = false;
    QString externalCompanionPath;
    int externalCompanionPollSeconds = 30;
    bool externalCompanionShowNotices = true;

    // 向后兼容的扩展项：新增设置不建新列，直接写这里（JSON 字符串）。
    // SettingsRepo::save 会把上面三个 P6 键合并进来，并保留这里已有的其它未知键。
    QString jsonExt;
};

} // namespace whalepet::model
