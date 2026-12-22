# 用户体验优化与参数微调手册（UX-HANDBOOK）

> **定位**：把「体验优化的潜在方向」与「代码参数的微调方法」合并为一份可查阅、可实操的工作手册，回答三个问题：
> **① 哪些维度还有优化空间？② 某个参数在哪里、改了会动什么？③ 怎么安全地改、改完怎么验证？**
> **适用对象**：WhalePet 项目 owner / 开发者（自用项目，开发者即唯一用户）。
> **适用版本**：0.4.0 交付基线（P11 + EX7 / EX8 之后，2026-10-15；CTest Debug / Release 各 38/38）。
> 注意：源码内 `setApplicationVersion` 字符串仍为 `0.2.0`（未随发布更新），发布版本以 [`release.md`](../release.md) 为准。
> **关联文档**：[`SETTINGS.md`](../SETTINGS.md)（设置项唯一真源）· [`PRESENTATION.md`](../PRESENTATION.md) · [`POSE-ASSETS.md`](../POSE-ASSETS.md) · [`STATE-MACHINE.md`](../STATE-MACHINE.md) · [`MINIGAME-INTERFACE.md`](../MINIGAME-INTERFACE.md) · [`TESTING.md`](../TESTING.md) · [`BUILD.md`](../BUILD.md) · 崩溃与协作约定见 [`README.md`](../README.md) §六。
> **边界**：本手册是**导航与实操层**，不重复定义专项口径；与专项文档冲突时以专项文档为准。文中行号基于 2026-10-15 代码基线，代码演进后请以**符号名检索**定位。

---

## 一、概述

### 1.1 覆盖维度

| 维度 | 内涵 | 主要参数面 | 详述 |
|---|---|---|---|
| 界面交互 | 右键 / 托盘菜单、拖拽与贴边、点击分区互动、各功能入口 | 鼠标阈值、交互动效常量 | §2.1 |
| 性能响应 | 启动加载、内存占用、刷新帧率、按需采样、零开销设计 | 立绘缓存、帧档、采样周期 | §2.2 |
| 可访问性 | 键盘可达、全局热键、DPI、全局样式 | 键盘交互实现、qss | §2.3 |
| 反馈机制 | 气泡台词、播报、成就/任务提示、降级提示、日志 | 台词节奏、提醒间隔、门槛链 | §2.4 |
| 参数微调 | 设置项与代码常量/资源两类参数的改法 | 全文 §3 / §4 | §3 |

### 1.2 参数的两种形态（最重要的前置知识）

按「改完如何生效」分为两类：

| 形态 | 载体 | 生效方式 | 修改门槛 | 举例 |
|---|---|---|---|---|
| **设置项** | SQLite `data/whalepet.db` 的 `settings` 单例表（6 列 + `json_ext` JSON 扩展） | 设置面板改动**即时生效并落库**，无需构建 | 零（面板操作） | `pose_size`、`bubble_enabled`、`work_duration_min` |
| **代码常量 / 资源** | `src/**` 头文件常量、`assets/**`（除语料外全部编译进 qrc） | **必须重新构建**才生效 | 需改代码/资源 + 构建 + 回归 | 贴边阈值 20px、立绘 / 地图 / Python 块 |
| **语料（P13 起）** | 内置 `assets/corpus/*.json`；外部 `<数据目录>/corpus/*.json` | 外部语料**免重建**：设置页「语料库」页启用 / 重新加载 / 手动新增即生效 | 零（改 JSON 或面板操作） | 台词、预设问答 |

补充事实（容易误判，务必先读）：

1. 本项目**不存在 QSettings**（历史迁移已完成），不要去查注册表或 ini 文件。
2. 设置写入链路：面板控件 → `SettingsDialog::persist()`（`src/view/SettingsDialog.cpp`）→ `PetWindow::applySettings()`（`src/view/PetWindow.cpp`）→ 各 `apply*` / `set*`。**全部设置项即时生效**；唯一需要**重启**的是外部插件类配置（改 `<数据目录>/plugins.json` 后按面板提示重启；新增 `plugins/` 下 DLL 由宿主启动时扫描）。
3. 资源全部在 qrc 内：`:/poses/`、`:/lines/`、`:/maps/`、`:/python/blocks`——**改资源文本同样要重新构建**。
4. 退役键勿用：`code_egg_enabled` / `code_egg_workspace`（已由 `work.*` 取代）、`game_companion_enabled` / `game_profile_path`（启动即清除）。

### 1.3 通用调参四步流程

```
1 定位 ── 本手册 §3 速查 / 按符号名在 src/ 检索（行号仅作参考）
2 改值 ── 设置面板 / 代码常量 / 资源文件；一次只改一个关注点，记录旧值
3 构建 ── 复用已有 build/（命令模板见 BUILD.md §3；禁止新建构建目录）
4 验证 ── 跑相关单测；命中触发条件时做全量回归；确认文档与索引同步（§5.3）
```

### 1.4 风险分级

| 级别 | 对象 | 风险特征 | 要求 |
|---|---|---|---|
| 低 | 设置面板内的开关与数值 | 可即时回退，不涉及构建 | 直接改 |
| 中 | UI 观感类代码常量（动效、气泡、提醒节奏、小游戏节奏） | 影响观感，不影响数据 | 改后跑相关单测 |
| 高 | 立绘缓存 / 核心判定 / 资源清单 / 构建脚本 | 可致静默缺图、内存超标、回归失败 | 遵守联动约束（§3.4）+ 全量回归（§5.3） |

---

## 二、分项说明

> 每节固定三段：**已落地能力**（现状事实）→ **可调点**（参数位置见 §3.2）→ **潜在优化方向**（均为文档/代码已记录的缺口，实施需另行立项，不代表承诺）。

### 2.1 界面交互

**已落地能力**

