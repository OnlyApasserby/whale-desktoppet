# L1 · 构建体系：CMake + Qt6 + MSVC

> 阶段定位：先让「一行代码都没改」的项目在你机器上构建、运行、测试成功——
> 这是后续所有阶段的地基。对应项目文档：[`../BUILD.md`](../BUILD.md)。

## 阶段目标

- 理解本项目 CMake 工程的**模块化编排方式**与依赖方向；
- 能独立完成 configure / build / test，并读懂构建输出里的关键信息；
- 知道 `.qrc` 资源文件如何把立绘、样式表、台词语料嵌进 exe；
- 改一个源文件后能正确重新构建，并说出 Debug / Release 的区别。

## 先修

- 命令行基础（PowerShell 执行命令、环境变量）；
- 「编译 / 链接」的大致概念（源码 → 目标文件 → 可执行文件）。

## 对应源码（本阶段教材）

| 文件 | 学什么 |
|---|---|
| `CMakeLists.txt` | 顶层编排：`project()` 为何必须在顶层直接调用；7 个 `cmake/` 模块的**引入顺序即依赖顺序**；`include()` 与 `add_subdirectory()` 的作用域差异（前者共享变量作用域） |
| `cmake/CompileOptions.cmake` | C++17 标准（`CMAKE_CXX_STANDARD 17` / `STANDARD_REQUIRED` / `EXTENSIONS OFF`）；MSVC 专用选项 `/utf-8`（源码按 UTF-8 解析）与 `/MP`（多进程编译加速） |
| `cmake/QtDependencies.cmake` | `find_package(Qt6 REQUIRED ...)`；**构建期校验** WebP 图像插件与 SQLite 驱动是否存在（缺失即明确报错，不带病运行） |
| `cmake/Libraries.cmake` | 6 个静态库 target 的定义与依赖：`whalepet_core`（零 Qt UI）→ `whalepet_model`（+Sql）→ `whalepet_platform`（+Win32）→ `whalepet_plugin` → `whalepet_contextapi`（+Network）→ `whalepet_view`（+Widgets，**同时容纳 view 与 viewmodel**）；`target_include_directories` / `target_link_libraries` 的 PUBLIC 与 PRIVATE 区别 |
| `cmake/OutputLayout.cmake` | 产物落盘目录约定：Release 产物落 `build/Release/`（含 PDB） |
| `cmake/Executables.cmake` | `WhalePet.exe` 与 `whalepet-mcp.exe` 两个可执行目标 |
| `cmake/Tests.cmake` | 38 个测试目标的注册（供 L10 使用） |
| `cmake/PluginExamples.cmake` | P7.3 动态插件示例（仅构建、不分发） |
| `CMakePresets.json` | VS 生成器的 x64 Debug / Release 预设 |
| `assets/assets.qrc`、`resources/qt-ui/qt-ui.qrc` | 资源文件：立绘 / 台词语料 / 图标 / 全局样式表的嵌入清单 |

## 知识点清单

| 知识点 | 项目中的实例 | 掌握标准 |
|---|---|---|
| `project()` 与语言声明 | `project(WhalePet VERSION 0.4.0 LANGUAGES CXX)` | 能解释为什么 CMake 要求 `project()` 是顶层字面调用 |
| `include()` vs `add_subdirectory()` | 顶层文件头部注释的完整论证 | 能说出两者变量作用域的差异及本项目取舍理由 |
| target 与传递依赖 | `whalepet_view` PUBLIC 链接 core/model/platform/plugin/contextapi | 能解释测试目标为何能直接构造 `Win32DesktopObserver` 等类型 |
| `qt_add_library` / `qt_standard_project_setup` | `cmake/Libraries.cmake` | 知道 Qt6 对 CMake 的扩展点 |
| AUTORCC 与 `:/` 路径 | `main.cpp` 里 `:/qt-ui/default.qss`、`:/icon/whalepet.ico` | 能追踪一个 `:/` 路径到 qrc 里的真实文件 |
| 多配置生成器 | `--config Debug` / `--config Release` | 知道产物分别落在 `build/Debug/`、`build/Release/` |
| 平台条件编译 | `if(WIN32)` 包裹 Win32 源文件与 `user32`/`gdi32`/`magnification`/`shell32` 链接 | 能解释「仅 Windows」目标如何用 CMake 表达 |

## 实践任务

### 任务 1 · 读：画出依赖图

通读 `CMakeLists.txt` 与 `cmake/Libraries.cmake`，在纸上画出 7 个模块的引入顺序与
6 个静态库的链接依赖，标注每个库各自新增链接了哪些 Qt6 模块（Core / Gui / Widgets / Sql / Network）。

**验收**：能回答「为什么 `whalepet_plugin` 只依赖 `Qt6::Core`？」（答案线索：`PluginInterface.h`
只前向声明 `QWidget`，见 L7）。

### 任务 2 · 改：加一个源文件并登记

在 `src/core/` 仿照 `core/RandomFlickerRules.h` 新增一对 `MyRules.{h,cpp}`（先只写一个纯函数），
在 `cmake/Libraries.cmake` 的 `whalepet_core` 源文件清单里登记，重新 configure + build。

**验收**：构建成功，且能说出「漏登记会发生什么」（答案：链接期未定义符号，或文件根本没进工程）。

### 任务 3 · 读：追踪一个资源路径

从 `main.cpp` 的 `loadGlobalStyleSheet()` 出发，找到 `:/qt-ui/default.qss` 与 `:/qt-ui/project.qss`
在 `resources/qt-ui/` 下的真实文件，再看 `assets.qrc` 里 `:/icon/whalepet.ico` 的登记行。

**验收**：能解释 `Q_INIT_RESOURCE(qt_ui)` 为什么必须出现在 `main.cpp`（线索：静态库资源
不会自动注册；该宏不能写在命名空间内——这是真实踩坑，见 `docs/pitfalls/p1/`）。

## 自检问题

1. 本项目为什么用 `include()` 而不是 `add_subdirectory()` 拆分 `cmake/`？
2. `CMAKE_CXX_EXTENSIONS OFF` 是在要求什么？MSVC 的 `/utf-8` 解决什么问题？
3. Debug 与 Release 构建产物分别在哪里？PDB 为什么保留在 `build/Release/` 而不是随包分发？
4. 如果把 `src/core/Chess.cpp` 从 Libraries.cmake 里删掉，会在哪个阶段报错？报什么？

## 延伸阅读

- [`../BUILD.md`](../BUILD.md)（环境基线、插件确认、常见失败排查）
- [`../TESTING.md`](../TESTING.md)（CTest 注册与运行）
- `docs/pitfalls/p1/`（AUTORCC 未开启、`Q_INIT_RESOURCE` 命名空间问题等真实记录）
