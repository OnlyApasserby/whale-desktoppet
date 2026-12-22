# 设置面板设计（SETTINGS）

> 去宿主化：whale 的「注入式设置 slot」**重做**为独立 Qt 设置对话框。

## 1. 形态

- 独立非模态 `QDialog`（`SettingsDialog`），由右键菜单 / 托盘打开。
- 分组折叠或标签页布局，样式遵循工作区 Qt UI 规范。
- **EX9 页签结构（9 个，顺序固定并由 `test_interaction` 守卫）**：
  `外观与互动` / `内容与服务` / `智能感知` / `日常` / `成就墙` / `成长日记` / `小游戏` / `外部插件` / `数据与重置`。

## 2. 设置项清单

| 分组 | 设置项 | 键 | 默认 |
|---|---|---|---|
| 陪伴表现 | 桌宠显示开关 | `pet_enabled` | 开 |
| | 台词气泡 | `bubble_enabled` | 开 |
| | 粒子/特效 | `particles_enabled` | 开 |
| | 关键词感知 | `keyword_aware` | **关** |
| | 深夜静默 | `night_quiet` | 开 |
| | 拖拽惯性 | `drag_inertia` | 开 |
| | 回收站清理提醒（`sweep` 立绘；随机轮询，非空时气泡 + 托盘提醒，见 `README.md`） | `recycle_bin_reminder_enabled` | 开 |
| | 随机闪现（EX6：每 **2–8 分钟**随机一次瞬时换屏幕位置，见 `PRESENTATION.md` §3.2） | `flicker_enabled` | **关** |
| | 鲸鱼娘的日记本（每日一次；空闲 100 秒后打开记事本，外部 KeyboardInputEmulator 输入；见 `DIARY-BOOK.md`） | `diary_enabled` | **关** |
| | 外部输入工具 KeyboardInputEmulator 路径（空 = 自动查找 `tools/` 约定目录） | `diary_emulator_path` | 空 |
| | 立绘尺寸 | `pose_size` | 200 |
| 交互手感（EX9） | 贴边判定阈值（**只影响左 / 右边框**；0 = 关闭贴边：不吸附、不换探头立绘） | `edge_snap_px` | 20 |
| | 打字速度（每字间隔 10–500ms；标点停顿按 3 倍自动联动） | `bubble_stream_ms` | 40 |
| | 气泡默认停留（500–60000ms；台词自带时长时以台词为准） | `bubble_ttl_ms` | 4000 |
| 养成与日常 | 每日任务 / 周签到 / 称号（展示 + 领取） | — | — |
| 成就墙 | 39 项成就展示（高亮/灰显） | — | — |
| 成长日记 | 最近 12 条，倒序 | — | — |
| 小游戏 | 全局开关（关闭后隐藏所有游戏入口） | `minigame_enabled` | 开 |
| | 已注册插件列表 + 各插件「上次配置」摘要 | `json_ext` | 初级 |
| 智能感知（P7） | 工作状态感知（前台应用 + 输入活跃度，**只计数不含内容**） | `work_aware_enabled` | **关** |
| | 本地 Context API 总开关（关闭时不监听任何端口、不注册上下文能力） | `context_api_enabled` | **关** |
| | Context API 端口（0 = 系统分配；始终只绑定 127.0.0.1） | `context_api_port` | 0 |
| | Context API 令牌（**HTTP 通道强制非空**；空 = 只启用命名管道、不监听 HTTP 端口。组合根在启用时自动生成并落盘） | `context_api_token` | 空（启用时自动生成） |
| | ACP / IDE 显式信号（关闭时**不轮询**信号文件，零开销） | `acp_enabled` | **关** |
| | ACP 信号文件路径（空 = 数据目录下 `acp-signals.jsonl`） | `acp_signal_path` | 空 |
| | ACP：dsh 入口（`lib/bin.js` 绝对路径；空 = **不启动** ACP 子进程） | `acp_dsh_path` | 空 |
| | ACP：dsh profile 名（空 = `acp`，其 ACP 走 stdio） | `acp_profile` | 空 |
| | ACP：会话工作目录（空 = 数据目录） | `acp_workspace` | 空 |
| 预设问答（P8） | 「我可以提问（主人的问题）」低频提醒开关（仅在静息时弹出，见 `DIALOGUE.md` §5） | `dialogue_enabled` | 开 |
| | 彩云天气 API key（**空 = 完全不联网**） | `weather_key` | 空 |
| | 天气城市（城市名如「上海」，或经纬度如 `116.23,39.93`；空 = 不联网） | `weather_location` | 空 |
| 语料库（P13） | 启用外部语料库（JSON 目录，**只追加不覆盖**内置语料；见 `CORPUS.md`） | `corpus_external_enabled` | **关** |
| | 外部语料目录（空 = `<数据目录>/corpus/`） | `corpus_dir` | 空 |
| 工作台（P10） | 工作期间「戳一戳」，在**生成的脚本**里插一句注释俏皮话（**每次工作至多一次**） | `work_enabled` | **关** |
| | 脚本产出目录（**空 = 不能开工**；工作台面板「浏览…」也可改，改后即落库） | `work_output_dir` | 空 |
| | 工作时长（分钟；设置页与工作台面板共用预设 **5 / 15 / 25 / 45**） | `work_duration_min` | 25 |
| 工作台「学习」栏（EX8） | 已导入的学习条目（JSON 数组：功能块条目只落 `id`，外部代码条目另落 `title` / `body`；**在学习页导入 / 移出即落库**，设置页无对应控件） | `study_imported` | 空（空清单） |
| 语音播报（EX14） | 总开关（**默认关**：需同时指定语音包目录；见 `VOICE.md`） | `voice_enabled` | **关** |
| | 音量 0–100（应用侧做感知线性化：`v²/100`） | `voice_volume` | 70 |
| | 语音包目录（含 `manifest.json` 的目录；空 = 无语音，换包改目录即重载） | `voice_pack_dir` | 空 |
| | 点击去抖阈值 0–2000ms（**连点间隔小于该值时只播最后一条**；0 = 关闭去抖，每条都播） | `voice_click_debounce_ms` | 500 |
| 外部游戏陪玩（EX15） | 总开关（**仅自研游戏**；读本地文件快照，不联网、不读进程内存；见 `EXTERNAL-BRIDGE.md`） | `external_companion_enabled` | **关** |
| | 快照文件（空 = `<数据目录>/bridge/vstock.json`） | `external_companion_path` | 空 |
| | 轮询间隔 5–300 秒（越小越及时；事件通知最坏延迟约等于该值） | `external_companion_poll_seconds` | 30 |
| | 显示桥接提供的文本通知（关闭后只切立绘） | `external_companion_show_notices` | 开 |
| 数据与重置 | 重置位置 / 重置养成数据 / 打开数据目录 | — | — |
| | 运行日志级别（`debug` / `info` / `warning` / `error`；日志固定落 `<数据目录>/logs/whalepet-YYYYMMDD.log`，保留 **7 天**，EX12） | `log_level` | `info` |