- **右键菜单**（EX7 后只保留动作与工具入口）：投喂 / 戳一下 / 夸夸 / 回原位 / 日常 / 设置… / 小游戏… / 热词录入…（显示 `Ctrl+Alt+K`）/ 我想问鲸鱼娘… / 退出；并按 UI 贡献点插入「状态」（order 20）、「工作台…」（order 60）等条目。全部弹出菜单强制置顶 + Show 时 raise（防被置顶立绘遮挡）。`PetWindow.cpp:2053-2125, 1976-1985`
- **托盘菜单**：显示/隐藏、日常、设置…、小游戏…、退出 + 贡献点（含「工作台…」）；托盘图标使用当前立绘；单击或双击切换显隐。`PetWindow.cpp:2127-2187`
- **拖拽**：超过 4px 才进入拖拽；停顿 >120ms 松手速度视为 0；惯性滑行 420ms、位移上限 18px；拖拽中有摇摆与速度平滑。`PetWindow.cpp:2314-2414`
- **桌面左右贴边**：屏幕可用区**左 / 右**两边 20px 以内判定贴合 → 吸附对齐并**立即**切换对应探头立绘（不走过渡遮断）；起拖后随靠近实时切探头；判定为纯逻辑 `core/DesktopEdge.h`（`test_smoke` 覆盖）。**2026-11-14 起上下边框不再贴边**（只有探头图、贴边期间没有交互反馈素材），上下方向保持常规绘制、点击 / 悬停反馈完整。`PetVisuals.h:72`；`PRESENTATION.md` §3.1
- **点击互动**：按立绘三分区（头 ≤0.40 / 肚 ≤0.78 / 尾）触发；三连击（3 次 / 600ms 窗口）出 `star` + 粒子；深夜虚弱态期间鼠标整轮作废（不拖、不点、不回弹）。`PetVisuals.h:66-67, 89-90`
- **悬停微反应（EX9）**：光标进入**立绘内容区**时轻微抬起（+1.5%，160ms 过渡），离开平滑回落；透明留白不触发；过渡期临时升到 16ms 帧档，结束后回 40ms。`PoseView::setHovered`、`PetVisuals.h` `kHoverLift/kHoverRampMs`
- **双击（EX9）**：双击出 `wink` + `click.double` 台词（6 条）；双击前那一次单击照旧生效，但**不重复计养成**、并清零三连击计数。`PetController::handleDoubleClick`
- **气泡点击（EX9）**：左键点击气泡——流式中立即补全整句、已打完则关闭气泡；不影响桌宠交互。`SpeechBubble::skipToEnd/mouseReleaseEvent`
- **其他入口**：文件拖入窗口 = 投喂（落 `stomach/` 复用同一链路）；隐藏时左下角「唤回鲸鱼娘」浮动按钮；小游戏入口受 `minigame_enabled` 门控，工作台为插件贡献点（页签含干活 / 学习 / 绘画三页）。

**可调点**：`kEdgeAttachPx`、`kDragThreshold`、`kVelocityResetMs`、`kInertiaMs`、`kMultiClickWindowMs`、`kMaxSwayDeg`、`kClickFeedbackMs`、`pose_size`、`flicker_enabled`、动效帧档（见 §3.2 表 5）。

**潜在优化方向**

| 方向 | 现状依据 | 落点 |
|---|---|---|
| ~~双击 / 悬停交互~~ ✅ **EX9 已落地** | 悬停微反应 + 双击专属表现（见上方「已落地能力」） | `PoseView::setHovered`、`PetController::handleDoubleClick` |
| 立绘本体的键盘可达 | 主窗口 `WindowDoesNotAcceptFocus`，不抢焦点，无键盘路径 | `PRESENTATION.md:86`；需先定义键盘交互语义（见 §2.3） |
| ~~硬编码阈值升为设置项~~ ✅ **EX9 已落地（贴边 / 打字速度 / 气泡停留）** | 其余阈值（拖拽阈值、三连击窗口、摇摆幅度等）仍是常量 | 常量 → 设置项扩展流程见 §3.4 第 9 条与 `SETTINGS.md` §3 |

### 2.2 性能响应

**已落地能力**

- **立绘三档加载**：core 14 张启动同步 + warm 25 张定时补齐（120ms/张）+ 其余按需加载并回填；LRU 容量 40（≈10.0 MiB 口径），逐出选最久未用；负缓存（失败只解码/告警一次）；严格校验（必须 256×256 + Qt 原生格式，尺寸闸门前置到解码之前 → 同时是超大图 OOM 闸门）。常驻内存由全量预载 ≈23.3 MiB 降至 ≈9.0–10.0 MiB。`src/view/PoseLibrary.h`、`src/view/PoseImageLoader`
- **帧率分档**：动效激活档 16ms / 仅呼吸档 40ms，由 `dynamicsActive()` 自动切换；状态机主 tick 200ms；呼吸周期 2600ms。`src/common/PetVisuals.h:20-25`、`PoseView.cpp`
- **零开销设计**（关闭即不产生任何系统资源）：
  - 工作状态感知关 = 不采样、**不安装任何系统钩子**（钩子只在采样期间存在，`EnvironmentService`）；
  - ACP 关 = 不轮询信号文件；Context API 关 = 不监听端口、不注册 `context.*` 能力；
  - 无 `plugins.json` = 不启动任何外部进程；关键词感知关 = 不读剪贴板；
  - **无可见小游戏 → 陪玩不启动**（随窗口显隐 `start()/stop()`，变化才广播）。
- **局部 O(1) 与暂停策略**：抽象画离屏 QImage 累积（paintEvent 只 drawImage，不随运行时长劣化）；接 Token 首次有效输入才开始推进、窗口隐藏即暂停 loop（防后台结算）。
- **稳健性**：立绘画布固定 256×256、切换不 resize 窗口（避免抖动/残影）；启动每次按当前屏幕重新居中 + 越界夹回。

**可调点**：`kCacheCapacity`、core / warm 档位白名单、`kPreloadIntervalMs`、`kFrameIntervalActiveMs` / `kFrameIntervalIdleMs`、各采样周期（见 §3.2 表 1 / 表 2）。

**潜在优化方向**

| 方向 | 现状依据 | 落点 |
|---|---|---|
| ~~`poses.json` 唯一索引~~ ✅ **2026-10-20 已落地** | 真源 = `assets/poses/poses.json`；档位由其 `preload` 字段驱动（代码白名单降为兜底） | `POSE-ASSETS.md`「阶段 A/C 落地详情」、`tools/gen_pose_names.py` |
| ~~语料外置（免重建）~~ ✅ **P13 已落地** | 台词与预设问答改为 JSON：内置随包、外部目录追加，可热重载 | [`../CORPUS.md`](../CORPUS.md) |
| 其它资源外置（立绘 / 地图 / Python 块） | 仍在 qrc，改完需重建（`POSE-ASSETS.md` 路径 B 未做） | `POSE-ASSETS.md` 路径 B |
| ~~性能口径实测埋点~~ ✅ **P12 已落地** | 冷启动分点（M12）与 200ms tick 耗时（M13）已埋点；口径与采集步骤见 `docs/PERFORMANCE.md` | `src/common/StartupTrace.*`、`PetController::tickStats()` |
| 空闲 CPU / 内存 / 启动耗时的**验收阈值** | 尚无跨版本基线表（旧口径分散在 `PRESENTATION.md` / `ROADMAP-P6-Fin.md`，且互相冲突） | 已收敛为 `docs/PERFORMANCE.md`，基线值待本机 Release 实测填入 |

### 2.3 可访问性

**已落地能力**

- **键盘操作**：找小猫（方向键 / WASD / 点击相邻格三等价，`showEvent` 强制焦点，事件过滤器拦截下拉框吞键）；接 Token（左/A、右/D）；菜单原生键盘可达（上下键 + 左右键展开子菜单）；全局热键 `Ctrl+Alt+K` 热词录入（注册失败**降级**为仅菜单入口）；取色覆盖层支持左键取色、右键 / ESC 取消、回车 / 空格确认。
- **DPI**：依赖 Qt6 默认高 DPI 行为（未显式配置）；立绘缩放保留并回写 `devicePixelRatio`（避免模糊）；屏幕取色走物理像素 + 按所在屏 dpr 换算。
- **全局样式**：`resources/qt-ui/default.qss`（原样，**禁改**）+ `project.qss`（仅项目新增控件），Fusion + Qt ≥ 6.8 强制 Dark，黑底白字、无彩色。样式取值规范以 `qt-ui` 技能为唯一真源。

