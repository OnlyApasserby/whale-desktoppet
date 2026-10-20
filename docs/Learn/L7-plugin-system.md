# L7 · 插件化架构：接口、注册表与三层装载

> 阶段定位：P7 起 WhalePet 长出「通用分层插件总线」：内置 / DLL / 外部进程三层插件共存，
> 宿主只按能力 id 交互。本阶段读透 `src/plugin/`（27 个文件）与 `src/minigame/`（24 个文件），
> 这是全项目**设计密度最高**的部分。

## 阶段目标

- 掌握「纯虚接口 + 注册表 + 装载器」的插件架构全貌；
- 理解三层插件的差异与共同协议（内置最快、DLL 同进程、外部进程可崩溃隔离）；
- 理解 ABI 版本协商、C 导出工厂、贡献点协议；
- 能写一个最小 builtin 插件（注册一个只读能力）。

## 先修

- L6（分层与零回归方法）；
- 动态库的基本概念（DLL 在运行期被加载）。

## 对应源码（本阶段教材）

| 文件 | 学什么 |
|---|---|
| `src/plugin/PluginInterface.h` | 插件契约：`PluginInfo` 元数据、`PluginContext` 运行期依赖（全部可空）、`IPlugin` 纯虚接口（`registerCapabilities` / `start` / `stop` / `contributions`）、`SimplePlugin` 便捷基类 |
| `src/plugin/Capability.{h,cpp}` | 能力协议：统一的能力 id、参数与结果约定；`CapabilityRegistry` 注册表 |
| `src/plugin/PluginRegistry.{h,cpp}` | 插件登记与查询：清单顺序、诊断信息 |
| `src/plugin/builtin/BuiltinPluginLoader.{h,cpp}` | 内置层：进程内直接构造，零加载开销 |
| `src/plugin/dll/IPluginFactory.h`、`src/plugin/dll/DllPluginLoader.{h,cpp}` | DLL 层：`extern "C"` 工厂函数导出、`apiVersion` 协商、失败降级；示例插件 `ext_hello`（合法）与 `ext_badabi`（`apiVersion=99` 负例）在 `src/plugin/examples/` |
| `src/plugin/process/ProcessServerSpec.h`、`ProcessPluginConfig.{h,cpp}` | 外部进程层规格与 `plugins.json` 解析（P9-B 下沉为纯逻辑，可单测） |
| `src/plugin/process/McpStdioClient.{h,cpp}` | 分帧 JSON-RPC 客户端（Content-Length 帧头，细节见 L8） |
| `src/plugin/process/McpPluginSession.{h,cpp}`、`ProcessPluginLoader.{h,cpp}` | 单进程会话编排：握手 / `tools/list` 发现 / `tools/call` 异步转发 / **崩溃隔离** |
| `src/plugin/ui/IPluginUiHost.h`、`src/plugin/ui/PluginContribution.h` | UI 宿主契约与贡献点协议（QWidget 仅前向声明，不引入 Widgets 依赖） |
| `src/view/ui/UiContributionHost.{h,cpp}` | 宿主侧分发：把贡献点挂进右键菜单 / 托盘 / 设置页 / 工作台页 |
| `src/minigame/MiniGamePlugin.h`、`MiniGameRegistry.{h,cpp}` | 小游戏插件族：与通用总线的关系（`MiniGameCompatAdapter` 适配，注册表零改动） |
| `src/minigame/MiniGameCompanionSource.h` | EX4：可选接口「陪玩状态自描述」，向后兼容出口 |
| `src/viewmodel/builtin/BuiltinServicePlugins.cpp` | P9-A：6 个宿主服务（养成/胃袋/对话/工作台/回收站/随机闪现）注册为 builtin 插件，各暴露 1 个只读能力 |

## 知识点清单

