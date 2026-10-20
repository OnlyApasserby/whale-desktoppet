# L4 · Qt Widgets 界面：桌宠外壳与全部面板

> 阶段定位：桌面宠物是「没有主窗口的 GUI 程序」——透明、无边框、置顶、托盘常驻。
> 本阶段读透 `src/view/`（49 个文件），掌握 Qt Widgets 的窗口系统、交互与表现手段。

## 阶段目标

- 掌握无边框透明置顶窗口的做法与坑（`Qt::Tool`、`WA_TranslucentBackground`、不抢焦点）；
- 会实现拖拽、右键菜单、系统托盘、对话框与自定义绘制；
- 理解 QSS 全局样式表如何统一外观（本项目强制黑底白字，见 qt-ui 规范）；
- 能独立给设置面板加一个新开关并落库（贯穿 L4/L5 的综合练习）。

## 先修

- L3（QObject / 信号槽 / 事件）；
- 建议先跑一遍程序，对照根 [`../../README.md`](../../README.md) 「快速上手」建立体感。

## 对应源码（本阶段教材）

| 文件 | 学什么 |
|---|---|
| `src/view/PetWindow.{h,cpp}` | 本阶段大教材：窗口标志（无边框 / 置顶 / `Qt::Tool`）、透明背景、鼠标分区点击（头/肚/尾）、拖拽 + 松手惯性、贴边吸附判定调用、右键菜单结构（EX7 后只剩动作项）、托盘图标、组合根（各 `setup*` 装配） |
| `src/view/PoseView.{h,cpp}` | 立绘显示控件：按 key 切图、与 `PoseLibrary` 的协作 |
| `src/view/PoseLibrary.{h,cpp}`、`src/view/PoseImageLoader.{h,cpp}`、`src/view/AssetsResource.{h,cpp}` | 资源加载策略：core/warm/按需三档 + LRU 容量上限 + 负缓存；**严格图片限制**（尺寸必须 256×256、仅 Qt 原生格式）——同时是超大图 OOM 闸门；`Q_INIT_RESOURCE` 收敛 |
| `src/view/SpeechBubble.{h,cpp}` | 无边框气泡：定位、自动隐藏、与立绘联动 |
| `src/view/StatusPanel.{h,cpp}`、`src/view/ContentPanel.{h,cpp}` | 面板型窗口：日常 / 成就 / 日记等内容展示 |
| `src/view/DialoguePanel.{h,cpp}` | P8 预设问答面板：问题 + 1~3 个回答按钮的无边框工具窗 |
| `src/view/HotwordDialog.{h,cpp}` | `QDialog` 模态输入：热词 → 表情 |
| `src/view/SettingsDialog.{h,cpp}` | 多页设置面板：分页组织（陪伴表现 / 日常·成就·日记 / 小游戏 / 工作台 / 智能感知 / 数据与重置） |
| `src/view/ui/WorkBenchPanel.{h,cpp}` | 页签容器（`QTabWidget`）：第 1 页「干活」，其余页由插件贡献 |
| `src/view/ui/DrawingBoardView.{h,cpp}` | `QPainter` 自定义绘制：笔触模型、纯白画布 |
| `src/view/ui/AbstractArtView.{h,cpp}` | 离屏累积绘制 + 33ms 刷新 + 满幅淡出重来 |
| `src/view/ui/LineArtView.{h,cpp}`、`src/view/ui/DrawingShapes.{h,cpp}` | 几何线条画渲染 |
| `src/view/ui/ScreenColorPickerOverlay.{h,cpp}` | 全屏覆盖层：左键取色 / 右键取消（Win32 部分见 L9） |
| `src/view/ui/UiContributionHost.{h,cpp}` | 贡献点分发：把插件 UI 挂进菜单 / 托盘 / 设置页 / 工作台页（L7 细读） |
| `resources/qt-ui/default.qss` + `project.qss` | 全局样式表：黑底白字基线 + 项目控件规则；界面代码**禁止**写局部样式 |
| `src/common/UiPalette.h`、`src/common/PetVisuals.h` | 代码内共享的配色与视觉常量（与 qss 对应） |

## 知识点清单