**已知缺口**（文档 / 代码自认）

| 缺口 | 依据 |
|---|---|
| 立绘本体无键盘交互路径（窗口刻意不抢焦点） | `PRESENTATION.md:86` |
| ~~双击 / 悬停未实现~~ ✅ **EX9 已落地** | 悬停微反应 + 双击 `wink`，见 §2.1「已落地能力」 |
| ~~国际象棋无键盘走子~~ ✅ **EX9 已落地** | 棋盘可 Tab 聚焦；方向键移动虚线光标、Enter / 空格选中与落子、ESC 取消；随翻转自动换向 |
| 无障碍 / TTS / aria 播报 / 主题跟随 | 已列入 **Out of Scope**，不属待办（`docs/README.md` §五） |
| ~~自定义焦点态样式~~ ✅ **P12 已落地** | `project.qss` 新增按钮 / 勾选 / 页签 / 列表 / 对话按钮的 `:focus` 规则（`default.qss` 未改） |
| Tab 顺序断言 | 仍未实现（需先定义关键路径的焦点顺序） |

**潜在优化方向**：为立绘定义键盘语义（唤起热键 / 菜单键焦点）、补 Tab 顺序断言、象棋键盘走子（格子焦点 + 方向键 + 回车落子）——均需先立项，且不得改变现有鼠标语义。

### 2.4 反馈机制

**已落地能力**

- **气泡**：独立置顶窗口跟随立绘（上方放不下自动翻下方、与立绘矩形永不相交、按整句预排版防抖动）；流式打字 40ms/字 + 标点 +120ms；默认停留 4s；宽上限 220px；新台词**打断**上条（连点只保留最后一次）；`bubble_enabled` 关即类内抑制全部台词。
- **梗聊天 / 预设对话**：热词命中即切表情 + `meme.<id>` 台词（**不受**深夜静默与 6s 节流限制）；预设问答五选一，天气题未配 key 时按钮**禁用并说明原因**，敏感题好感 ≥5000 且每日 3 次；低频主动提问带完整「不打扰」门槛链（工作忙 / 编程 / 游戏静默 / 深夜 / 气泡或面板占用即不打扰）。
- **小游戏播报**：统一 `announce()` 链路（不受静默与节流限制）；失败补播带延迟（如扫雷失败 1600ms 后补 `game-lose`，连翻里程碑每局一次）。
- **成就 / 任务提示**：解锁 → 庆祝立绘（**2026-11-14 起延迟到「停手满 3s 且无进行中的一次性姿态」才上屏**，确保不挤占交互反馈；批量解锁只播一次）；全成就跨阈一次性 `meme-smug + achv.all`（同走延迟通道）；任务完成 → `daily-done` 立绘（同样延迟）。规则见 `STATE-MACHINE.md` §5.2。
- **错误优雅降级**（全清单）：引擎缺失 / 启动失败 / 非法着法 → 状态栏文案 + `meme-shock` + `chess.noengine`；天气未配 key = 完全不联网、失败静默退避 60min；Context API 无 token → fail-closed 仅命名管道 + `qWarning`；样式表 / 语料 / 立绘缺失 → 告警 + 降级不崩溃；放大镜不可用 → 自绘放大镜 + 界面说明；热键注册失败 → 降级菜单入口；`stomach/` 不可写 → 只告警、动画与数值照常。
- **可观测点**：`qInfo/qWarning`（stderr），含立绘失败原因分类、预载档位写错告警、贡献点计数、陪玩启停、插件跳过原因等；
  P12 起新增冷启动分点（`[Startup]` 前缀，M12）与 tick 超预算告警（`[PetController] tick 超过预算`，30s 节流，M13）。

**可调点**：`kStreamCharIntervalMs`、`kBubbleDefaultTtlMs`、`kBubbleMaxWidth`、`kSpeechGapMs`、主动提问间隔、托盘气泡 8s、`kFxMinGapMs`（见 §3.2 表 6）。

**潜在优化方向**

| 方向 | 现状依据 | 落点 |
|---|---|---|
| ~~气泡点击跳过打字~~ ✅ **EX9 已落地** | 流式中左键补全整句，打完后再点关闭 | `SpeechBubble::skipToEnd/mouseReleaseEvent` |
| ~~日志落盘 / 级别开关~~ ✅ **EX12 已落地** | `src/common/AppLog.*`：`qInstallMessageHandler` → `<数据目录>/logs/whalepet-YYYYMMDD.log`（保留 7 天，按天分文件）；级别由设置项 `log_level` 控制，stderr 行为保留 | `docs/SETTINGS.md` §2「数据与重置」 |
| ~~提醒合并与优先级~~ ✅ **EX9 已落地** | `core::ReminderCoordinator`（优先级 / 同类间隔 / 占用窗口 / 排队过期） | `ROADMAP-EX9.md` §1 ④ |

---

## 三、参数速查与适用场景

### 3.1 设置项全表（31 键）

> 全部**即时生效**；「面板位置」指设置面板（右键 / 托盘 →「设置…」）。表列为 SQLite `settings` 中键名（`json_ext` 键即 JSON 内字段）。键名常量定义集中于 `src/model/SettingsRepo.cpp`，默认值在 `src/model/SettingsData.h`。

