# 文档 ↔ 代码口径审计与统一方案（CONSISTENCY-AUDIT）

> 日期：2026-12-22　方式：只读扫描 + 并发子代理核查（设置/语音/打包、插件/外部接口、玩法/状态/语料/立绘）
> 范围：`README.md`、`docs/**`、`scripts/**`、`cmake/**`、`src/**`、`assets/**`、`tests/**`
> 用途：记录**文档声称与代码实施不一致**的条目、给出统一口径真值与修正优先级；本轮只对发布相关/高风险项做了同轮修正，其余按 §四 建议分批处理。

---

## 一、当前真值基线（2026-12-22）

| 口径 | 当前真值 | 真源 |
|---|---|---|
| 应用版本 | **0.4.1** | `CMakeLists.txt` `project(WhalePet VERSION ...)`（`WhalePet.exe` / `whalepet-mcp.exe` 均由该值注入 `WHALEPET_APP_VERSION`） |
| 测试目标数 | **48**（`cmake/Tests.cmake` 47 + `cmake/PluginExamples.cmake` 1；Windows 含 `test_win32_observer` / `test_dll_plugin`） | `cmake/**`；`docs/README.md` §六「当前测试目标数」；`test_docs_consistency` 断言 |
| 内置语料 | `builtin-lines.json` **772 条 / 123 场景**；`builtin-dialogue.json` **126 题 / 390 答**；`builtin-diary.json` **10 条** | `assets/corpus/*.json`；`tests/test_corpus`、`tests/test_docs_consistency` |
| 立绘 | **92 张 WebP**（3 张 peek：`home-peek` / `settings-peek` / `workbench-peek`；`home-peek` 仅问答 `q-edge` 用） | `assets/poses/poses.json`；`src/core/PoseNames.h` `kPoseCount=92`；`tests/test_pose_assets` |
| 贴边 | **仅左右**（20px 阈值；上/下边框不吸附、不切图） | `src/core/DesktopEdge.h`；`PetWindow::syncDesktopEdge()` |
| 小游戏 | **4 款**：扫雷 / 找小猫 / 国际象棋 / 接 Token；4 视图均实现 `companionSnapshot()` | `src/minigame/MiniGameRegistry.cpp` |
| 宿主服务插件 | **7 个插件 / 7 个 `service.*` 能力**：growth / stomach / dialogue / work / recycleBin / flicker / diary | `src/viewmodel/builtin/BuiltinServicePlugins.*`；`tests/test_service_plugins` |
| Context 内置能力 | **6 个**：`context.snapshot` / `context.environment` / `context.workState` / `context.gameState` / `pet.status` / `session.stats` | `src/contextapi/builtin/ContextCapabilities.cpp` |
| UI 贡献点 | **4 类**：`ContextMenu` / `TrayMenu` / `SettingsTab` / `WorkbenchPage` | `src/plugin/ui/PluginContribution.h` |
| 宿主窄回调 | **6 个**：`dialogueCanAsk` / `flickerAllowed` / `recycleBinAllowed` / `workOutputDirChosen` / `workbenchFillPages` / `diaryAllowed` | `src/viewmodel/builtin/BuiltinServicePlugins.h` |
| 设置面板页签 | **10 个**：外观与互动 / 内容与服务 / 语料库 / 智能感知 / 日常 / 成就墙 / 成长日记 / 小游戏 / 外部插件 / 数据与重置 | `src/view/SettingsDialog.cpp`；`tests/test_interaction` |
| 工作台页 | **5 页**：干活 / 学习 / 抽象画 / 线条画 / 画板（独立窗口，不是设置页签） | `src/view/ui/WorkBenchPanel.cpp`、`StudyUiPlugin`、`DrawingUiPlugin` |
| 踩坑记录 | **129 条**（`P-001` … `P-129`） | `docs/pitfalls/index.md` |
| 语音资产 | **本地独立资产**：音频/权重/语音包 zip 不入库、不随主包分发；主包零音频 | `docs/VOICE.md` §3.4；`scripts/package-release.ps1` 语音守卫；`.gitignore` `/dist/` |

> 统一原则：**计数类口径只认代码/资源/构建文件的唯一真源**，文档中的旧数字要么更新为当前真值，要么明确标注「截至 <日期> / <阶段> 的历史快照」。下表「建议」栏的优先级：**P0 = 发布/安全/正确性**，**P1 = 高影响口径**，**P2 = 中影响/文档陈旧**，**P3 = 低影响**。

---