| 知识点 | 项目中的实例 | 掌握标准 |
|---|---|---|
| 窗口标志组合 | `Qt::FramelessWindowHint \| Qt::Tool` + `WA_TranslucentBackground` + 置顶 | 能逐项解释每个标志解决什么问题（不抢焦点用 Tool） |
| 鼠标事件与手势判定 | `PetWindow` 的按下/移动/释放；「移动 > 4px 才进入拖拽」；三连击判定 | 能实现一个不抖动的拖拽 |
| 惯性滑行 | 松手后按速度衰减移动（`PetController` + 定时器推进） | 理解「物理简化模型」如何用定时器驱动 |
| 分区点击 | 按立绘高度分头/肚/尾三区（`core::Zone`） | 会把界面坐标映射到业务语义 |
| `QMenu` / `QAction` | 右键菜单（EX7 精简后只剩动作项，开关全进设置面板） | 会构建多级菜单并保持结构守卫测试通过 |
| `QSystemTrayIcon` | 托盘常驻、单击/双击切换显示、通知（回收站提醒） | 知道「关闭窗口 ≠ 退出进程」的实现 |
| `QDialog` 与模态 | `HotwordDialog`、导入外部代码对话框 | 会区分模态/非模态及返回值约定 |
| `QTabWidget` 与页贡献 | `WorkBenchPanel` 多页化（P11） | 理解「容器不认识具体页面」的分发思想 |
| `QPainter` / `QPaintEvent` | 绘画三页、气泡自绘 | 会写一个 `paintEvent`，知道重绘触发条件 |
| QSS 样式表 | `main.cpp` 先设 Fusion + 暗色，再 `setStyleSheet` 拼两份 qss | 能解释「为什么必须先 Fusion 再 qss」（Windows 原生样式会忽略部分规则） |
| 控件尺寸自算 | `docs/mapinit.md`：地图/棋盘尺寸必须由自身参数显式计算，**禁止用布局返回值定尺寸** | 记住这条项目铁律及其原因 |
| 对象命名与可测性 | 控件统一 `objectName`（`StudyAvailableList` 等）供测试查找 | 理解「为可测而命名」 |

## 实践任务

### 任务 1 · 读：外壳解剖

通读 `PetWindow.{h,cpp}`，列出：窗口标志在哪设置、透明如何实现、拖拽状态机有哪几个态、
右键菜单有哪些动作项、托盘有哪些行为。

**验收**：能回答「桌宠被拖出屏幕时如何夹回可见区域」以及「贴边 20px 判定的纯逻辑在哪」
（`core/DesktopEdge.h`，界面只调用）。

### 任务 2 · 读：样式管线

从 `main.cpp` 的 `loadGlobalStyleSheet()` 读到 `resources/qt-ui/` 下两份 qss，
确认「界面代码不写局部样式」的约定；再打开 `SettingsDialog` 任一面板核对。

**验收**：能说出新增一个控件时外观从哪里来（全局 qss，不是局部 setStyleSheet）。

### 任务 3 · 改：加一个设置开关（综合练习）

在「陪伴表现」页仿照既有开关加一个新开关（例如「调试 tick 输出」），要求：
落库到 `settings.json_ext`（链路见 L5 任务 2）、`applySettings` 时生效、
若影响界面行为需在 `test_smoke` 或对应测试补一条守卫（含反向验证：mutation 下红灯）。

**验收**：Debug 构建通过、CTest 全绿、重启程序开关状态保持。

## 自检问题

1. 为什么桌宠用 `Qt::Tool` 而不是普通窗口？任务栏图标怎么消失的？
2. 「关闭窗口仅隐藏」靠哪两行代码实现？退出路径有哪几条？
3. 本项目为什么强制黑底白字 + Fusion？谁负责统一外观（qss 还是每个控件）？
4. `docs/mapinit.md` 禁止「用布局返回值定尺寸」，你读的哪个控件踩过这个坑？
5. `PoseLibrary` 为什么不启动时全量预载 93 张立绘？（LRU + 负缓存 + 严格图片限制）

## 延伸阅读

- [`../PRESENTATION.md`](../PRESENTATION.md)（立绘资产与窗口交互表现，§3.1 贴边规则）
- [`../SETTINGS.md`](../SETTINGS.md)（设置项清单与面板设计）
- [`../POSE-ASSETS.md`](../POSE-ASSETS.md)（立绘加载路径 A 与 M3 内存指标）
- [`../DRAWING.md`](../DRAWING.md)（P11 绘画模块与工作台多页化）
- [`../mapinit.md`](../mapinit.md)（地图控件尺寸铁律）
- `docs/pitfalls/p1/`、`p11/`（窗口与绘制的真实踩坑）