> 说明：whale 的「余额 / 无障碍 / 主题」分组**全部移除**；
> 「TTS」已于 2026-11-14 改签为**不做在线 TTS、允许离线语音扩展包**（EX14，见 `VOICE.md`）：
> 「天气」在 P8 以**彩云天气**（仅用于预设对话的天气题类型判定）重新引入，
> 且沿用在参考项目中确立的口径：**key 或城市为空 = 完全不联网**（`DIALOGUE.md` §5）。
>
> **退役键（P10）**：`code_egg_enabled` / `code_egg_workspace` —— 旧的「5% 概率改写**用户源码工作区**」
> 彩蛋已迁移进工作台（改为写我们自己生成的脚本），这两个键**不再读写**，仅保留在库中
> （见 `ARCHITECTURE.md` 附录 D.4 与 `STATE-MACHINE.md` §1.2）。
>
> **开关入口（EX7，2026-10-11）**：全部开关**只在设置面板**（右键菜单不再有任何开关项）。
> 面板按功能分页承载：「外观与互动」页（陪伴表现 8 开关 + 立绘尺寸 + 交互手感）、
> 「内容与服务」页（预设对话 + 工作台；EX9 从原「陪伴表现」页拆出）、「小游戏」页与「智能感知」页；
> 「智能感知」页由 `SettingsDialog::buildSensingTab` 构建，
> 承载 `work_aware_enabled` / `context_api_enabled` / `acp_enabled` 三个开关（运行期门控见 §7）。
> 右键菜单只保留动作与工具入口：投喂 / 戳一下 / 夸夸 / 回原位 /（插件贡献点）/ 日常 / 设置… /
> 小游戏… / 热词录入… / 我想问鲸鱼娘… / 退出。