## 二、本轮已直接修正（2026-12-22，随 0.4.1 发布）

| # | 问题 | 处理 |
|---|---|---|
| 1 | 打包脚本无语音资产守卫，旧 `dist/` 曾出现「portable 内含 voice-zh」污染包 | `scripts/package-release.ps1` 新增 4.5 守卫：打 zip/NSIS 前暂存目录出现任意音频 / `manifest.json` / `*voice-zh*` 即拒绝出包；`installer.nsi` `File /r` 同步排除 `*.mp3/*.wav/*.ogg/*voice-zh*` |
| 2 | `installer.nsi` 卸载清单漏 `multimedia/`（EX14 起安装含 `multimedia/windowsmediaplugin.dll`） | 卸载 Section 补 `RMDir /r "$INSTDIR\multimedia"`；`docs/packages.md` §2 对应表与 §6.3 判据同步补充 |
| 3 | `VOICE.md` 第 4 键写 `voice_bubble_follow`、行为写 `AudioRules::maySpeak` / 1.5s 同键、测试写 `IAudioSink` + `AudioService::setSink` | `docs/VOICE.md` 已按实现修正：`voice_click_debounce_ms`、`PosePresenter::voiceUsable()`、`click.*` 去抖、`test_voice` 不构造 `AudioService` / 无 `IAudioSink`；§4.1 去掉「待 owner 确认」；§8 M-V3/M-V4 回填实测 |
| 4 | 语音本地资产口径未写入打包文档，旧路径 `dist/WhalePet/` 与旧暂存残留说法 | `docs/packages.md` 新增 §3.2「语音扩展包（本地独立资产）」；同步 `docs/VOICE.md` §3.4；旧路径改 `<版本>-portable`；`/dist/` 仍不入库 |
| 5 | `tools/__pycache__/voice_pack.cpython-314.pyc` 被 git 跟踪 | `git rm --cached` 并移出索引；`.gitignore` 增加 `__pycache__/`、`*.pyc` |
| 6 | `whalepet-mcp.exe` 版本硬编码 `0.2.0` | `cmake/Executables.cmake` 为 `whalepet-mcp` 注入 `WHALEPET_APP_VERSION=${PROJECT_VERSION}`，`src/app/mcp_bridge_main.cpp` 改用该宏 |
| 7 | 版本升至 0.4.1 后根 README/发布文档/安装器兜底/脚本示例仍是 0.4.0/0.3.0 | 已同步 `CMakeLists.txt`、`README.md`、`docs/release.md`、`docs/packages.md`、`docs/BUILD.md` 示例、`scripts/installer.nsi` 兜底、`scripts/package-release.ps1` 示例 |
| 8 | 根 README 高可见错误：四边框贴边、右键菜单开关、设置页列表、空 `assets/lines/`、测试数 36/37 | 已按当前实现修正关键段（左右贴边、开关只在设置面板、10 页签/工作台独立 5 页、`assets/corpus/`、测试 48、版本 0.4.1、语音/日记本特性条目与文档索引） |

> 说明：上述修正均未改变业务代码行为（仅打包守卫 / NSIS 卸载 / 版本宏 / 文档）；`mcp_bridge` 版本宏属于展示版本修正。

---

## 三、待处理差异清单（按优先级）

### P0（正确性/发布风险，建议下一轮优先）