| 知识点 | 项目中的实例 | 掌握标准 |
|---|---|---|
| 纯虚接口与默认实现 | `IPlugin` 的 `start()/stop()/contributions()` 均有默认体 | 理解「可选重写」如何保持旧插件源码兼容 |
| 多态与虚析构 | `virtual ~IPlugin() = default;` | 能解释基类为什么必须虚析构 |
| `Q_UNUSED` 默认实现 | `IPlugin::start` 忽略 ctx | 同上，写出干净的可选钩子 |
| 注册表模式 | `CapabilityRegistry` / `PluginRegistry` | 能画出「注册 → 发现 → 调用」时序 |
| `extern "C"` 导出 | `IPluginFactory.h` 的工厂函数约定 | 说得清 C 链接为什么能避免名字修饰、稳定 ABI |
| ABI 版本协商 | `apiVersion` 不匹配即拒绝装载（`ext_badabi` 负例） | 理解「插件与宿主分别演进」的风险控制 |
| `QPluginLoader` | DLL 装载与元数据读取 | 知道加载失败的三态（成功 / 拒绝 / 缺失均不报错崩溃） |
| 前向声明解耦 | `PluginInterface.h` 前向声明 `PetController` / `Database` / `QWidget` | 能指认「哪些头文件因此不用 include」 |
| 崩溃隔离 | 外部进程插件由独立进程承载，崩溃不影响宿主 | 能对比三层插件的故障域 |
| 能力 id 命名空间 | `service.growth`（内置）/ `ext.<pluginId>.<tool>`（外部进程） | 理解 id 即协议 |
| 贡献点协议 | `ContributionKind`（ContextMenu / TrayMenu / SettingsTab / WorkbenchPage）+ `order` 排序 | 能解释「宿主不认具体页面」如何做到（L6 终极问题的答案） |

## 实践任务

### 任务 1 · 读：三层对比表

通读三个装载器，列表对比：加载方式、同进程与否、崩溃影响、失败表现、典型用途。

**验收**：能回答「为什么 MCP Client 必须是外部进程插件而不是 DLL」
（线索：第三方进程可能崩溃/行为不可信，见 `PLUGIN-ARCHITECTURE.md` §4）。

### 任务 2 · 读：负例的价值

读 `src/plugin/examples/` 的两个示例插件与 `tests/test_dll_plugin.cpp`，
回答：`ext_badabi` 被拒绝时用户看到什么？装载器如何做到「缺失目录与非插件文件不报错」？

**验收**：理解「优雅降级」在本项目不是口号而是一条条可测路径。

### 任务 3 · 改：写一个最小 builtin 插件

仿照 `src/viewmodel/builtin/StomachServicePlugin.{h,cpp}`，给某个已有服务加一个
只读能力（如 `service.mystatus`），在 `BuiltinPluginLoader` 登记，并用
`test_service_plugins` 的同款写法补一条测试（能力可查、返回结构正确、服务为 null 时降级）。

**验收**：CTest 全绿；能解释「插件无状态、依赖经 `PluginContext` 注入」在你的实现里如何体现。

## 自检问题

1. `IPlugin` 为什么要求「插件本身无状态（进程内单例）」？状态应该放哪？
2. `PluginContext` 的三个成员全部可空，注释说「缺失时优雅降级」——举两个降级实例。
3. `extern "C"` 工厂 + `apiVersion` 这套组合解决了哪两个问题？
4. 贡献点的 `order` 字段是给谁用的？（`ui.study.page` order=5 如何决定页签位置）
5. EX4 的 `readSnapshot()` 作为「向后兼容可选出口」，和直接改接口相比好在哪？

## 延伸阅读

- [`../PLUGIN-ARCHITECTURE.md`](../PLUGIN-ARCHITECTURE.md)（权威设计：模块划分、依赖方向、三层插件、红线 §7）
- [`../MINIGAME-INTERFACE.md`](../MINIGAME-INTERFACE.md)（小游戏插件机制与各插件规格）
- [`../P7-REMAINING-INTERFACES-AUDIT.md`](../P7-REMAINING-INTERFACES-AUDIT.md)（P7.2/P7.3 逐项核查）
- `tests/test_plugin_registry.cpp`、`tests/test_dll_plugin.cpp`、`tests/test_process_plugin.cpp`、`tests/test_service_plugins.cpp`、`tests/test_ui_plugin_host.cpp`（五个测试目标覆盖五个切面）