## 3. 存储

- 常规设置存 `settings` 表（单例行）；新增项写入 `json_ext`（JSON），保证向后兼容。
- 变更即时落库（见 `DATA-MODEL.md`）。

## 4. 交互约定

- 开关采用胶囊样式；「数据与重置」操作需二次确认。
- 「打开数据目录」用 `QDesktopServices` 打开 `data/`。
- 「重置位置」把桌宠移回当前主屏正中央（每次启动也会自动居中，见 `PRESENTATION.md` §3）。

## 5. 「找不到看板娘」防护

- 关闭桌宠显示后，**托盘/左下角保留唤回入口**（沿用 whale 🐋 思路），点击恢复显示。
- 位置越界时自动夹回可见区域，避免「跑到屏幕外找不到」。

## 6. 实现状态（P6）

| 交付项 | 代码位置 |
|---|---|
| 设置对话框（标签页式，非模态） | `src/view/SettingsDialog.{h,cpp}` |
| 陪伴表现：8 个开关 + 立绘尺寸；预设对话 / 工作台分组 | `SettingsDialog::buildAppearanceTab` |
| 日常 / 成就墙 / 成长日记（内嵌复用 P4 面板） | `ContentPanel::embedInto`（独立窗口走 `showStandalone`） |
| 小游戏（插件化）：全局开关 + 按注册表列出各插件（名称 / 上次配置 / 开始） | `SettingsDialog::buildMiniGameTab`、`PetWindow::showMiniGame`、`src/minigame/**` |
| 数据与重置（重置位置 / 打开数据目录 / 重置养成，二次确认） | `SettingsDialog::buildDataTab` + `PetWindow` |
| 设置持久化（含 `json_ext` 扩展键） | `SettingsRepo::load` / `save` |
| 设置生效（尺寸 / 粒子 / 惯性 / 气泡 / 深夜静默 / 显隐） | `PetWindow::applySettings` |
| **P12：智能感知高级项控件** —— Context API 端口（0 = 自动分配）/ 令牌（密码态 + 显示 + 重新生成）/ ACP 信号文件 / dsh 入口 / profile / 工作区（带「浏览…」） | `SettingsDialog::buildSensingTab`（两组 `QGroupBox`）、`PetWindow::applyWorkStateSettings`（ACP 参数变更自动重启子进程） |
| **EX9：交互手感控件** —— 贴边判定（0 = 关闭）/ 打字速度 / 气泡停留 | `SettingsDialog::buildAppearanceTab`（「交互手感」组）、`PetWindow::applySettings` → `m_edgeAttachPx` 与 `SpeechBubble::setStreamIntervalMs/setDefaultTtlMs` |
| **EX9：信息架构拆页** —— 原「陪伴表现」拆为「外观与互动」（8 开关 + 尺寸 + 交互手感）与「内容与服务」（预设对话 + 工作台） | `SettingsDialog::buildAppearanceTab` / `buildContentTab` |
| **P13：语料库页** —— 启用外部语料 / 目录（浏览 / 默认）/ 状态统计 / 重新加载 / 手动新增台词与问答 / 导入 JSON | `SettingsDialog::buildCorpusTab`、`PetWindow::applyCorpusSettings`、`viewmodel::CorpusLoader` |
| 唤回入口（托盘菜单 + 左下角浮动按钮） | `PetWindow::setupTray` / `setupRecallEntry` |
| 启动居中（分辨率 / 显示器变化后仍居中） | `PetWindow::defaultPosition` + `PetWindow::showPet` |
| 位置越界夹回 | `PetWindow::clampToVisibleArea`（启动 + 松手 + 运行期屏幕变化时，见 `PetWindow::watchScreenChanges`） |