| # | 文档口径 | 代码/资源实际 | 建议统一口径 |
|---|---|---|---|
| A1 | `docs/release.md` 旧台账：0.4.0 最新只到 2026-11-15，未登记 EX15；dist 中 0.4.0-portable 含语音/data/stomach | 0.4.1 已按新发布流程重出并干净封包（见 release.md §三）；旧 0.4.0 目录为历史遗留 | 明确「当前发布产物以 0.4.1 三产物为准；旧 0.4.0 目录仅历史留存，不用于交付」；release.md 已登记 0.4.1 |
| A2 | `docs/packages.md` 称 portable.zip 含空 `engine/` 目录 | `Compress-Archive -Path portable\*` 不写入空目录（zip 无 `engine/`），仅免安装目录/安装版有 | 二选一：① 改脚本用 .NET `ZipArchive` 写入空 `engine/` 条目并把 zip 检查纳入 §8.2；② 文档统一改为「免安装目录/安装版含空 `engine/`；portable.zip 解压后无空目录，可由游戏窗口指定引擎路径」。建议 **②（最小改动）**，若用户坚持 zip 含空目录再改脚本 |
| A3 | `docs/EXTERNAL-BRIDGE.md`：`external_companion_path` 留空默认 `<数据目录>/bridge/vstock.json`；`sessionId` 缺失保留旧值；`notices.seq` 非递增丢弃 | `PetWindow.cpp:1615-1627` 用 `AppDataLocation`（非 `DataPaths` 选定数据目录）；`ExternalGameCompanionSource.cpp:293-297` 缺失置空触发新局；`seq` 只过滤 `<0`，靠排序+去重 | ① 建议改代码：默认路径改用 `defaultCorpusDir()` 同口径的数据目录（内存库回退 AppData）；② 缺失 `sessionId` 保留上一帧；③ 帧内 `seq` 严格单调过滤（丢弃不大于前一条）。文档保持现口径，配测试 |
| A4 | `docs/GAMEPLAY.md`：成长日记最多 80 条；同一天同类事件只记一条 | `DiaryRepo::trimTo(80)` 只在测试调用，写入不裁剪；`appendDaily` 实际按 `kind AND detail` 去重 | 产品决策：若要 80 条上限 → 在 `appendDaily`/`append` 后强制裁剪并补测；文档改为「同日同类同文案去重；保留上限 80 条」。若暂不做 → 文档标注「`trimTo` 接口预留，当前未强制」 |

### P1（高影响口径，建议文档专项修正）

| # | 文档口径 | 代码实际 | 建议统一口径（改文档，不改代码） |
|---|---|---|---|
| B1 | `SETTINGS.md`：9 页签、陪伴表现 8 开关、预设对话/工作台在 `buildAppearanceTab`；`SettingsDialog.h` 注释同为 9 | 10 页签（含语料库）；陪伴表现 9 开关 + 外部输入工具路径 + 立绘尺寸；预设对话/工作台/语音/外部陪玩在 `buildContentTab` | 页签列全 10 个；统一「陪伴表现：9 个开关 + 外部输入工具路径 + 立绘尺寸；交互手感 3 项」；函数/页名改为 `buildContentTab`；同步 `SettingsDialog.h` 注释 |
| B2 | `STATE-MACHINE.md` 多处把已接入的 `failure/sleep/greet/wink/celebrate` 写成未接入；`QuestDone→success`；`daily-*` 仅两项；§1.1 工作态映射与 §1.3 冲突 | `IdleRules` / `PetStateMachine` 已接入上述姿态；`QuestDone→daily-done`；日间池含 coffee/cooking/eat/fishing/painting/picnic/shower、睡眠 `daily-stretch`、`daily-melt`；编程族统一 `running`、Reading/Meeting 走 `work-*` 池 | 以 `IdleRules.h` + `PetStateMachine.cpp` 为真源重写 §1.1/姿态表；`success` 标注「仅问答按题立绘池，非状态机输出」 |
| B3 | `CHAT.md`：关键词 21 项 / 30 组 / 11 项非 meme；`STATE-MACHINE.md` 同写 21 项 | `ChatRules.h` 32 组触发词 / 23 项立绘映射（10 项 meme-* + 13 项非 meme-*；含 `poor`、`tool`） | 统一「23 项关键词立绘（32 组触发词），10 项 `meme-*` / 13 项非 `meme-*`」并补 `poor→balance-low`、`tool→tool` |
| B4 | `PLUGIN-ARCHITECTURE.md`：外部进程插件有「心跳」；IID 前缀协商；UI 贡献点三类；窄回调三个；`companionSnapshot` 三款；服务 5+1 个 | 无心跳（只有调用超时 + 退出检测）；IID 精确匹配 + apiVersion；4 类贡献点；6 个回调；4 款游戏都有自描述；7 个服务（含 diary） | 「外部插件仅调用超时（默认 2s）+ 进程退出检测；无主动心跳」；IID 精确匹配；贡献点 4 类；回调 6 项一一列出；游戏 4 款；服务 7 个并补 `service.diary` |
| B5 | `CONTEXT-API.md`：`context.gameState` 含里程碑；`service.*` 五个；缺 `service.diary`；`ping` 用于心跳 | `context.gameState` 字段仅 available/engine/mood/confidence/sinceMs/specialScene/silent；7 个服务能力；`ping` 仅响应无内部调用 | 更新字段表与能力表（6 个 context + 7 个 service）；`ping` 描述改为「连通性探测方法（无主动心跳）」，补 `service.diary` |
| B6 | `ARCHITECTURE.md`：「默认不扫描 `plugins/`」；附录 A 写 7 静态库 / 22 setup*；状态机/关键词旧口径 | 启动即扫描 `<应用目录>/plugins/`；6 个 STATIC 库；27 个 `setup*` 定义（构造期同步 26 个）；见 B2/B3 | 改为「默认不监听端口/管道；DLL 层启动即扫描 plugins/（不存在则零开销）」；附录 A 醒目标注「2026-10-05 历史调研快照（当时 7 库/22 setup*）」，现状数字改为 6 库 / 27 方法 / 构造期 26 |
| B7 | `docs/README.md` 索引仍含已退役 `service.easterEgg`、踩坑计数 109、minigame 索引只列 3 款、语料 766 条；`README.md` 写 36/37 测试目标 | 实际见 §一 真值表 | 以 §一 为唯一现行口径同步；`service.easterEgg` 仅保留「已随 P10 退役」历史说明；语料写「772 条（含房间 6 条；纯场景台词 766 条）」 |
| B8 | `PRESENTATION.md`/`PERFORMANCE.md`/`NEXT-DIRECTIONS.md`：预载 core 14 张；93 张立绘；预取失败「重试一次」；`heart/star/particle` 用途 | `poses.json` core 13 + warm 25 = 38 < 40；92 张；负缓存无重试；heart 用于夸夸/双击、star 用于升级/成就/闪现、particle 用于三连击、摸头 Fx::None | 统一「core 13 + warm 25」；立绘 92；删除重试说法（负缓存本次会话不重复解码/告警一次）；按实际触发映射重写特效用途表 |
| B9 | `PRESENTATION.md`/`SETTINGS.md`/`CHAT.md` 深夜时段 23:00–05:59；`DaySlotRules.h` 定义 `LateNight = 23:00–06:59` | UI/`night_quiet` 用 05:59 文案；`DaySlot::LateNight` 与语音/对话门槛实际涵盖 06:00–06:59 | **需产品决策**（建议统一为 23:00–05:59，与 UI/文档一致：把门槛改判 `hour>=23 || hour<6`，`DaySlot::LateNight` 仅保留立绘语义或同步调整）；无论选哪个，只保留一处常量/文案真源并补边界测试 |
| B10 | `VOICE.md`/`SETTINGS.md`：`voice_bubble_follow`、maySpeak、1.5s 等（本轮已修正 VOICE 主表） | 固定 4 键：`voice_enabled/voice_volume/voice_pack_dir/voice_click_debounce_ms` | 以 `SettingsRepo.cpp` 键常量为唯一真源；`voice_bubble_follow` 全仓标注「未采纳」；如还需显示其他历史段（§4.3 已修）统一按本轮文本 |