| 键 | 默认值 | 面板位置 / 控件 | 说明 |
|---|---|---|---|
| `pet_enabled` | true | 陪伴表现 · 显示桌宠 | 关闭后托盘与左下角保留唤回入口 |
| `bubble_enabled` | true | 陪伴表现 · 台词气泡 | 关闭即抑制全部台词 |
| `particles_enabled` | true | 陪伴表现 · 粒子 / 特效 | 夸夸 / 升级 / 三连击粒子 |
| `keyword_aware` | **false** | 陪伴表现 · 关键词感知（梗表情） | 开启才读剪贴板匹配热词 |
| `night_quiet` | true | 陪伴表现 · 深夜静默 | 23:00–05:59 不主动发言（交互台词不受限） |
| `drag_inertia` | true | 陪伴表现 · 拖拽惯性 | 松手滑行 420ms |
| `recycle_bin_reminder_enabled` | true | 陪伴表现 · 回收站清理提醒 | 5–10 分钟随机轮询、边沿触发 |
| `flicker_enabled` | **false** | 陪伴表现 · 随机闪现 | 每 2–8 分钟换位；落点带安全边距 |
| `pose_size` | 200（96–320，步进 20） | 陪伴表现 · 立绘尺寸 | 窗口随之缩放；启动按屏幕重新居中 |
| `corpus_external_enabled` | **false** | 语料库 · 启用外部语料库 | JSON 目录追加到内置语料；见 `docs/CORPUS.md` |
| `corpus_dir` | 空（= `<数据目录>/corpus/`） | 语料库 · 目录 | 改目录 / 重新加载立即生效（免构建） |
| `edge_snap_px` | 20（0–100） | 陪伴表现 · 交互手感 · 贴边判定 | **0 = 关闭贴边**（不吸附、不换探头立绘） |
| `bubble_stream_ms` | 40（10–500） | 陪伴表现 · 交互手感 · 打字速度 | 标点停顿自动按 3 倍联动 |
| `bubble_ttl_ms` | 4000（500–60000） | 陪伴表现 · 交互手感 · 气泡停留 | 台词自带 ttl 时以台词为准 |
| `dialogue_enabled` | true | 陪伴表现 · 陪我聊聊（低频主动提问） | 15–30 分钟间隔，带完整门槛链 |
| `weather_key` | 空 | 陪伴表现 · 天气 key | **空 = 完全不联网**；编辑完成即落库 |
| `weather_location` | 空 | 陪伴表现 · 天气城市 | 城市名或经纬度 |
| `work_enabled` | **false** | 陪伴表现 · 工作台「俏皮话」 | 每会话至多一次彩蛋注释 |
| `work_output_dir` | 空 | 陪伴表现 · 产出目录（浏览…） | **空 = 不能开工**；必须显式指定，绝不猜测 |
| `work_duration_min` | 25（预设 5 / 15 / 25 / 45） | 陪伴表现 · 工作时长 | 非法值回落 25；预设真源 `WorkService.cpp:57-60` |
| `work_aware_enabled` | **false** | 智能感知 · 工作状态感知 | 关闭 = 零系统钩子 |
| `context_api_enabled` | **false** | 智能感知 · 本地 Context API | 关闭 = 不监听端口；启用时自动生成 256 bit token 落盘 |
| `acp_enabled` | **false** | 智能感知 · ACP / IDE 信号 | 关闭 = 不轮询信号文件 |
| `minigame_enabled` | true | 小游戏 · 启用小游戏 | 关闭即隐藏全部游戏入口 |
| `minigame_preset` | 0 | 小游戏页仅摘要展示 | 由扫雷窗口落库（0/1/2 = 预设档） |
| `minigame_custom_width` / `_height` / `_mines` | 9 / 9 / 10 | 同上 | 自定义扫雷：5–30 宽 / 5–24 高 / ≥1 雷 |
| `kitten_difficulty` | 0 | 同上 | 0/1/2 = 浅滩 / 珊瑚湾 / 深海 |
| `chess_engine_path` | 空 | 同上 | 空 = 回退安装目录 `engine/` |
| `chess_difficulty` | 0 | 同上 | 六档下标（入门…大师） |
| `chess_human_is_white` | true | 同上 | 玩家执白 |
| `context_api_port` | 0（系统分配） | 智能感知 · 本地 Context API · 高级 → 监听端口 | 仅绑 127.0.0.1；**改后需重新开关总开关**才重绑定 |
| `context_api_token` | 空 | 智能感知 · 本地 Context API · 高级 → 访问令牌（可显示 / 重新生成） | 留空 = 启用时自动生成并落盘 |
| `acp_signal_path` | 空（= 数据目录信号文件） | 智能感知 · ACP · 高级 → 信号文件（浏览…） | 空值回落默认路径；改后下一次轮询生效 |
| `acp_dsh_path` / `acp_profile` / `acp_workspace` | 空 | 智能感知 · ACP · 高级 → dsh 入口 / profile / 工作区 | 空 = 不启动子进程；**改后自动重启 ACP 子进程** |
| `study_imported` | 空（JSON 数组文本） | **无控件** | 工作台学习页导入 / 移出即落库；单条上限 256 KiB |
| `pos_x` / `pos_y` | 未设置（启动居中） | 数据与重置 · 重置位置 | 位置越界自动夹回 |
| `log_level` | `info` | 数据与重置 · 日志级别 | `debug`/`info`/`warning`/`error`；日志落 `<数据目录>/logs/whalepet-YYYYMMDD.log`，保留 7 天；改完即时生效 |

### 3.2 代码常量速查（按主题）

> 位置为 `f:/develop/desktoppet/` 下相对路径；行号基于 2026-10-15 基线。改值后按 §1.3 流程构建并跑对应测试。

**表 1 · 帧率与主循环**

| 符号 | 值 | 位置 | 作用 |
|---|---|---|---|
| `kFrameIntervalActiveMs` / `kFrameIntervalIdleMs` | 16 / 40 ms | `src/common/PetVisuals.h:20-21` | 动效档 / 呼吸档刷新 |
| `core::kTickMs` | 200 ms | `src/core/PetTypes.h:116` | 状态机主 tick |
| 时钟轮询 | 2000 ms | `src/viewmodel/PetController.cpp:38` | 时段变化驱动 |
| `kWorkSampleIntervalMs` | 1000 ms | `src/core/WorkState.h:26` | 工作态采样周期 |
| `kWin32InputActiveMs` | 1500 ms | `src/platform/Win32DesktopObserver.h:37` | 「有输入」判定窗口 |
| `kTickIntervalMs`（抽象画） | 33 ms（≈30fps） | `src/view/ui/AbstractArtView.cpp:26` | 画布刷新 |
| `kPollIntervalMs`（取色器） | 33 ms | `src/view/ui/ScreenColorPickerOverlay.cpp:24` | 光标读数 |
| `kTokenCatchTickMs` | 120 ms | `src/core/TokenCatch.h:36` | 接 Token 帧长（500 帧 = 60s） |

**表 2 · 立绘加载与内存**

| 项 | 值 | 位置 | 说明 |
|---|---|---|---|
| core 档 | 14 张（启动同步） | `src/view/PoseLibrary.cpp:13` | 首帧 / 拖拽起始 / 贴边 / 状态常驻 |
| warm 档 | 25 张（定时补齐） | `src/view/PoseLibrary.cpp:44` | 补齐节奏 `kPreloadIntervalMs`=120ms/张 |
| LRU 容量 | `kCacheCapacity = 40` | `src/view/PoseLibrary.h:119` | **必须严格大于 core + warm（39）**，否则预载互逐（TRAP-P8-005） |
| 负缓存 | `m_failed` | `src/view/PoseLibrary.h:101` | 失败只解码 / 告警一次 |
| 严格校验 | 256×256 + 原生格式 | `src/view/PoseImageLoader` | 尺寸闸门前置到解码前（OOM 闸门） |

**表 3 · 空闲 / 挂机 / 深夜 / 时段**

| 符号 | 值 | 位置 | 作用 |
|---|---|---|---|
| `kWaitingMs` / `kThinkingMs` / `kAfkMs` | 15s / 60s / 180s | `src/core/PetTypes.h:119, 120, 111` | 无输入递进：waiting → thinking → afk |
| `kIdlePoolIntervalMs` / `kIdlePoolHoldMs` | 15s / 3s | `src/core/IdleRules.h:27-28` | 日间小剧场频率与停留 |
| `kSleepIdleMs` / `kSleepHoldMs` | 20min / 10min | `src/core/IdleRules.h:53-54` | 睡眠循环（睡 10min ↔ 伸懒腰 5s） |
| `kLateNightWeakClickCount` / `kLateNightWeakHoldMs` | 10 次 / 20s | `src/core/IdleRules.h:78-79` | 深夜点击转虚弱（期间拒绝鼠标） |
| 时段划分 | 07-18 / 18-23 / 23-07 | `src/core/DaySlotRules.h:30-42` | 日间 / 傍晚 / 深夜立绘 |
| 夜间静默小时 | 23–06 | `src/core/PetTypes.h:117-118` | 不主动发言 |
| `kSpeechGapMs` | 6000 ms | `src/core/PetTypes.h:112` | 主动台词最小间隔（交互台词不受限） |
| `kTeaseChance` | 0.006/tick | `src/core/PetTypes.h:115` | 逗弄概率（≈每 33s 期望一次） |

