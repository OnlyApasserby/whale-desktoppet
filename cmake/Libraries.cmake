# ---------------------------------------------------------------------------
# 模块：Libraries —— 全部静态库目标定义
# 职责：定义工程内所有静态库 target 及其源文件、include 路径、链接依赖：
#   whalepet_core      零 Qt UI 依赖的核心逻辑
#   whalepet_model     数据层（Qt6::Core + Qt6::Sql）
#   whalepet_platform  桌面环境感知（Win32）
#   whalepet_gamestate 游戏状态只读读取底座（EX1）
#   whalepet_plugin    通用能力总线（P7）
#   whalepet_contextapi 本地 Context API（P7）
#   whalepet_view      视图与 viewmodel 层（供 WhalePet 与测试复用）
# 依赖：CompileOptions（全局编译选项）、QtDependencies（Qt6 target 可用）。
# 说明：由顶层通过 include() 引入，与顶层共享同一变量作用域。
#       模块内目标按“底层 → 上层”顺序定义，后定义者可链接前序目标。
# ---------------------------------------------------------------------------

# ---------------------------------------------------------------------------
# Core 静态库：零 Qt UI 依赖（仅 C++17 标准库），可脱离界面单测
# ---------------------------------------------------------------------------
qt_add_library(whalepet_core STATIC
    src/core/PoseNames.h
    src/core/PoseCatalog.h
    # 桌面四边框贴边判定（纯逻辑，零 Qt 依赖，见 docs/PRESENTATION.md §3.1）
    src/core/DesktopEdge.h
    src/core/PetTypes.h
    src/core/IRandom.h
    src/core/LineTable.h
    src/core/LineTable.cpp
    src/core/PetStateMachine.h
    src/core/PetStateMachine.cpp
    src/core/GrowthRules.h
    src/core/ChatRules.h
    src/core/Calendar.h
    # 节日换装（公历固定日 + 农历小表；零 Qt 纯函数，见 docs/STATE-MACHINE.md §5.1）
    src/core/FestivalRules.h
    src/core/Achievements.h
    src/core/Quests.h
    src/core/SigninRules.h
    src/core/MiniGameTypes.h
    src/core/Minesweeper.h
    src/core/Minesweeper.cpp
    src/core/RobotKitten.h
    src/core/RobotKitten.cpp
    # 小游戏：国际象棋（纯逻辑：FEN / 合法着法 / 王车易位 / 过路兵 / 升变 / 将死逼和 / 结算折算）
    src/core/Chess.h
    src/core/Chess.cpp
    # 小游戏：接 Token（纯逻辑：下落接取 / 白饭结束 / 目标通关 / 时限 / 连击与节奏档 / 结算折算）
    src/core/TokenCatch.h
    src/core/TokenCatch.cpp
    # P7：工作状态（含 Coding / Vibe Coding 判据）—— 零 Qt 纯逻辑，可脱 UI 单测
    src/core/WorkState.h
    src/core/WorkState.cpp
    src/core/WorkStateRules.h
    src/core/WorkStateRules.cpp
    # EX1：游戏陪玩状态（GameSample / GameCompanionRules / 特殊场景）—— 零 Qt 纯逻辑，可脱 UI 单测
    src/core/GameState.h
    src/core/GameState.cpp
    # EX4：小游戏陪玩的中立状态契约与中立判定（GameSnapshot / MiniGameCompanion）—— 零 Qt
    src/core/GameSnapshot.h
    src/core/MiniGameCompanion.h
    src/core/MiniGameCompanion.cpp
    # EX15：外部游戏桥接的文本通知规则（语气 → 既有立绘白名单 / 文本净化 / 过期判定）—— 零 Qt
    src/core/GameNoticeRules.h
    src/core/GameNoticeRules.cpp
    # P8：时段常驻立绘（日间 / 傍晚 / 深夜 + 深夜唤醒窗口）—— 零 Qt 纯逻辑
    src/core/DaySlotRules.h
    # P8：工作立绘池（work-* 轮转 + 编程族 running + 热词 / ACP 联动）
    src/core/WorkPosePool.h
    src/core/WorkPosePool.cpp
    # P8：预设对话（用户提问 → 鲸鱼娘回答；语料解析 + 五选一选项池）
    src/core/PresetDialogue.h
    src/core/PresetDialogue.cpp
    src/core/DialogueOptions.h
    src/core/DialogueOptions.cpp
    src/core/DialoguePoseRules.h
    # P8：天气类型判定（彩云天气中文描述 → 类型 → 立绘）
    src/core/WeatherRules.h
    src/core/WeatherRules.cpp
    # P10：代码彩蛋（迁移后**只剩**俏皮话池与注释渲染；改写用户源码的机制已退役）
    src/core/CodeEasterEgg.h
    src/core/CodeEasterEgg.cpp
    # P10：「桌宠互动（菜单选项）」通道（优先级仅低于深夜；工作会话常驻表现走这里）
    src/core/MenuInteraction.h
    # P10：预制 Python 功能块（唯一索引解析 / 脚本组装 / 彩蛋注释插入；零 Qt 纯逻辑）
    src/core/PythonBlocks.h
    src/core/PythonBlocks.cpp
    # EX8：学习页的 import 归位与去重（零 Qt 纯逻辑；见 docs/STUDY.md §4）
    src/core/PythonImports.h
    src/core/PythonImports.cpp
    # EX6：随机闪现的**落点抽样与随机间隔**（零 Qt 纯逻辑，可脱界面单测）
    src/core/RandomFlickerRules.h
    # P11：绘画模块的纯逻辑层（零 Qt）—— 随机配色 / 抽象画笔触序列 / 线条画骨架 / 画板笔触模型
    src/core/DrawingPalette.h
    src/core/DrawingPalette.cpp
    src/core/AbstractArt.h
    src/core/AbstractArt.cpp
    src/core/LineArt.h
    src/core/LineArt.cpp
    src/core/CanvasBoard.h
    src/core/CanvasBoard.cpp
    # EX11：房间舞台几何（可行走梯形夹取 / 纵深缩放）与逐帧动画帧索引 —— 零 Qt，可脱 UI 单测
    src/core/RoomStage.h
    src/core/SpriteClip.h
    # 鲸鱼娘的日记本：输入剧本模型 / 最终正文推算 / 每日空闲触发规则（零 Qt 纯逻辑）
    src/core/DiaryScript.h
    src/core/DiaryScript.cpp
)
target_include_directories(whalepet_core PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")

# ---------------------------------------------------------------------------
# Model 静态库：Qt6::Core + Qt6::Sql（**不链接 Widgets**），可 headless 单测
#   —— 连接/建表/迁移/事务/降级 + 仓储。见 docs/DATA-MODEL.md §4
# ---------------------------------------------------------------------------
qt_add_library(whalepet_model STATIC
    src/model/DataPaths.h
    src/model/DataPaths.cpp
    src/model/PetStateData.h
    src/model/SettingsData.h
    src/model/Schema.h
    src/model/Schema.cpp
    src/model/Database.h
    src/model/Database.cpp
    src/model/PetStateRepo.h
    src/model/PetStateRepo.cpp
    src/model/SettingsRepo.h
    src/model/SettingsRepo.cpp
    src/model/AchievementRepo.h
    src/model/AchievementRepo.cpp
    src/model/QuestRepo.h
    src/model/QuestRepo.cpp
    src/model/SigninRepo.h
    src/model/SigninRepo.cpp
    src/model/DiaryRepo.h
    src/model/DiaryRepo.cpp
    src/model/HotwordRepo.h
    src/model/HotwordRepo.cpp
)
target_include_directories(whalepet_model PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(whalepet_model
    PUBLIC Qt6::Core Qt6::Sql whalepet_core
)

# ---------------------------------------------------------------------------
# Platform 静态库（P7 净增）：桌面环境感知的**接口**与实现
#   —— 只依赖 Core/Qt6::Core，不依赖 Widgets，可在 headless 下单测
#   —— P7.1：Win32 真实采集（前台窗口 / 进程名 / 空闲 / 键鼠计数 / 会话状态）
#      + Win32 文本工具（宽字符 → UTF-8 / 路径取文件名，纯函数、可脱系统单测）
# ---------------------------------------------------------------------------
qt_add_library(whalepet_platform STATIC
    src/platform/DesktopObserver.h
    src/platform/DesktopObserver.cpp
    src/platform/EmptyDesktopObserver.h
    src/platform/EmptyDesktopObserver.cpp
    src/platform/Win32TextUtil.h
    src/platform/Win32TextUtil.cpp
    # 鲸鱼娘的日记本：用户空闲 / 前台窗口 / 记事本查找与关闭探针
    src/platform/WindowProbe.h
    src/platform/WindowProbe.cpp
)
target_include_directories(whalepet_platform PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(whalepet_platform PUBLIC Qt6::Core whalepet_core)

# Win32 采集实现只用 Windows 平台编译（windows.h）；
# 需要 user32：GetForegroundWindow / GetLastInputInfo / SystemParametersInfoW /
#              OpenInputDesktop / SetWindowsHookExW 均在其中。
if(WIN32)
    target_sources(whalepet_platform PRIVATE
        src/platform/Win32DesktopObserver.h
        src/platform/Win32DesktopObserver.cpp
        # P11：屏幕取色的 Win32 底座（1×1 BitBlt 取色 + 系统 Magnification API 放大镜）
        src/platform/Win32ScreenColorPicker.h
        src/platform/Win32ScreenColorPicker.cpp
    )
    target_link_libraries(whalepet_platform PUBLIC user32 advapi32)
    # P11：BitBlt / CreateDCW / GetDIBits 在 gdi32；MagInitialize / MagSetWindowSource 等在
    # magnification —— 两者都是 Windows SDK 随附的系统库（**非第三方依赖**）；
    # 该口径已由用户在 2026-10-11 明确同意，见 docs/DRAWING.md §5.1。
    target_link_libraries(whalepet_platform PRIVATE gdi32 magnification)
endif()

# ---------------------------------------------------------------------------
# 【EX3 已移除】whalepet_gamestate（EX1 外部游戏陪玩的只读读取底座）
#   —— 原 31 个源文件已整体移至 dump/src/gamestate（不入库），本目标不再编译。
#   —— 陪玩的判定/状态机通道/编排保留在 whalepet_core 与 whalepet_view 中，
#      数据源抽象改为 viewmodel::IGameCompanionSource（见 docs/ARCHITECTURE.md 附录 B）。
# ---------------------------------------------------------------------------

# ---------------------------------------------------------------------------
# Plugin 静态库（P7 净增）：通用能力总线（三层插件共用）
#   —— 能力协议 / 插件注册表 / 内置层装载器 / DLL 与外部进程装载器
#   —— 只依赖 Qt6::Core（JSON 序列化）+ whalepet_core，**不依赖 Widgets**
#   —— 不依赖 view / model：PluginContext 只持有前向声明的指针（见 PluginInterface.h）
# ---------------------------------------------------------------------------
qt_add_library(whalepet_plugin STATIC
    src/plugin/Capability.h
    src/plugin/Capability.cpp
    src/plugin/PluginInterface.h
    src/plugin/PluginRegistry.h
    src/plugin/PluginRegistry.cpp
    # P9-C：UI 宿主契约（G1）与贡献点协议（G2）——QWidget 仅前向声明，不引入 Qt6::Widgets
    src/plugin/ui/IPluginUiHost.h
    src/plugin/ui/PluginContribution.h
    src/plugin/builtin/BuiltinPluginLoader.h
    src/plugin/builtin/BuiltinPluginLoader.cpp
    src/plugin/dll/IPluginFactory.h
    src/plugin/dll/DllPluginLoader.h
    src/plugin/dll/DllPluginLoader.cpp
    # P7.4：外部进程插件（MCP Client）——配置规格 / stdio 客户端 / 单进程会话 / 编排
    src/plugin/process/ProcessServerSpec.h
    # P9-B：plugins.json 的纯逻辑解析（从宿主下沉，可脱 UI 单测）
    src/plugin/process/ProcessPluginConfig.h
    src/plugin/process/ProcessPluginConfig.cpp
    src/plugin/process/McpStdioClient.h
    src/plugin/process/McpStdioClient.cpp
    src/plugin/process/McpPluginSession.h
    src/plugin/process/McpPluginSession.cpp
    src/plugin/process/ProcessPluginLoader.h
    src/plugin/process/ProcessPluginLoader.cpp
)
target_include_directories(whalepet_plugin PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(whalepet_plugin PUBLIC Qt6::Core whalepet_core)

# ---------------------------------------------------------------------------
# ContextApi 静态库（P7 净增）：本地 Context API（对外接口）
#   —— JSON-RPC 分发核心 + 双通道（MCP stdio / 本机回环 HTTP）+ ACP 预留接口
#   —— 通过 contextapi::IContextProvider 取数据，**不反向依赖 view**（避免循环依赖）
# ---------------------------------------------------------------------------
qt_add_library(whalepet_contextapi STATIC
    src/contextapi/IContextProvider.h
    src/contextapi/ContextSnapshot.h
    src/contextapi/ContextSnapshot.cpp
    src/contextapi/JsonRpcDispatcher.h
    src/contextapi/JsonRpcDispatcher.cpp
    src/contextapi/ContextApiService.h
    src/contextapi/ContextApiService.cpp
    src/contextapi/builtin/ContextCapabilities.h
    src/contextapi/builtin/ContextCapabilities.cpp
    src/contextapi/transport/StdioTransport.h
    src/contextapi/transport/StdioTransport.cpp
    src/contextapi/transport/LocalHttpTransport.h
    src/contextapi/transport/LocalHttpTransport.cpp
    # P7.2：本地命名管道通道（QLocalServer；每连接复用 StdioTransport，供 whalepet-mcp.exe 连接）
    src/contextapi/transport/LocalPipeTransport.h
    src/contextapi/transport/LocalPipeTransport.cpp
    src/contextapi/ISignalSource.h
    src/contextapi/IAgentBridge.h
    # P7.5：ACP 预留接口的具体实现（显式信号源 / Agent 会话桥接 / 信号→工作态映射）
    src/contextapi/acp/AcpSignalSource.h
    src/contextapi/acp/AcpSignalSource.cpp
    src/contextapi/acp/AcpAgentBridge.h
    src/contextapi/acp/AcpAgentBridge.cpp
    src/contextapi/acp/AcpSignalRules.h
    src/contextapi/acp/AcpSignalRules.cpp
    # P7.6：ACP（Agent Client Protocol）session/update → CoreSignal 纯映射
    src/contextapi/acp/AcpEventMapper.h
    src/contextapi/acp/AcpEventMapper.cpp
    # P7.6：ACP 客户端（NDJSON over stdio + 子进程生命周期 + 会话方法）
    src/contextapi/acp/AcpClient.h
    src/contextapi/acp/AcpClient.cpp
)
target_include_directories(whalepet_contextapi PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
target_link_libraries(whalepet_contextapi
    PUBLIC Qt6::Core Qt6::Network whalepet_core whalepet_plugin
)

# ---------------------------------------------------------------------------
# 视图静态库（供 WhalePet 与测试复用）
# ---------------------------------------------------------------------------
qt_add_library(whalepet_view STATIC
    src/common/PetVisuals.h
    src/common/UiPalette.h
    # P12：冷启动分点计时（M12；WhalePet 与 UI 测试共用）
    src/common/StartupTrace.h
    src/common/StartupTrace.cpp
    # EX12：运行日志落盘 + 级别开关（qInstallMessageHandler；仅本地文件，零第三方依赖）
    src/common/AppLog.h
    src/common/AppLog.cpp
    # EX13/O3：单实例门（QLockFile；失败一律降级放行，见 ROADMAP-EX13 §1.2）
    src/common/SingleInstanceGuard.h
    src/common/SingleInstanceGuard.cpp
    # EX10：语料库加载器（内置 JSON + 外部目录；设置页「语料库」页共用）
    src/viewmodel/CorpusLoader.h
    src/viewmodel/CorpusLoader.cpp
    # EX14：语音播报（离线扩展包）—— 键计算 / 播报规则 / 包索引 / 播放服务
    src/viewmodel/AudioKey.h
    src/viewmodel/AudioKey.cpp
    src/viewmodel/AudioRules.h
    src/viewmodel/AudioRules.cpp
    src/viewmodel/IVoiceSink.h
    src/viewmodel/VoicePackLoader.h
    src/viewmodel/VoicePackLoader.cpp
    src/view/AudioService.h
    src/view/AudioService.cpp
    src/view/AssetsResource.h
    src/view/AssetsResource.cpp
    src/view/PoseImageLoader.h
    src/view/PoseImageLoader.cpp
    src/view/PoseLibrary.h
    src/view/PoseLibrary.cpp
    src/view/PoseView.h
    src/view/PoseView.cpp
    src/view/SpeechBubble.h
    src/view/SpeechBubble.cpp
    src/view/PetWindow.h
    src/view/PetWindow.cpp
    src/view/StatusPanel.h
    src/view/StatusPanel.cpp
    # P9-C：UI 宿主上下文（G1）与贡献点分发（G2）+ 试点 UI 面板型插件（状态面板）
    src/view/ui/UiContributionHost.h
    src/view/ui/UiContributionHost.cpp
    src/view/ui/StatusPanelUiPlugin.h
    src/view/ui/StatusPanelUiPlugin.cpp
    # P10：工作台面板（工作能力插件的视图；顶层工具窗，由插件懒建并拥有）
    # P11：面板升级为**页签容器**（第 1 页「干活」+ 插件贡献的 WorkbenchPage 页）
    src/view/ui/WorkBenchPanel.h
    src/view/ui/WorkBenchPanel.cpp
    # P11：绘画模块（工作台三页 + 屏幕取色覆盖层；插件经 WorkbenchPage 贡献点接入）
    src/view/ui/DrawingColors.h
    src/view/ui/DrawingShapes.h
    src/view/ui/DrawingShapes.cpp
    src/view/ui/ColorSwatch.h
    src/view/ui/ColorSwatch.cpp
    src/view/ui/AbstractArtView.h
    src/view/ui/AbstractArtView.cpp
    src/view/ui/LineArtView.h
    src/view/ui/LineArtView.cpp
    src/view/ui/DrawingBoardView.h
    src/view/ui/DrawingBoardView.cpp
    src/view/ui/ScreenColorPickerOverlay.h
    src/view/ui/ScreenColorPickerOverlay.cpp
    src/view/ui/DrawingUiPlugin.h
    src/view/ui/DrawingUiPlugin.cpp
    # EX8：工作台「学习」页（页签容器的一个 WorkbenchPage 贡献点；插件与页面同 P11 范式的分工）
    src/view/ui/StudyPanel.h
    src/view/ui/StudyPanel.cpp
    src/view/ui/StudyUiPlugin.h
    src/view/ui/StudyUiPlugin.cpp
    # EX11：鲸鱼娘的房间（唯一背景 + 可拖拽角色；观赏型，不结算、不产生收益）
    src/view/WhaleRoomWindow.h
    src/view/WhaleRoomWindow.cpp
    src/view/ui/RoomUiPlugin.h
    src/view/ui/RoomUiPlugin.cpp
    src/view/ContentPanel.h
    src/view/ContentPanel.cpp
    src/view/SettingsDialog.h
    src/view/SettingsDialog.cpp
    src/minigame/MiniGamePlugin.h
    # EX4：小游戏插件的「陪玩状态自描述」可选接口（插件侧唯一新增点）
    src/minigame/MiniGameCompanionSource.h
    src/minigame/MiniGameRegistry.h
    src/minigame/MiniGameRegistry.cpp
    # P7：小游戏插件 → 通用能力总线的兼容适配（MiniGameRegistry 本身零改动，见 §7）
    src/minigame/MiniGameCompatAdapter.h
    src/minigame/MiniGameCompatAdapter.cpp
    src/minigame/minesweeper/MinesweeperPlugin.h
    src/minigame/minesweeper/MinesweeperPlugin.cpp
    src/minigame/minesweeper/MinesweeperView.h
    src/minigame/minesweeper/MinesweeperView.cpp
    src/minigame/kitten/KittenPlugin.h
    src/minigame/kitten/KittenPlugin.cpp
    src/minigame/kitten/KittenView.h
    src/minigame/kitten/KittenView.cpp
    # 小游戏：国际象棋（外部 UCI 引擎经 QProcess 驱动，UI 不阻塞）
    src/minigame/chess/ChessPlugin.h
    src/minigame/chess/ChessPlugin.cpp
    src/minigame/chess/ChessView.h
    src/minigame/chess/ChessView.cpp
    src/minigame/chess/UciEngine.h
    src/minigame/chess/UciEngine.cpp
    # 小游戏：接 Token（视图 + 插件；EX4 陪玩自描述的实战测试用例）
    src/minigame/tokencatch/TokenCatchPlugin.h
    src/minigame/tokencatch/TokenCatchPlugin.cpp
    src/minigame/tokencatch/TokenCatchView.h
    src/minigame/tokencatch/TokenCatchView.cpp
    src/view/GlobalHotkey.h
    src/view/GlobalHotkey.cpp
    src/view/HotwordDialog.h
    src/view/HotwordDialog.cpp
    # P8：预设对话提问面板（无边框工具窗口，问题 + 1~3 个回答按钮）
    src/view/DialoguePanel.h
    src/view/DialoguePanel.cpp
    src/viewmodel/PosePresenter.h
    src/viewmodel/PosePresenter.cpp
    src/viewmodel/PetController.h
    src/viewmodel/PetController.cpp
    src/viewmodel/ChatService.h
    src/viewmodel/ChatService.cpp
    src/viewmodel/GrowthService.h
    src/viewmodel/GrowthService.cpp
    src/viewmodel/AchievementService.h
    src/viewmodel/AchievementService.cpp
    src/viewmodel/MiniGameService.h
    src/viewmodel/MiniGameService.cpp
    src/viewmodel/QuestService.h
    src/viewmodel/QuestService.cpp
    src/viewmodel/SigninService.h
    src/viewmodel/SigninService.cpp
    src/viewmodel/StomachService.h
    src/viewmodel/StomachService.cpp
    # 回收站清理提醒（2026-10-04 立绘激活 18 · sweep）：随机轮询回收站
    src/viewmodel/RecycleBinService.h
    src/viewmodel/RecycleBinService.cpp
    # EX6：随机闪现的随机调度（单次定时器 + 宿主门槛；落点抽样在视图层）
    src/viewmodel/FlickerService.h
    src/viewmodel/FlickerService.cpp
    # P7：感知采样调度 / 工作状态判定编排 / Context 数据提供者
    src/viewmodel/EnvironmentService.h
    src/viewmodel/EnvironmentService.cpp
    src/viewmodel/WorkStateService.h
    src/viewmodel/WorkStateService.cpp
    src/viewmodel/PetContextProvider.h
    src/viewmodel/PetContextProvider.cpp
    # P7.5：ACP 显式信号编排（轮询信号源 → 映射 → 覆盖性工作态）
    src/viewmodel/AcpSignalService.h
    src/viewmodel/AcpSignalService.cpp
    # 陪玩采样调度 / 判定编排 / 上报（EX3：数据源改为中立接口 IGameCompanionSource）
    src/viewmodel/IGameCompanionSource.h
    src/viewmodel/GameCompanionService.h
    src/viewmodel/GameCompanionService.cpp
    # EX4：陪玩侧「通用聚合」数据源（遍历小游戏自描述源，与具体玩法无关）
    src/viewmodel/MiniGameCompanionSource.h
    src/viewmodel/MiniGameCompanionSource.cpp
    # EX15：受限外部游戏陪玩（自研游戏文件快照 + 有序复合数据源）
    src/viewmodel/ExternalGameCompanionSource.h
    src/viewmodel/ExternalGameCompanionSource.cpp
    src/viewmodel/CompositeCompanionSource.h
    src/viewmodel/CompositeCompanionSource.cpp
    # P8：预设对话编排（问题池刷新 / 三选一回答 / 独立立绘池）与彩云天气接入
    src/viewmodel/DialogueService.h
    src/viewmodel/DialogueService.cpp
    src/viewmodel/WeatherService.h
    src/viewmodel/WeatherService.cpp
    # 鲸鱼娘的日记本：日记语料加载 + 每日一次 / 空闲 100s 调度 + 记事本/外部输入工具编排
    src/viewmodel/DiaryCorpus.h
    src/viewmodel/DiaryCorpus.cpp
    src/viewmodel/DiaryService.h
    src/viewmodel/DiaryService.cpp
    # P10：工作台会话（预制 Python 功能块 → 到时 / 手动产出脚本；会话内至多一次插俏皮话）
    src/viewmodel/WorkService.h
    src/viewmodel/WorkService.cpp
    # EX8：工作台「学习」栏的条目模型与编排（导入清单 / 只读阅读 / 拼接预览 / JSON 往返）
    src/viewmodel/StudyService.h
    src/viewmodel/StudyService.cpp
    # P9-A：宿主服务经 builtin 层注册化（养成 / 胃袋 / 对话 / 工作台 / 回收站 / 随机闪现）
    src/viewmodel/builtin/ServiceStatusCapability.h
    src/viewmodel/builtin/BuiltinServicePlugins.h
    src/viewmodel/builtin/BuiltinServicePlugins.cpp
    src/viewmodel/builtin/GrowthServicePlugin.h
    src/viewmodel/builtin/GrowthServicePlugin.cpp
    src/viewmodel/builtin/StomachServicePlugin.h
    src/viewmodel/builtin/StomachServicePlugin.cpp
    src/viewmodel/builtin/DialogueServicePlugin.h
    src/viewmodel/builtin/DialogueServicePlugin.cpp
    src/viewmodel/builtin/WorkServicePlugin.h
    src/viewmodel/builtin/WorkServicePlugin.cpp
    src/viewmodel/builtin/RecycleBinServicePlugin.h
    src/viewmodel/builtin/RecycleBinServicePlugin.cpp
    src/viewmodel/builtin/FlickerServicePlugin.h
    src/viewmodel/builtin/FlickerServicePlugin.cpp
    src/viewmodel/builtin/DiaryServicePlugin.h
    src/viewmodel/builtin/DiaryServicePlugin.cpp
    assets/assets.qrc
    resources/qt-ui/qt-ui.qrc
)
target_include_directories(whalepet_view PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/src")
# whalepet_core 用 PUBLIC：viewmodel 头文件（如 PetController.h）公开包含 core 头，
# 消费方（WhalePet / test_smoke）需要同样的 include 路径。
# whalepet_model 用 PUBLIC：PetWindow 持有 Database/GrowthService，消费方需要其 include 与 Qt6::Sql。
# P7：platform（感知）/ plugin（能力总线）/ contextapi（对外接口）同样 PUBLIC ——
#     测试目标需要直接构造这些类型的对象。
target_link_libraries(whalepet_view
    PUBLIC Qt6::Core Qt6::Gui Qt6::Widgets Qt6::Multimedia whalepet_core whalepet_model
           whalepet_platform whalepet_plugin whalepet_contextapi
)
# GlobalHotkey 用 RegisterHotKey / UnregisterHotKey（P6），需显式链接 user32
if(WIN32)
    target_link_libraries(whalepet_view PRIVATE user32)
    # RecycleBinService 用 SHQueryRecycleBin（回收站查询），需显式链接 shell32
    target_link_libraries(whalepet_view PRIVATE shell32)
endif()