**落库位置**（按 §3 约定）：

- `pose_size` / `bubble_enabled` / `particles_enabled` / `keyword_aware` / `minigame_enabled` → `settings` 表既有列；
- `pet_enabled` / `night_quiet` / `drag_inertia` / `recycle_bin_reminder_enabled` / `flicker_enabled` / `diary_enabled` / `diary_emulator_path` → `json_ext`（JSON），
  **不新建列**，保留未知键向后兼容；
- 小游戏难度 / 配置：扫雷（`minigame_preset` / `minigame_custom_width` / `minigame_custom_height` /
  `minigame_custom_mines`）、鲸鱼娘找小猫（`kitten_difficulty`）与国际象棋
  （`chess_engine_path` / `chess_difficulty` / `chess_human_is_white`）→ `json_ext`，同样不新建列；
  **接 Token 不落库任何配置**（难度每次在窗口内选择，插件的 `configSummary()` 只回报三档口径，
  见 `docs/MINIGAME-INTERFACE.md` §12.3）；
- P7 智能感知：`work_aware_enabled` / `context_api_enabled` / `context_api_port` /
  `context_api_token` → `json_ext`（缺省即默认值；未知键保留）；
- P7.5 ACP：`acp_enabled` / `acp_signal_path` → `json_ext`（同样缺省即默认值，**不新建列**）；
- P7.6 ACP 客户端：`acp_dsh_path` / `acp_profile` / `acp_workspace` → `json_ext`（同上）。
- EX15 外部游戏陪玩：`external_companion_enabled` / `external_companion_path` /
  `external_companion_poll_seconds` / `external_companion_show_notices` → `json_ext`
  （缺省即默认：关 / 空 / 30 / 开；轮询秒数在应用侧夹取 5–300）。

**验证**：P6 时为 `test_settings` 单目标 9/9；现行全量 **Debug / Release 各 41/41**（含 P12 新增的
`test_observability` / `test_docs_consistency` 与 EX9 的 `test_interaction`；文档门禁断言
「设置页键表 / 文档计数 / 测试目标数」不漂移）。
历史部署与冒烟结论见 `ROADMAP-P6-Fin.md`；性能口径见 [`PERFORMANCE.md`](PERFORMANCE.md)。

> **P12 控件补全范围**：`context_api_port` / `context_api_token` / `acp_signal_path` / `acp_dsh_path` /
> `acp_profile` / `acp_workspace` 六项已从「有键无控件」补齐。**`study_imported` 与三组小游戏配置
> （`minigame_*` / `kitten_difficulty` / `chess_*`）仍不设设置页控件**：前者单一真源是学习页，
> 后者是小游戏窗口，补控件会形成双写源与陈旧值回写（`SettingsDialog::persist()` 整组回写）。

---

## 7. 智能感知与 Context API（P7）