**表 4 · 工作态判定（可注入参数集）**

| 参数 | 值 | 位置 | 说明 |
|---|---|---|---|
| 最短驻留（滞回） | 5000 ms | `src/core/WorkState.h:28` | 防状态抖动 |
| 最低置信度 | 0.6 | `src/core/WorkState.h:29` | 低于则不改变现状 |
| 空闲 / 离开 | 20s / 180s | `src/core/WorkState.h:30-31` | Idle / Afk |
| 阅读 | 15s 空闲 / 3 事件 | `src/core/WorkState.h:32-33` | Reading |
| 编码 | 停留 ≥60s / 切换 ≤2 | `src/core/WorkState.h:34-35` | Coding |
| Vibe | 事件 ≥20 / 切换 ≥3 / 停留 ≤45s | `src/core/WorkState.h:36-38` | VibeCoding |
| 参数结构体 | `WorkStateParams` | `src/core/WorkStateRules.h:28-40` | 整套可注入（测试替换） |

**表 5 · 交互与动效**（`src/common/PetVisuals.h`）

| 符号 | 值 | 行号 | 作用 |
|---|---|---|---|
| `kBreathPeriodMs` / `kBreathAmp` | 2600ms / ±2.5% | :24-25 | 呼吸 |
| `kTransitionMs` / squash / swapAt | 260ms / 0.88 / 0.5 | :28-30 | 换图过渡遮断（中点换图） |
| `kClickFeedbackMs` / squash / nudge | 220ms / 0.07 / 6px | :33-35 | 点击回弹 |
| `kMaxSwayDeg` / `kSwayTauMs` / `kSwayDegPerPx` | 8° / 110ms / 0.06 | :38-40 | 拖拽摇摆 |
| `kInertiaMs` / factor / max / minSpeed | 420ms / 0.016 / 18px / 900px·s⁻¹ | :41-44 | 松手惯性 |
| `kMaxParticles` / life / long / gravity | 48 / 900ms / 1400ms / 0.00022 | :47-50 | 粒子上限与寿命 |
| `kFxMinGapMs` | 500ms | :59 | 特效强制冷却（丢弃不排队） |
| `kHeadZoneEnd` / `kBellyZoneEnd` | 0.40 / 0.78 | :66-67 | 头 / 肚 / 尾命中分区 |
| `kEdgeAttachPx` | **20px** | :72 | 贴边判定阈值 |
| `kPeekAlphaThreshold` | 8 | :75 | 探头立绘内容包围盒 alpha 阈值 |
| `kFlashMs` / `kFlashShrink` | 260ms / 0.35 | :81-82 | 随机闪现动效 |
| `kFlickerMarginPx` / `kFlickerMinDistancePx` / `kFlickerMaxAttempts` | 41 / 120 / 12 | :84-86 | 闪现落点安全边距与最小位移 |
| `kMultiClickWindowMs` / `kMultiClickCount` | 600ms / 3 | :89-90 | 三连击窗口 |
| `kDragThreshold` / `kVelocityResetMs` | 4px / 120ms | `src/view/PetWindow.h:289-290` | 拖拽进入 / 松手速度归零 |
| `kPosePixels` / `kPetDisplaySize` / `kPetMargin` / `kPetWindowSize` | 256 / 200 / 20 / 240px | :14-17 | 画布 / 默认显示 / 边距 / 窗口 |
| 尺寸可调范围 | 96–320px | `src/view/PoseView.h:101-102` | `pose_size` 范围 |

**表 6 · 气泡与对话**

| 符号 | 值 | 位置 | 作用 |
|---|---|---|---|
| `kStreamCharIntervalMs` / `kStreamPunctPauseMs` | 40ms/字 / +120ms | `src/common/PetVisuals.h:62-63` | 打字机节奏（≈25 字/秒） |
| `kBubbleDefaultTtlMs` | 4000 ms | `:95`（用 `SpeechBubble.cpp:136`） | 流式结束后停留 |
| `kBubbleMaxWidth` / `kBubbleGapPx` / `kBubbleScreenMarginPx` | 220 / 6 / 8px | :93-96 | 气泡几何 |
| `DialoguePanel::kAnswerTimeoutMs` | 60000 ms | `src/view/DialoguePanel.h:35` | 问答面板无选择自动关闭 |
| 主动提问提醒间隔 | 15–30 分钟 | `src/viewmodel/DialogueService.h:48-49` | 低频主动提问 |
| 敏感题解锁 / 配额 | 好感 ≥5000 / 每日 3 次 | `src/core/DialogueOptions.h:31, 33` | 私密问题门槛 |
| 关键词说话间隔 / 问候去重窗口 | 6000ms / 6 小时 | `src/core/ChatRules.h:347, 350` | 梗聊天节流 |

**表 7 · 服务周期与超时**

| 项 | 值 | 位置 | 说明 |
|---|---|---|---|
| 胃袋清空检查 | 5 分钟 | `src/viewmodel/StomachService.h:48` | `stomach/` → 回收站 |
| 回收站轮询 | 5–10 分钟（边沿触发） | `src/viewmodel/RecycleBinService.h:34-35` | 提醒节奏 |
| 随机闪现间隔 | 2–8 分钟 | `src/viewmodel/FlickerService.h:27-28` | 打扰频率 |
| 工作会话 tick / 默认时长 | 1000ms / 25min（预设 5/15/25/45） | `src/viewmodel/WorkService.cpp:23, 25, 57-60` | 工作台 |
| 天气缓存 / 退避 / 超时 | 30min / 60min / 10s | `src/viewmodel/WeatherService.h:33-35` | 天气题 |
| Context API HTTP 单请求超时 | 10000 ms | `src/contextapi/transport/LocalHttpTransport.h:65` | 本机回环 |
| ACP 客户端超时 | 10000 ms（下限 500） | `src/contextapi/acp/AcpClient.h:116` | 子进程握手 |
| ACP 信号轮询 | 1000ms / 单批 ≤64 | `src/viewmodel/AcpSignalService.cpp:12, 14` | 信号文件 |
| 外部 MCP 插件调用超时 | 默认 2000ms（可配） | `src/plugin/process/McpStdioClient.h:80` | 外部进程插件 |
| 学习页外部代码导入上限 | 256 KiB | `src/view/ui/StudyPanel.cpp:27` | 超出拒绝（不截断） |

**表 8 · 小游戏节奏**