### P2（中影响/文档陈旧，可随文档专项批次处理）

| # | 问题 | 实际 | 建议 |
|---|---|---|---|
| C1 | `UX-HANDBOOK.md`：设置项全表「31 键」实际列 42 键、代码 52 个活动键，漏 diary/voice/external 10 键；`settings` 列写 6 列实际 8 列；工作台 3 页实际 5 页；`kEdgeAttachPx`/`kStreamCharIntervalMs`/`kBubbleDefaultTtlMs` 仍写成代码常量；`assets/lines`/qrc 全量重建与外部语料热重载冲突；问候 6 小时窗口未使用；象棋键盘待办与已落地并存；原「立绘三方同步」与 `poses.json` 生成器冲突；版本/测试数旧 | 见 §一 真值 + `SettingsData.h`/`SettingsRepo.cpp`（45 扩展键 + 7 列键 = 52）；`ChatService::greetScene` 只按时段去重；`poses.json` + `tools/gen_pose_names.py` 为真源 | 全表改为「52 个活动设置键（7 列 + 45 json_ext）」，或明确「面板可操作项」子集；列数改 8；工作台 5 页；设置项优先/常量兜底；qrc 规则加「外部语料除外」；问候去重改为时段切换；删除已完成待办；立绘流程改为「改 `poses.json` → 跑生成器 → `test_pose_assets`」；版本/测试数按 §一 |
| C2 | `NEXT-DIRECTIONS.md`、`NEXT-DIRECTIONS2.md`：多处仍将已落地 A2/A4/A5/O1/O3/O4、M12/M13、P13 JSON、EX9 设置项等写为「未立项/无实现」；测试数 43/38；台词 368/766；core 14 | 均已落地（见 §一；`PoseLibrary` 字节预算/单例锁/房间 5 分钟释放；`test_docs_consistency`） | 两份候选池整篇标注「历史候选快照（<日期>）」，或逐条改为「已落地（证据）」；M18 验收统一「5 分钟」（同文另一处写 10 分钟） |
| C3 | `CHAT.md` §9/§10 仍写 `assets/lines/dialogue.txt`、旧 txt 逐份加载、022 个测试目标；`PRESENTATION.md` 预取重试/特效用途；`PERFORMANCE.md` 93/93、93 条 | 语料已迁 JSON；`CorpusLoader::loadBuiltin`；92 张；见 §一 | §9 标「P5 历史记录」；§10 路径改 `assets/corpus/builtin-dialogue.json` + 外部 `<数据目录>/corpus/*.json`；PERFORMANCE M1/M5 改 92/92；M12 采样注明历史基线 |
| C4 | `SETTINGS.md`：「数据与重置」全部操作需二次确认；小游戏行键写 `json_ext`；`study_imported` 等；`docs/README.md` 踩坑表止于 EX13 | 仅「重置养成数据…」有确认框；`json_ext` 是列名，难度键 `minigame_preset` 默认 0；踩坑 129 条含 EX14/EX15/P-129 | 改为「仅重置养成需二次确认」；小游戏行键改 `minigame_preset`（默认 0=初级）；docs/README 踩坑表补 EX14/EX15/EXT0 或只保留指向 `pitfalls/index.md` 的单行入口 |
| C5 | `VOICE.md` §6.1 说 manifest 错「记一条 warning」、目录不存在「静默」；§6.3 播放组替身（本轮已改表但仍可再强化） | `VoicePackLoader` 无日志输出，只有 `m_error`；UI 状态行展示原因 | 建议在 `VoicePackLoader` 失败分支补 `qWarning`（提升可观测性），或文档改为「设置页状态显示未加载原因」 |
| C6 | `packages.md`：zip 无空 engine、旧 `dist/WhalePet/` 路径、§5.6 措辞；`scripts/installer.nsi` 兜底/示例 0.3.0（本轮已改 0.4.1）；`release.md §1.2` 参数漏列与 `-PurgeDebugFiles` 类型写错 | 见 A2；本轮已同步主要路径与版本；脚本参数 `-WorkspaceRoot/-Config/-ExePath/-TimeoutMs` 与 `[bool]$PurgeDebugFiles` | 本轮已修主要项；剩余 zip 空目录按 A2 统一；`release.md §1.2` 补参数并写明 `-PurgeDebugFiles` 为 bool（默认 `$true`） |