| 交付项 | 代码位置 |
|---|---|
| 设置项读写与缺省 | `src/model/SettingsData.h`、`src/model/SettingsRepo.cpp`（`json_ext`） |
| 运行期生效与门控（默认关：不采样、不监听） | `PetWindow::applyWorkStateSettings` / `setWorkAware` / `setContextApiEnabled` |
| 开关入口（EX7 起在设置面板「智能感知」页） | `SettingsDialog::buildSensingTab`（`工作状态感知` / `本地 Context API` / `ACP / IDE 信号`） |
| 采样与判定链路 | `src/platform/**`（P7.1 起含 Win32 真实采集）、`src/viewmodel/EnvironmentService.*`、`src/viewmodel/WorkStateService.*` |
| 通道与能力 | `src/contextapi/**`（详见 `CONTEXT-API.md`；三通道（HTTP 回环 / MCP stdio / 命名管道）与 MCP Client、ACP 均已实现，见下述 P7.2 / P7.4 / P7.5 / P7.6） |
| MCP Server 命名管道 + 桥接 exe（P7.2） | `src/contextapi/transport/LocalPipeTransport.*`、`src/contextapi/ContextApiService.*`、`src/app/mcp_bridge_main.cpp`（目标 `whalepet-mcp`）；随「本地 Context API」总开关一并启停 |
| MCP Client / 外部进程插件（P7.4） | `src/plugin/process/**`；组合根 `PetWindow::setupProcessPlugins`（配置来源 `<数据目录>/plugins.json`，不存在则零开销） |
| ACP 显式信号（P7.5） | `src/contextapi/acp/**` + `src/viewmodel/AcpSignalService.*`；组合根 `PetWindow::setupAcp` / `setAcpEnabled` |
| ACP 客户端（P7.6） | `src/contextapi/acp/AcpClient.{h,cpp}`；组合根 `PetWindow::startAcpClient` / `attachAcpSession`（以 `node <bin.js> --profile <name>` 拉起 dsh，stdio NDJSON） |

- **默认均为关**：`work_aware_enabled = false` 时不采样；`context_api_enabled = false` 时不监听任何端口、
  且不注册 `context.*` 能力（`capabilities.list` 里也不会出现）。
- 运行期关闭 Context API 时，已注册的上下文能力会被**标记为不可用**（能力无法从注册表移除，
  故用可用性如实地表达「当前不可用」，调用返回 `-32002`）。
- **EX7（2026-10-11）已并入设置面板**：新增「智能感知」页（`SettingsDialog::buildSensingTab`）承载
  上述三个开关；右键菜单不再有任何开关项（先前的「Phase 1 走右键菜单」口径就此收口）。

**验证（P7.0 / P7.1）**：`test_settings` 继续覆盖 `json_ext` 语义往返与未知键保留；新增设置项的
缺省值、读写与门控由 `test_context_dispatch`（门控）与 `test_platform_skeleton`（无数据降级）覆盖。
`ctest -C Debug` / `-C Release` 各 **17/17 通过**。

**P7.4 / P7.5 补充（2026-10-02）**：`acp_enabled` 缺省为 **关**（关闭时不轮询信号文件）；
`acp_signal_path` 为空时使用数据目录下 `acp-signals.jsonl`。外部进程插件**无独立设置项**，
配置来源固定为 `<数据目录>/plugins.json`（不存在则不启动任何外部进程）。新增
`test_acp` / `test_process_plugin` 后，`ctest -C Debug` / `-C Release` 各 **20/20 通过**。

**P7.1 补充**：`work_aware_enabled = false`（默认）时**不采样、不安装任何系统钩子**——
低层输入钩子只在勾选后由 `EnvironmentService::start()` → `setObserving(true)` 安装，
取消勾选 / 退出时由 `stop()` / 观察者析构卸载（`docs/ROADMAP-P7-Fin.md` P7.1）；
前端行为（立绘 / 台词随工作状态变化）属人工目视项。

**P7.6 补充（2026-10-02）**：新增 `acp_dsh_path` / `acp_profile` / `acp_workspace` 三个 `json_ext` 键
（§2 表），缺省均为空 = **不启动 ACP 子进程**；启用入口为「ACP / IDE 信号」开关
（`acp_enabled`；EX7 起位于设置面板「智能感知」页），打开后由 `PetWindow::startAcpClient` /
`attachAcpSession` 拉起并接管会话。
新增 `test_acp_event_mapper` / `test_acp_client` 后，`ctest -C Debug` / `-C Release` 各 **22/22 通过**。

---

## 8. 预设问答与彩云天气（P8）