| 项 | 值 | 位置 |
|---|---|---|
| 接 Token 难度表（生成间隔帧 / 下落行 / 白饭率 / 目标 / 时限帧） | 初级 14/1/0.20/12/500；中级 10/1/0.25/20/500；高级 7/2/0.30/30/500（500 帧 × 120ms = 60 秒） | `src/core/TokenCatch.h:74-81` |
| 接 Token 提速 | 每 5 个 +1 档、最多 5 档、最小生成间隔 4 帧 | `src/core/TokenCatch.h:38-40` |
| 扫雷预设 | 9×9/10、16×16/40、30×16/99 | `src/core/Minesweeper.h:45-58` |
| 找小猫难度 | 浅滩 1 场景 / 珊瑚湾 2 / 深海 3 | `src/core/RobotKitten.h:142-146` |
| 国际象棋六档（深度 / UCI Skill 0–20 / movetime ms） | 入门 3/0/500、休闲 4/5/800、中级 6/10/1500、高级 8/15/2500、专家 11/20/4000、大师 14/20/6000 | `src/core/Chess.cpp:82-89`（字段口径 `src/core/Chess.h:59-66`） |
| 每日计奖局数 | 3 局（全游戏共用） | `src/core/GrowthRules.h:110` |

**表 9 · 养成经济（玩法数值）**

| 项 | 值 | 位置 |
|---|---|---|
| 上限 mood / satiety / affinity | 100 / 100 / 10000 | `src/core/GrowthRules.h:26-28` |
| 升级步长 / 结算 tick / 饱食衰减 | 500 / 60000ms / 每 400000ms 掉 1 点 | `src/core/GrowthRules.h:31, 37, 39` |
| 交互增量 | 摸头 +4/+2、戳 −6、投喂 +3/+5/+30、夸夸 +5/+8、三连 +10/+10 | `src/core/GrowthRules.h:84-91` |
| 游戏奖励 | 胜 +8/+12、平 +2/+3、败 −3、破纪录 +5 | `src/core/GrowthRules.h:104-110` |
| 每日任务 | 3 槽（1 固定 + 2 抽签），池 6 条 | `src/core/Quests.h:16, 40-47` |

**表 10 · 资源类调参热点**（改资源不改代码，但需重建）

| 面 | 文件 | 说明 |
|---|---|---|
| 台词库 | `assets/corpus/builtin-lines.json` + `builtin-dialogue.json`（P13 起；外部语料在 `<数据目录>/corpus/`） | 台词 766 条；问答 126 题 / 390 答；格式见 [`../CORPUS.md`](../CORPUS.md) |
| 小猫地图 / 物体表 | `assets/maps/kitten_*.txt` + `kitten_objects.txt` | 换地图 / 物体 / 台词场景 key 均不改代码 |
| Python 功能块 | `assets/python/blocks/index.txt` + `<id>.txt` | 加块只需 index 行 + 块文件 |
| 立绘 | `assets/poses/*.webp`（92 张） | **三方同步铁律**见 §3.4 第 2 条 |
| 节日表 | `src/core/FestivalRules.h:36-41`（农历小表 2026/2027） | 每年补一行；公历节日硬编码 |
| 工作立绘轮转 | `kWorkPoseDwellMs` = 60s（`src/core/WorkPosePool.h:71`） | 13 张工作立绘池、最近 3 张避重 |

### 3.3 「我想…… → 改哪里」场景映射

| 我想…… | 改什么 | 形态 | 风险 |
|---|---|---|---|
| 桌宠界面更大 / 更小 | 设置 · 立绘尺寸（`pose_size`） | 设置项 | 低 |
| 让它安静一点（不主动说话） | 设置 · 台词气泡关 / 深夜静默开 / `dialogue_enabled` 关 | 设置项 | 低 |
| 打字速度更慢 / 更快 | `kStreamCharIntervalMs`（40ms/字） | 常量 | 中 |
| 气泡停留更久 | `kBubbleDefaultTtlMs`（4000ms） | 常量 | 中 |
| 减少打扰频率 | 主动提问间隔、闪现间隔（2–8min）、回收站轮询（5–10min）、`kSpeechGapMs` | 常量 | 中 |
| 拖拽手感更"飘" / 更"重" | `kInertiaMs`、`kInertiaMaxPx`、`kSwayDegPerPx`、`kDragThreshold` | 常量 | 中 |
| 更容易 / 更难贴边 | `kEdgeAttachPx`（20px） | 常量 | 中 |
| 立绘换图更"果断" | `kTransitionMs`（260ms）、`swapAt` | 常量 | 中 |
| 省内存 / 加快启动 | `kCacheCapacity`（40）、core / warm 档位、`kPreloadIntervalMs` | 常量 | **高**（§3.4 联动） |
| 工作立绘轮转更快 | `kWorkPoseDwellMs`（60s） | 常量 | 中 |
| 日间小剧场更频繁 | `kIdlePoolIntervalMs` / `kIdlePoolHoldMs`（15s / 3s） | 常量 | 中 |
| 更容易进入 waiting / afk | `kWaitingMs` / `kThinkingMs` / `kAfkMs`（15 / 60 / 180s） | 常量 | 中 |
| 小游戏更快 / 更慢 | 接 Token 难度表、扫雷预设、象棋六档 | 常量 | 中 |
| 工作会话时长调整 | `work_duration_min` 预设表（`WorkService.cpp` 真源，两处共用） | 常量 | 中 |
| 加台词 / 地图 / Python 块 / 立绘 | `assets/**`（+ qrc 与 `PoseNames.h`） | 资源 | 中 |
| 让 AI 助手接入（IDE 信号 / Context API） | 设置 · 智能感知三开关 | 设置项 | 低 |

### 3.4 联动约束与硬约束（改之前必须知道）

1. **LRU 容量 > core + warm**：当前 40 > 14 + 25 = 39。调大任一档位前先把 `kCacheCapacity` 调大，否则预载互逐（历史踩坑 TRAP-P8-005）。
2. **立绘三方同步铁律**：新增 / 改立绘必须同时改 `assets/poses/*.webp`、`src/core/PoseNames.h`、`assets/assets.qrc` 三处，**缺一静默缺图**；立绘必须 **256×256、Qt 原生支持格式（webp 白名单）**，不合规会被 `PoseImageLoader` 拒绝（只告警一次）。
3. **语料一致性断言**：改 `assets/corpus/*.json`（或外部语料），规模与立绘池一致性由 `test_corpus` / `test_line_table` / `test_preset_dialogue` / `test_kitten` 等断言守卫；**不合法改动请修正内容，不要放宽断言**（`debug` 技能禁止）。
4. **QSS 禁改项**：`resources/qt-ui/default.qss` 原样禁改；只允许在 `project.qss` 追加项目控件规则；样式取值以 `qt-ui` 技能为唯一真源。
5. **产出脚本安全约束**：产出目录必须用户显式指定（空 = 不能开工）；文件名 `whalepet_work_<时间戳>.py`，**绝不覆盖**（同名顺延 `_2`/`_3`）；脚本**不会被自动运行**。
6. **学习页上限**：外部代码单条 ≤ 256 KiB，超出**拒绝、不截断**；失效源仍列出但不参与拼接。
7. **全局热键 id `0x5748`** 固定；注册失败自动降级为仅菜单入口。
8. **敏感题门槛**：好感 ≥5000 且每日 3 次——属内容经济设计，调门槛需同步语料与文档口径。
9. **设置项扩展流程**：新增设置项需同时改 `SettingsData`（默认值）、`SettingsRepo`（键常量 + 缺省注入）、`SettingsDialog`（控件 + persist）、`PetWindow::applySettings`（应用链路）；详见 `SETTINGS.md` §3。

