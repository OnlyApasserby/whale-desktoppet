# L3 · Qt 核心机制：QObject / 信号槽 / 事件循环

> 阶段定位：Qt 的一切都长在 `QObject` 上。本阶段通过「一次点击如何让桌宠换立绘」
> 这条主线，掌握 QObject 对象树、信号与槽、事件循环、定时器与 QString——
> 这些是后面界面层（L4）与数据层（L5）的共同基础。

## 阶段目标

- 理解 `QObject` 对象树与父子所有权（谁负责 delete）；
- 会读写新旧两种 `connect()` 语法，读懂 `signals:` / `slots:` / `Q_OBJECT` 宏；
- 理解事件循环：`app.exec()` 不返回期间，程序在「等事件 → 分发 → 处理」中循环；
- 会用 `QTimer` 做周期驱动，会处理鼠标事件，会正确使用 `QString`。

## 先修

- L2（C++ 基础与纯逻辑层）；
- 「回调函数」的概念（信号槽是类型安全的回调）。

## 对应源码（本阶段教材）

| 文件 | 学什么 |
|---|---|
| `src/app/main.cpp` | 应用入口：`QApplication`、`setQuitOnLastWindowClosed(false)`（托盘常驻的关键）、`QStyleFactory::create("Fusion")`、`styleHints()->setColorScheme(Qt::ColorScheme::Dark)`、全局样式表装载 |
| `src/viewmodel/PetController.{h,cpp}` | 本阶段大教材：`QObject` 子类、`start()/stop()` 用 `QTimer` 做 tick 驱动、输入方法（`handleClick` / `handleDragBegin` / `handleDragEnd` / `handleMenuAction`）如何翻译成 `core::Event` |
| `src/view/PoseView.{h,cpp}` | 最简自定义 widget：如何把一个「显示立绘」的视图做成可复用组件 |
| `src/view/SpeechBubble.{h,cpp}` | 气泡控件：与 `PosePresenter` 的信号协作 |
| `src/viewmodel/PosePresenter.{h,cpp}` | 「状态机结果 → 界面表现」的转接层：读 `PoseResult`、抑制重复表现（序号去重） |
| `src/viewmodel/ChatService.{h,cpp}` | 服务层 QObject：如何与控制器、状态机之间用信号解耦 |
| `src/view/GlobalHotkey.{h,cpp}` | `QAbstractNativeEventFilter`：在 Qt 事件流里截获**原生** Windows 消息（L9 的接口） |
| `src/view/PetWindow.{h,cpp}` | 综合运用：窗口级事件处理 + 大量 connect（L4 细读，本阶段先看它的 `connect` 清单） |

## 知识点清单

| 知识点 | 项目中的实例 | 掌握标准 |
|---|---|---|
| `Q_OBJECT` 宏与元对象系统 | 所有需要信号槽的类 | 知道它为什么必须出现在类私有区、以及「新增信号后要重新跑 moc」 |
| 对象树与所有权 | `new PetWindow()` 不 delete；`PetController(view, bubble, parent)` | 能回答「parent 是谁」决定「谁被销毁」 |
| 信号与槽（函数地址语法） | `connect(button, &QPushButton::clicked, this, &Xxx::onClicked)` | 能编译期检查连接是否正确；不再用字符串 `SLOT()` 宏 |
| `Q_UNUSED` 与默认实现 | `IPlugin::start()` 的 `Q_UNUSED(ctx)` | 理解虚函数默认实现 + 参数弃用的写法 |
| 事件循环 `exec()` | `main.cpp` 的 `return app.exec()` | 能解释「关闭窗口为什么不退出」（`setQuitOnLastWindowClosed(false)`） |
| `QTimer` | `PetController::start()` 的 tick；`FlickerService` 的单次定时器 | 会区分周期 / 单次定时器及停止时机 |
| 事件处理虚函数 | `PetWindow` 的 `mousePressEvent` / `mouseMoveEvent` / `mouseReleaseEvent`（拖拽三件套） | 知道事件 vs 信号的差异，`event->accept()/ignore()` 的意义 |
| `QString` 家族 | `QStringLiteral`（编译期常量）、`QString::fromUtf8` / `fromLatin1`、`QLatin1Char` | 理解 Qt 字符串是 UTF-16，以及为什么项目统一用 `QStringLiteral` |
| `QGuiApplication::styleHints` | 暗色配色方案（Qt 6.8 条件编译） | 知道 `QT_VERSION_CHECK` 版本宏的用法 |
| 跨层数据流 | View → Controller → StateMachine → Presenter → View | 能画出一条完整链路并指出每层的类型 |

## 实践任务

### 任务 1 · 读：追一条链路

从 `PetWindow` 捕获鼠标按下开始，沿 `PetController::handleClick(core::Zone)` →
`core::PetStateMachine::handle()` → `PoseResult` → `PosePresenter` → `PoseView` / `SpeechBubble`，
把每个跳转的**函数签名与类型**记下来。

**验收**：能回答「View 层为什么不直接碰状态机」（答案：分层，见 L6；Controller 是唯一串联点）。

### 任务 2 · 读：对象树审计

在 `PetWindow` 构造里挑 5 个 `new` 出来的控件，回答每个的 parent 是谁、什么时候销毁；
再确认 `PoseView` / `SpeechBubble` 为什么由 Controller 持有而不是 window。

**验收**：能解释「为什么 `StudyUiPlugin` 析构时不能删除页面」（线索：页签容器接管了父子链，
见 `docs/STUDY.md` §2）。

### 任务 3 · 改：加一条诊断信号

给 `PetController` 加一个 `void tickHandled(int hour);` 信号，在 tick 处理末尾 emit，
在 `main.cpp` 或某个面板里 `connect` 到 `qDebug()` 输出，运行观察输出节奏。

**验收**：能说出 tick 间隔是多少毫秒、以及深夜时段 tick 行为有什么不同
（线索：`core::IdleRules.h` 的待机小剧场与睡眠循环计时）。

## 自检问题

1. `QObject` 的对象树由谁在什么时候释放？手动 `delete` 一个子对象会发生什么？
2. 新旧 `connect()` 语法的区别是什么？为什么本项目推荐函数地址语法？
3. `app.exec()` 阻塞在 `main()` 里，程序靠什么响应点击？（提示：事件循环 + 信号槽）
4. `QStringLiteral("WhalePet")` 比 `"WhalePet"` 好在哪？`QString::fromUtf8` 什么时候必须用？

## 延伸阅读

- [`../ARCHITECTURE.md`](../ARCHITECTURE.md) §3（ViewModel / View 分层与事件流）
- [`../STATE-MACHINE.md`](../STATE-MACHINE.md)（状态机如何被定时器驱动）
- `tests/test_smoke.cpp`（offscreen 下创建真实窗口跑事件，见 L10）
