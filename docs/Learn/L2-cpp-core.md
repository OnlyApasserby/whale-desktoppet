# L2 · C++17 语言与设计（零 Qt 纯逻辑层）

> 阶段定位：本项目最值得学的设计是「**纯逻辑与副作用分离**」——`src/core/` 下 61 个文件
> **几乎不依赖 Qt**，只用 C++17 标准库，因此可以脱离界面单独编译、单独测试。
> 本阶段以 `core/` 为教材学 C++17，同时建立「可测性优先」的工程习惯。

## 阶段目标

- 掌握本项目实际用到的 C++17 特性子集（不是全书，而是**项目用到的**）；
- 能读懂并改写一个核心逻辑模块（如扫雷规则、状态机）；
- 理解「依赖注入 + 纯函数」如何让逻辑可单测——这是 L10 的前提。

## 先修

- L1（能构建项目）；
- C 语言基础：指针、结构体、函数、基本控制流。

## 对应源码（本阶段教材）

| 文件 | 学什么 |
|---|---|
| `src/core/PetTypes.h` | 基础类型：`enum class`（`EventType` / `Zone` / `Fx`）、struct（`Event` / `PoseResult`）、定宽整型（`std::int64_t` / `std::uint32_t` 表示毫秒时间戳与序号） |
| `src/core/IRandom.h` | **依赖注入**的抽象：接口只有取随机数一个方法；生产代码注入真随机，测试注入可控伪随机 |
| `src/core/PetStateMachine.{h,cpp}` | 本阶段的大教材：头文件/实现分离、`namespace`、`const` 正确性、私有实现细节、注释即文档的写法 |
| `src/core/Minesweeper.{h,cpp}` | 中等规模纯逻辑：网格数据结构、规则判定、胜负结算 |
| `src/core/Chess.{h,cpp}` | 复杂纯逻辑：合法着法 / 王车易位 / 吃过路兵 / 兵升变 / 将军将死逼和（约千行，适合练「读大函数」） |
| `src/core/TokenCatch.{h,cpp}`、`src/core/RobotKitten.{h,cpp}` | 同类不同玩法，对比读能看出「数据结构如何贴合玩法」 |
| `src/core/LineTable.{h,cpp}` | 资源解析：外部文本 → 内存表（`std::vector` + 字符串处理） |
| `src/core/PythonImports.{h,cpp}` | 纯文本处理算法（import 归位去重），零依赖、可单测的范例 |
| `src/core/LineArt.{h,cpp}`、`src/core/AbstractArt.{h,cpp}`、`src/core/DrawingPalette.{h,cpp}` | 几何 / 随机序列生成：同一输入（种子）必然复现同一输出 |
| `src/plugin/PluginInterface.h` | 纯虚接口 + 默认实现 + `std::move`（`SimplePlugin` 构造） |
| `src/model/Database.h` | 禁拷贝：`Database(const Database&) = delete;`（RAII 持有连接的类不可拷贝） |

## 知识点清单

| 知识点 | 项目中的实例 | 掌握标准 |
|---|---|---|
| 头文件与实现分离、`#pragma once` | 全部 `core/*.h` / `*.cpp` 配对 | 能说出哪些内容必须放头文件、哪些放 cpp |
| 命名空间 | `whalepet::core`、`whalepet::model`、`whalepet::plugin` | 理解命名空间如何替代类前缀、避免符号冲突 |
| `enum class` | `core::EventType`、`core::Zone`、`core::WorkState` | 知道它相比 C 的 `enum` 强在哪（不隐式转 int、须限定作用域） |
| struct 与默认成员初始化 | `struct PluginInfo { QString version = ...; }` | 会用 `= 默认值` 减少构造函数样板 |
| const 正确性 | `PetStateMachine` 的 `const` 成员函数（`daySlot()` / `canSpeak()`） | 能判断一个方法该不该是 const |
| 引用传参 | `PoseResult handle(const Event &event)` | 说得清「值 / const 引用 / 指针」三种传参的取舍 |
| 定宽整型与时间戳 | `std::int64_t nowMs`（毫秒）、`std::uint32_t m_fxSerial` | 理解为什么不用 `int` 存时间与序号 |
| RAII 与禁拷贝 | `Database` 删除拷贝构造；`QSqlDatabase` 成员 | 能解释持有资源的类为什么禁止拷贝 |
| 抽象接口 + 依赖注入 | `IRandom` 注入 `PetStateMachine` | 能说出「不注入会怎样」（测试不可控） |
| 指针可空约定 | `PluginContext` 全部成员可空，注释明确「缺失时优雅降级」 | 建立「可空 = 必须处理」的条件反射 |
| 范围 for 与初始化列表 | `main.cpp` 的 `const char *files[] = {...}` + `for (const char *path : files)` | 熟练使用现代循环写法 |
| `std::string` 与 Qt `QString` 的边界 | `core` 用 `std::string`，`view` 用 `QString`，边界处转换 | 理解「纯逻辑层不引 Qt」带来的类型分层 |

## 实践任务

### 任务 1 · 读：状态机走查

通读 `core/PetStateMachine.h`（注释非常详细），回答：

- `handle()` 的输入输出契约是什么？
- 姿态优先级链是什么（一次性事件 > 深夜 > 菜单互动 > 工作态 > …）？
- `m_fxSerial` 为什么 `reset()` 刻意不清零？

**验收**：能向别人复述「一次点击如何变成一次立绘 + 台词」。

### 任务 2 · 改：给扫雷加一条规则

在 `core/Minesweeper` 里选一个小改动（例如：为「首次点击位置及邻域不踩雷」增加保护，
或给某个边界条件补一个早退），只改 `core/`，然后跑 `test_minesweeper` 确认既有用例不回归、
按需补充新用例。

**验收**：`ctest -C Debug -R test_minesweeper` 全绿；说不出「我改了什么、为什么安全」就不算完成。

### 任务 3 · 读：对比两种「随机」

- `core/IRandom.h`（注入随机源）与 `core/LineArt` / `core/DrawingPalette`（种子驱动可复现随机）。
- 思考：桌宠「待机小剧场」要的是哪种？「抽象画每次不同」要的是哪种？

**验收**：能解释为什么绘画模块要「同种子可复现」（测试要断言输出）。

## 自检问题

1. `core/` 为什么不 include 任何 Qt 头文件？这样做换来了什么（提示：L10）？
2. `enum class WorkState` 里的 `Unknown` 成员为什么重要（提示：零回归设计，见 L6）？
3. `PetStateMachine::handle()` 只依赖参数与成员状态，这种函数叫什么？它给测试带来什么好处？
4. 为什么 `core::Event` 里用 `std::int64_t` 存时间而不是 `int`？

## 延伸阅读

- [`../STATE-MACHINE.md`](../STATE-MACHINE.md)（状态机设计文档，读它再读源码事半功倍）
- [`../MINIGAME-INTERFACE.md`](../MINIGAME-INTERFACE.md)（各小游戏纯逻辑层规格）
- `tests/test_state_machine.cpp`、`tests/test_minesweeper.cpp`、`tests/test_chess.cpp`（看别人怎么测这些纯逻辑）