| 交付项 | 代码位置 |
|---|---|
| 设置项读写与缺省（`dialogue_enabled` / `weather_key` / `weather_location`） | `src/model/SettingsData.h`、`src/model/SettingsRepo.cpp`（`json_ext`） |
| 面板控件（「预设对话」分组：开关 + key + 城市，`editingFinished` 即时落库） | `src/view/SettingsDialog.cpp::buildAppearanceTab` / `persist` / `reload` |
| 运行期生效 | `PetWindow::applyDialogueSettings`（配置变化即刷新一次天气）/ `setDialogueEnabled` |
| 开关入口（EX7 起在设置面板「陪伴表现 · 预设对话」） | `SettingsDialog::buildAppearanceTab`（`陪我聊聊（低频主动提问）`）；右键菜单保留「我想问鲸鱼娘…」即时入口（`PetWindow::setupContextMenu`） |
| 天气请求与判定 | `src/viewmodel/WeatherService.*`、`src/core/WeatherRules.*` |
| 敏感题解锁与每日配额（好感度 5000 / 每日 3 次） | `core::kSensitiveUnlockAffinity` / `kSensitiveDailyLimit`；`DialogueService` + `meta` 键 `dialogue.sensitive_*` |

- `dialogue_enabled` 缺省为**开**：仅在静息（非工作 / 非深夜 / 气泡空闲 / 桌宠可见）时低频提醒
  （15–30 分钟随机一档），关闭后立即停止定时器并撤下正在显示的面板；
- `weather_key` / `weather_location` 缺省为空 = **完全不联网**，且此时**天气问题槽位不可用**；
  两者都填写后才会请求彩云天气，成功结果缓存 30 分钟、失败静默退避 60 分钟；
- 天气只用于**问答面板的天气问题**（类型判定 → 回答 + 立绘），不做独立天气卡片 / 多城市 / 手动刷新。

**验证**：`test_preset_dialogue`（时段 / 天气类型 / 工作立绘池 / 语料解析 / 五选一槽位与可用性 /
回答选取），`ctest -C Debug` 全量 **35/35 通过**（2026-10-04 复跑；见 `TESTING.md` §2）。

---

## 9. EX7：菜单精简与开关并轨（2026-10-11）

| 交付项 | 代码位置 |
|---|---|
| 右键菜单移除全部 7 个开关项（关键词感知 / 工作状态感知 / 本地 Context API / ACP / IDE 信号 / 回收站清理提醒 / 随机闪现 / 我可以提问） | `PetWindow::setupContextMenu`（只保留动作与工具入口） |
| 新增「智能感知」页（按功能独立成页） | `SettingsDialog::buildSensingTab`（`m_workAware` / `m_contextApiEnabled` / `m_acpEnabled`） |
| 其余开关复用「陪伴表现」页既有控件（关键词感知 / 回收站清理提醒 / 随机闪现 / 陪我聊聊），菜单内不再重复 | `SettingsDialog::buildAppearanceTab`（无需新增控件） |
| 运行期生效链路去除菜单中间态：设置面板落库 → `settingsChanged` → `PetWindow::applySettings` → 各 `setXxx` / `applyXxxSettings` 直接按库值应用 | `PetWindow::applySettings` / `applyWorkStateSettings` / `applyRecycleBinSettings` / `applyFlickerSettings` / `applyDialogueSettings` |

- 交互语义与迁移前一致：**勾选即生效 + 即时落库**（原先经菜单勾选态 `toggled` 触发的路径改为直接调用，
  各开关函数内部保持幂等；`applyWorkStateSettings` 中「令牌先于 `start()`」的顺序约束保留，见 `P-089`）。
- 说明：原菜单切换「我可以提问」**不落库**（历史口径，重启不保留）；迁入面板后与其它开关一致
  **即时落库**，属面板既有语义，非行为回归。

**验证**：`ctest -C Debug` / `-C Release` 各 **37/37 通过**（2026-10-11；`test_smoke` 覆盖
`PetWindow` + 设置面板构造路径）；新增菜单结构守卫 `test_smoke::contextMenuKeepsActionsOnly`
（断言右键菜单不再含任一已迁移开关文本、动作入口保留），并完成反向验证（mutation 下用例红灯）。
本轮无踩坑。