### 3.5 调参操作步骤（三种范式）

**范式一 · 设置项（零构建，推荐先试）**

1. 右键 / 托盘 →「设置…」；
2. 在对应页签改控件 → 即时生效并落库；
3. 验证：重启程序确认保留；位置类可「重置位置」，养成数据重置有二次确认（保留成就 / 任务 / 日记）；
4. 回滚：面板改回原值即可，无残留。

**范式二 · 代码常量**

1. 定位：按符号名在 `src/` 检索（本手册行号仅作参考）；
2. 修改：只改一个关注点，记录旧值（或依赖 git diff）；注意"多来源常量"——如工作时长预设 `WorkService.cpp:57-60` 是设置页与工作台面板共用真源；
3. 构建：复用已有 `build/`（`cmake --build build --config <C>`，命令模板见 `BUILD.md` §3；**禁止新建构建目录**）；
4. 测试：跑相关单测（见各场景 §4）；命中全量回归触发条件（改 `CMakeLists.txt` / `cmake/*` / `scripts/*` / 随包二进制 / 资源清单 / 版本号）则执行 §5.3；
5. 记录：若改变"别人需要知道的事实"（观感口径、资源规模），同步更新对应文档与 `docs/README.md` 索引。

**范式三 · 资源**

1. 改 `assets/**`（台词 / 地图 / Python 块 / 立绘）；
2. 立绘遵三方同步铁律（§3.4 第 2 条）；Python 块遵 `index.txt` + `<id>.txt` 约定；
3. 语料类改外部目录可直接「重新加载」；其它资源仍在 qrc，需重新构建；
4. 跑对应内容测试（`test_corpus` / 语料类 / 地图守卫 / `test_pose_assets` / `test_python_blocks`）；
5. 内容规模断言红灯时，修正内容而不是放宽断言。

---

## 四、操作指引（典型场景）

### 场景 A · 纯观感调整（零构建，5 分钟）

- **适用**：想调大小、安静程度、开关类项，不想碰代码。
- **操作步骤**：
  1. 右键 / 托盘 →「设置…」；
  2. 按 §3.1 表定位：观感类全部在「陪伴表现」页；接入类在「智能感知」页；游戏开在「小游戏」页；
  3. 改后立即生效；重启验证持久化。
- **影响范围**：仅运行期行为与数据库设置，不动代码、不动构建。
- **注意事项**：`weather_key` 留空 = 完全不联网；`work_output_dir` 留空 = 不能开工；「重置养成数据」不可撤销（保留成就 / 任务 / 日记）。

### 场景 B · 调整「打扰节奏」（中等风险）

- **适用**：觉得主动说话 / 闪现 / 提醒太频繁或太冷清。
- **目标参数**（一次只改一个）：主动提问 15–30min（`DialogueService.h:48-49`）；闪现 2–8min（`FlickerService.h:27-28`）+ `kFlashMs`（260ms）；回收站 5–10min（`RecycleBinService.h:34-35`）；主动台词间隔 `kSpeechGapMs`（6000ms）；深夜静默小时（`PetTypes.h:117-118`）。
- **操作步骤**：按 §3.5 范式二执行；改后增量构建。
- **验证**：`ctest --test-dir build -C Debug --output-on-failure -R "flicker|preset_dialogue|smoke"`（按 `BUILD.md` 命令模板，用例名以实际注册为准）。
- **注意事项**：交互台词（点击 / 投喂 / 三连击）**不受**静默与节流限制，调参只影响"主动"行为；深夜静默与 `night_quiet` 设置项联动，别把两者口径改冲突（文档口径 `SETTINGS.md` §2）。

### 场景 C · 调整小游戏手感（中等风险）

- **适用**：接 Token 太快 / 太慢，扫雷太难，象棋棋力不匹配。
- **目标参数**：接 Token 难度表（`TokenCatch.h:74-81`，三档一行改全：生成间隔 / 下落行 / 白饭率 / 目标 / 时限）；扫雷预设（`Minesweeper.h:45-58`）；象棋六档（`Chess.cpp:82-89`，`depth + movetime` 组合，弱档靠深度限强）。
- **操作步骤**：按 §3.5 范式二；改难度表注意**下标与 UI 下拉 / 落库值对应**（0 基下标）。
- **验证**：`test_tokencatch` / `test_minigame` / `test_chess`。
- **注意事项**：时限帧 × 帧长（120ms）才是秒数（500 帧 = 60 秒），两个常量改动要一起算；引擎侧弱档深度最低 3 有历史结论（EX5），别低于它以"凑更弱"。

### 场景 D · 立绘缓存与内存（高风险）

- **适用**：降内存、加快启动、替换档位策略。
- **目标参数**：`kCacheCapacity`（40）、core 档（14 张）、warm 档（25 张）、`kPreloadIntervalMs`（120ms）。`PoseLibrary::residentBytes()` 为现成内存埋点。
- **操作步骤**：
  1. 先明确目标（降内存 or 加快首屏）；
  2. 调档位白名单时同步核算 **capacity > core + warm**（§3.4 第 1 条）；
  3. 构建后跑 `test_pose_assets`（断言档位 / 容量 / 校验行为）；
  4. 命中"资源清单"触发条件 → 执行 §5.3 全量回归。
- **影响范围**：常驻内存（≈10.0 MiB 口径）、首屏与拖拽起始的首帧延迟、按需加载命中率。
- **注意事项**：M3 内存口径为 ARGB32 理论下限估算，仅作横向对比（`POSE-ASSETS.md:389`）；档位写错会在启动时告警（`PoseLibrary` 预载档位守卫），别忽略 stderr。

### 场景 E · 内容扩充（台词 / 地图 / Python 块 / 立绘）

- **适用**：加语料、换地图、加功能块、加立绘。
- **操作步骤**（按对象）：
  - **台词**：改内置 → 编辑 `assets/corpus/*.json` → 构建 → `test_corpus` / `test_line_table` / `test_preset_dialogue` / `test_kitten`；
    改外部 → 写 `.json` 到 `<数据目录>/corpus/` → 设置页「语料库」→ 重新加载（**免构建**，见 [`../CORPUS.md`](../CORPUS.md)）；
    预设问答与立绘池有双向一致性断言，改内置语料需同步核对 `DialoguePoseRules.h` 的按题立绘池登记。
  - **小猫地图**：`assets/maps/kitten_*.txt` + `kitten_objects.txt`（尺寸守卫在 `test_smoke` / `test_kitten`）；
  - **Python 块**：`assets/python/blocks/index.txt` 加一行 + `<id>.txt`；跑 `test_python_blocks`；
  - **立绘**：三方同步 + 256×256（§3.4 第 2 条）。
- **验证**：对应内容测试全绿；规模断言红灯时修正内容。
- **注意事项**：所有资源都在 qrc 内——**改完必须重新构建**；不要为了跑通用例而放宽断言条件。

### 场景 F · 工作台与会话（中等风险）