### P3（低影响/仓库卫生）

| # | 问题 | 建议 |
|---|---|---|
| D1 | `VOICE.md` §3.1 写 zip 内含外层目录 `WhalePet-voice-zh-<ver>/`，实际 zip 根直接 `manifest.json` + `audio/` | 文档改为实际结构，或下次打包工具加外层目录；建议改文档并注明「解压目录名可自定」 |
| D2 | `VOICE.md` 成本/体积估算与实测混用（41.3→42.6 MB 估算 vs 0.4.0 实际 41.8 MB） | 标注「方案估算；实际以 release.md 为准」 |
| D3 | `docs/release.md §三` 0.4.0 语音包/EX15 未登记；`docs/README` 相位表/描述旧；`P-072` 等历史条目不重排 | 0.4.1 起按新台账登记（本轮已做）；历史行加「历史」列或保持原样但不作为当前口径；踩坑索引由 `pitfalls/index.md` 单真源维护 |
| D4 | `docs/README.md` §四参考项目表未列 `Keyboard_Input_emulator`（已在 `references/README.md` 登记） | 视需要补入 `docs/README.md` §四映射；当前以 `references/README.md` 为参考项目唯一清单 |
| D5 | `src/view/PetWindow.cpp` 少量注释仍写旧页名「陪伴表现」/ `PoseLibrary.cpp:96` 注释写「core 14」等 | 随文档专项清理代码注释；不涉及行为 |

---

## 四、建议的统一口径方案（规则 + 落地顺序）

### 4.1 五条统一规则

