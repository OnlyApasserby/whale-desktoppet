# L6 · 架构与分层：依赖方向、状态机与零回归演进

> 阶段定位：单会语法写不出大程序。本阶段站在全仓库之上，理解 WhalePet 的**分层依赖方向**、
> **状态机作为唯一真相**、**组合根装配**，以及本项目最珍贵的工程方法——
> **零回归演进**（P7/P9/P10/P11 都在不推翻旧代码的前提下长出新能力）。

## 阶段目标

- 能默画本项目分层图与依赖方向，并说出每层允许依赖什么；
- 理解「纯逻辑（core）→ 编排（viewmodel）→ 界面（view）→ 数据（model）」的数据流；
- 理解组合根（`PetWindow` 的 `setup*`）如何把依赖注入到各服务；
- 掌握「零回归」设计手法：默认值即旧行为、可选接口、适配层。
- 能回答本阶段的终极问题：「为什么新增一个小游戏，宿主一行都不用改？」

## 先修

- L2 ~ L5（见过每一层的真实代码）。

## 对应源码（本阶段教材）

| 文件 | 学什么 |
|---|---|
| [`../ARCHITECTURE.md`](../ARCHITECTURE.md) | 先读文档：分层、模块划分、目录结构、附录 A~F 的全部历史裁决 |
| `src/app/main.cpp` | 最外层装配：应用对象、样式、图标、主窗口 |
| `src/view/PetWindow.{h,cpp}` | **组合根**：`setup*` 一族（感知 / 插件 / UI 插件 / DLL 插件 / Context API / 学习页…）把各服务接起来；EX7 后菜单只留动作项 |
| `src/viewmodel/PetController.{h,cpp}` | 总串联点：用户/定时事件 → 状态机 → Presenter；对 View 暴露输入方法，屏蔽全部内部结构 |
| `src/core/PetStateMachine.{h,cpp}` | 业务唯一真相：所有姿态/台词优先级都在这里裁决，界面只读结果 |
| `src/viewmodel/PosePresenter.{h,cpp}` | 结果到表现的转接：序号去重、特效间隔、流式打断 |
| `src/minigame/MiniGameRegistry.{h,cpp}` | 插件注册表演示：`MiniGameRegistry` 自 P7 起**一行未改**，兼容靠外层适配（`MiniGameCompatAdapter`） |
| `src/viewmodel/builtin/*` | P9-A：宿主服务注册化为 builtin 插件，宿主剥离 5 个 `setup*` |
| `src/view/ui/UiContributionHost.{h,cpp}` | P9-C：UI 贡献点分发，宿主不认识任何具体面板 |
| `src/contextapi/PetContextProvider.{h,cpp}`（viewmodel 侧） | 对外数据出口只依赖接口（`IContextProvider`），避免循环依赖 |

## 知识点清单

| 知识点 | 项目中的实例 | 掌握标准 |
|---|---|---|
| 分层与依赖方向 | core ← model / platform / plugin / contextapi ← view（viewmodel 在 view 库内） | 能指出「哪条依赖是被禁止的」（如 contextapi 不得反向依赖 view） |
| 纯逻辑 / 副作用分离 | `core/` 零 Qt；Win32、SQL、网络全部关在实现层 | 能解释这如何带来「脱 UI 单测」（L10） |
| 状态机集中裁决 | `PetStateMachine` 的优先级链（一次性 > 深夜 > 菜单互动 > 工作态 > 时段/睡眠 > 挂机 > 陪玩 > 静息） | 能说出「为什么优先级要集中在一处」 |
| 组合根与依赖注入 | `PetWindow::setup*`；`PluginContext` 注入 controller/db/capabilities（全部可空，缺失降级） | 理解「谁 new 谁、谁注入谁」 |
| 接口隔离 | `IDesktopObserver` / `IPlugin` / `IContextProvider` / `IGameCompanionSource` | 能为新需求定义合适的最小接口 |
| 零回归三件套 | ① 默认值即旧行为（`WorkState::Unknown` / `MenuInteraction::None` 直接跳过分支）② 可选接口（`IMiniGameCompanionSource::readSnapshot()` 向后兼容）③ 外层适配（`MiniGameCompatAdapter` 不碰注册表） | 能在自己的改动里复用这三招 |
| 能力注册表模式 | `CapabilityRegistry`：宿主与插件只按能力 id 交互（`service.growth` / `ext.<pluginId>.<tool>`） | 能画出「插件注册 → 宿主消费」的时序 |
| 贡献点协议 | `PluginContribution`（ContextMenu / TrayMenu / SettingsTab / WorkbenchPage…）+ `IPluginUiHost` | 能解释「宿主零业务分支」如何成立 |

## 实践任务

### 任务 1 · 读：画两张图

1. 分层依赖图：6 个静态库 + app，标注每层链接的 Qt 模块；
2. 一次「右键投喂」的时序图：菜单 → Controller → 状态机 → Presenter → 立绘/气泡，
   标出途中经过的每一层。

**验收**：图中不出现「View 直接调 core 状态机」这类越层箭头（除组合根与测试外）。

### 任务 2 · 读：解剖一次零回归重构

读 `docs/ARCHITECTURE.md` 附录 A（P7 裁决）与 `docs/PLUGIN-ARCHITECTURE.md`，
回答：P7 为什么「不推倒重来」？净增了哪三层？`MiniGameRegistry` 为什么能一行不改？

**验收**：能用「渐进式泛化 + 净增层」解释 P9-A 剥离 5 个 `setup*` 的过程。

### 任务 3 · 想：设计一个不碰宿主的扩展

假设要新增「第五个小游戏 · 打地鼠」，只允许改：`core/`（纯逻辑）、`minigame/`（视图+插件）、
`cmake/Libraries.cmake`（登记）与注册表一行。写出每一步动哪些文件、为什么宿主零改动。

**验收**：与 `MINIGAME-INTERFACE.md` §12「接 Token 的零改动接入」实证清单对照，
你的方案应当同构（差别只在玩法逻辑）。

## 自检问题

1. `whalepet_view` 一个库里同时放 `view/` 与 `viewmodel/`，为什么可以？
2. 状态机的「Unknown/None 即跳过」设计，解决的是什么风险？
3. 组合根集中在 `PetWindow`，好处是什么？测试里怎么替代它（提示：测试直接构造局部组合）？
4. 「能力 id 驱动」相比「宿主直接调具体类」好在哪里（提示：插件可来自 DLL / 外部进程）？
5. P9-C 之后，为什么新增一个 UI 面板不需要改 `PetWindow`？

## 延伸阅读

- [`../ARCHITECTURE.md`](../ARCHITECTURE.md)（含附录 A~F 全部裁决记录）
- [`../PLUGIN-ARCHITECTURE.md`](../PLUGIN-ARCHITECTURE.md)（三层插件与红线）
- [`../STATE-MACHINE.md`](../STATE-MACHINE.md)（状态机权威设计）
- `docs/ROADMAP-P7-Fin.md`、`docs/ROADMAP-P9-Fin.md`（两次零回归重构的完整记录）