- **适用**：改工作会话时长、产出目录规则、学习页上限。
- **目标参数**：时长预设 `{5, 15, 25, 45}`（`WorkService.cpp:57-60`，设置页与工作台面板共用真源；非法值回落 25）；产出目录 = `work_output_dir`（设置项，必须显式指定）；学习页上限 256 KiB（`StudyPanel.cpp:27`）。
- **操作步骤**：按 §3.5 范式一 / 二执行；若改时长预设，同时核对设置页下拉与工作台面板取值一致。
- **验证**：`test_service_plugins` / `test_study` / `test_python_blocks`。
- **注意事项**：产出"绝不覆盖 / 不自动运行 / 目录显式指定"是安全设计，不要为了便利改成猜测目录或自动执行。

---

## 五、注意事项与风险控制

### 5.1 硬约束速查（全文最容易踩的几条）

| # | 约束 | 违反后果 |
|---|---|---|
| 1 | LRU 容量必须严格大于 core + warm 之和 | 预载互逐、反复解码（TRAP-P8-005） |
| 2 | 立绘三方同步（poses + `PoseNames.h` + `assets.qrc`）+ 256×256 | 静默缺图 / 被加载器拒绝 |
| 3 | 资源在 qrc 内，改资源必须重新构建 | 改动不生效 |
| 4 | 不复用 Debug / Release 混用构建目录，不新建构建目录 | 现场破坏、定位困难 |
| 5 | 不改 `default.qss`；只加 `project.qss` | 破坏全局样式基线 |
| 6 | 产出目录显式指定、绝不覆盖、脚本不自动运行 | 数据安全事故 |
| 7 | 用例红灯时修正内容，不放宽断言 / 不跳过用例 | 假绿，掩盖回归 |

### 5.2 崩溃处理约定（硬性）

一旦出现崩溃（进程异常退出、访问违例，如退出码 `0xC0000409` / `-1073740791`、`0xC0000005`），**立即停止**继续编译、构建、测试与复现尝试；**不得**自行加 ASan / 调试器插桩、不得新建 sanitizer 构建目录、不得用"改代码试探"定位。应如实记录现象并交回用户，由用户用 Qt Creator（Debug + PDB）或 WinDbg 定位；交回时给出可复现步骤、退出码原文、构建配置与二进制路径、已排除项，并区分「已验证」与「推测」。完整口径见 [`README.md`](../README.md) §六。

> 与调参的关系：调参改动**不得以"可能是这个参数导致的崩溃"为由继续试探**；应先回滚到崩溃前状态并交回定位。

### 5.3 何时必须全量回归

触发条件（改动过以下任一项）：`CMakeLists.txt` / `cmake/*` / `scripts/*` / 随包二进制 / 资源清单 / 版本号。

动作 = **CTest（Debug + Release）** ＋ **发布脚本回归**（同轮完成）：
先在 `build` 重新 configure + `--config Release` 构建，再跑 `scripts/package-release.ps1 -AppName WhalePet -Version <语义化版本>`，然后逐条核验 [`TESTING.md`](../TESTING.md) **§8.2** 的 11 项清单，并把版本与产物登记到 [`release.md`](../release.md)。

> 纯观感调整（设置项、非清单类常量、未改资源的代码常量）只需跑相关单测；**分发前**的任何轮次都必须完成全量回归。

### 5.4 回滚与恢复

| 场景 | 回滚方式 |
|---|---|
| 设置项改坏 | 设置面板改回；位置用「重置位置」 |
| 代码常量改坏 | `git diff` / `git checkout -- <file>` 恢复；构建产物重新构建 |
| 资源改坏 | git 恢复 `assets/**`（注意 qrc 资源清单同步） |
| 数据层异常 | 设置面板「重置养成数据」（保成就 / 任务 / 日记）；完整重置 = 退出程序后处理 `data/whalepet.db`（谨慎，先备份） |

### 5.5 生效方式速查

| 改动 | 生效方式 | 需要重启？ |
|---|---|---|
| 设置面板任何开关 / 数值 | 即时生效并落库 | 否 |
| `plugins.json` / 新增 `plugins/` DLL | 宿主启动时扫描 | **是** |
| 代码常量 | 重新构建后启动 | 否（重跑程序） |
| 资源（qrc） | 重新构建 | 否（重跑程序） |

---

## 六、索引

### 6.1 Top 10 高频参数

| # | 参数 | 位置 | 一句话 |
|---|---|---|---|
| 1 | `pose_size` | 设置 · 立绘尺寸 | 最直观的观感杠杆（96–320） |
| 2 | `kEdgeAttachPx` | `PetVisuals.h:72` | 贴边灵敏度（20px） |
| 3 | `kStreamCharIntervalMs` / `kBubbleDefaultTtlMs` | `PetVisuals.h:62, 95` | 台词节奏与停留 |
| 4 | `kCacheCapacity` + 档位 | `PoseLibrary.h:119` / `PoseLibrary.cpp:13, 44` | 内存与启动的核心旋钮 |
| 5 | `kWaitingMs` / `kThinkingMs` / `kAfkMs` | `PetTypes.h:119, 120, 111` | 挂机手感三档 |
| 6 | 主动提问 / 闪现 / 回收站间隔 | `DialogueService.h:48-49` 等 | 打扰频率三来源 |
| 7 | `kWorkPoseDwellMs` | `WorkPosePool.h:71` | 工作立绘轮转（60s） |
| 8 | `kIdlePoolIntervalMs` / `kIdlePoolHoldMs` | `IdleRules.h:27-28` | 日间小剧场频率 |
| 9 | 接 Token 难度表 | `TokenCatch.h:74-81` | 小游戏难度一次改全 |
| 10 | 工作时长预设 | `WorkService.cpp:57-60` | 工作会话（5/15/25/45） |

### 6.2 主题 → 文档对照

| 主题 | 首查文档 |
|---|---|
| 设置项与面板 | [`SETTINGS.md`](../SETTINGS.md) |
| 表现与交互规则 | [`PRESENTATION.md`](../PRESENTATION.md) |
| 状态机与空闲 / 深夜 | [`STATE-MACHINE.md`](../STATE-MACHINE.md) |
| 立绘资源与加载 | [`POSE-ASSETS.md`](../POSE-ASSETS.md) |
| 小游戏（含陪玩） | [`MINIGAME-INTERFACE.md`](../MINIGAME-INTERFACE.md) |
| 梗聊天 / 预设问答 | [`CHAT.md`](../CHAT.md) · [`DIALOGUE.md`](../DIALOGUE.md) · [`DIALOGUE-CORPUS.md`](../DIALOGUE-CORPUS.md) |
| 工作台 / 学习页 / 绘画 | [`STUDY.md`](../STUDY.md) · [`DRAWING.md`](../DRAWING.md) · [`ROADMAP-P10.md`](../ROADMAP-P10.md) |
| 数据与存储 | [`DATA-MODEL.md`](../DATA-MODEL.md) |
| 测试与回归清单 | [`TESTING.md`](../TESTING.md) |
| 构建命令与目录 | [`BUILD.md`](../BUILD.md) |
| 崩溃 / 踩坑记录 | [`README.md`](../README.md) §六 · [`pitfalls/index.md`](../pitfalls/index.md) |
| 学习路线（以此为教材） | [`Learn/README.md`](../Learn/README.md) |