1. **唯一真源规则**：版本 → `CMakeLists.txt project(VERSION)`；测试数 → `cmake/Tests.cmake` + `PluginExamples.cmake` 的 `add_test(NAME ...)`；语料/立绘计数 → `assets/corpus/*.json` / `assets/poses/poses.json` + 生成器/`kPoseCount`；设置键 → `SettingsData.h` + `SettingsRepo.cpp`；能力/服务/贡献点/回调 → 对应头文件枚举/常量。
2. **历史快照显式标注**：阶段类文档（ROADMAP、NEXT-DIRECTIONS、历史验收记录）中的旧数字/旧结论保留，但每段首行标注「截至 <日期>/<阶段>（历史快照）」；README、SETTINGS、CORPUS、PRESENTATION、PERFORMANCE、VOICE、PLUGIN-ARCHITECTURE、CONTEXT-API、EXTERNAL-BRIDGE 作为**现行口径文档**不得保留与真源冲突的现行陈述。
3. **术语统一**：
   - 「外部插件」页/「外部进程插件」= MCP 外部进程（`ext.<pluginId>.<tool>`），与「动态 DLL 插件（`plugins/`）」严格区分；UI 页签统一叫「外部插件（进程）」或文档中始终写明「外部进程（MCP）」。
   - 「数据目录」= `DataPaths::resolve()` 选定的 `<exe>/data`（不可写回退用户目录；内存库仅极端兜底），不得在个别文档/实现中混用 `AppDataLocation`。
   - 「语音扩展包」= **本地独立资产**（不入库、不随主包）；主包只含运行期 `Qt6Multimedia.dll` + `multimedia/` 插件，语音加载靠 `voice_pack_dir` 指向本地目录。
   - 「深夜静默时段」统一定义一次（建议 23:00–05:59，与 UI/文档一致；同时决定 `DaySlot::LateNight` 是否改为同步或另名），所有文档引用该唯一常量/描述。
4. **功能状态标记**：每条功能描述统一用 `✅ 已实现（自 <版本/日期>）` / `⏳ 待人工验收` / `🗄 历史/已移除` 三态；已退役项（`code_egg_*`、`service.easterEgg`、旧 `assets/lines/*.txt`）只出现在历史说明中，不写入现行操作指南。
5. **发布口径**：主发布三产物 = `portable/` + `portable.zip` + `setup.exe`；语音包/日记外部工具/本地引擎/第三方插件均**不随主包**，各自由独立文档说明放置方式与本地资产属性；`release.md` 为发布唯一台账，每次出包必须同轮更新 §三 与 §四。

### 4.2 落地顺序建议

| 批次 | 内容 | 预期产出 |
|---|---|---|
| 本轮（0.4.1） | 已完成 §二 全部 8 项；创建本审计文档；`docs/release.md` 登记 0.4.1 与语音本地资产口径 | 可发布 0.4.1；文档门禁通过 |
| 下一轮（文档专项，建议先于 0.5） | B1~B10 + C1~C4：按上表逐条改文档（不改业务代码）；只将「需产品决策」的 B9 时段口径、A3/A4 代码/文档取舍交用户确认；同步 `docs/README.md` 索引与计数 | 现行口径一致；`test_docs_consistency` 增补计数断言（设置键数、服务数、贡献点等） |
| 后续（可选代码修正） | A2 zip 空 `engine/`；A3 外部陪玩默认路径/`sessionId`/`seq`；A4 日记裁剪；B9 时段统一；C5 语音失败日志 | 行为与文档进一步收敛；各补单测 |
| 长期机制 | 在 `test_docs_consistency` 增加：服务能力 id 列表、设置键数量、贡献点/回调计数、`docs` 中禁止现行文档出现已退役键名（允许历史段） | 防漂移门禁 |

---

## 五、附：主要证据索引

- 设置/语音/打包：`src/model/SettingsData.h`、`src/model/SettingsRepo.cpp`、`src/view/SettingsDialog.cpp`、`src/viewmodel/AudioRules.cpp`、`src/viewmodel/VoicePackLoader.cpp`、`src/viewmodel/PosePresenter.cpp`、`scripts/package-release.ps1`、`scripts/installer.nsi`
- 插件/外部接口：`src/plugin/process/*`、`src/plugin/dll/*`、`src/plugin/ui/PluginContribution.h`、`src/viewmodel/builtin/BuiltinServicePlugins.h`、`src/viewmodel/ExternalGameCompanionSource.cpp`、`src/view/PetWindow.cpp`
- 玩法/状态/立绘：`src/core/PetStateMachine.cpp`、`src/core/IdleRules.h`、`src/core/ChatRules.h`、`src/core/DesktopEdge.h`、`src/model/DiaryRepo.cpp`、`assets/poses/poses.json`、`assets/corpus/*.json`
- 测试计数真源：`cmake/Tests.cmake`、`cmake/PluginExamples.cmake`、`docs/README.md` §六「当前测试目标数：48 个」
