# WhalePet · C++/Qt6 学习规划（docs/Learn）

> 本目录把 **WhalePet 项目本身当作教材**，整理成一条「从零基础到能独立扩展本项目」的
> C++17 / Qt 6.8.4 学习路线：每个阶段都锚定项目里的**真实源码**（可读、可改、可跑），
> 学完即掌握一个可迁移的工程能力，而不是孤立语法点。
>
> 关联：环境与命令基线见 [`../BUILD.md`](../BUILD.md)、测试策略见 [`../TESTING.md`](../TESTING.md)、
> 架构总览见 [`../ARCHITECTURE.md`](../ARCHITECTURE.md)、踩坑记录见 [`../pitfalls/`](../pitfalls/)。
>
> **建立日期**：2026-10-15。**适用对象**：有 C 语言（或任意语言）基础、想通过一个完整
> Windows 桌面应用掌握 C++/Qt 的开发者。

---

## 一、学习路线总表

| 阶段 | 文件 | 主题 | 核心教材（源码） | 先修 | 建议时长 |
|---|---|---|---|---|---|
| L1 | [`L1-build-system.md`](L1-build-system.md) | 构建体系：CMake + Qt6 + MSVC | 顶层 `CMakeLists.txt`、`cmake/*.cmake`、`CMakePresets.json` | 无 | 3h |
| L2 | [`L2-cpp-core.md`](L2-cpp-core.md) | C++17 语言与设计（零 Qt 纯逻辑层） | `src/core/**`（61 个文件） | L1 | 12h |
| L3 | [`L3-qt-core.md`](L3-qt-core.md) | Qt 核心机制：QObject / 信号槽 / 事件循环 | `src/viewmodel/PetController`、`src/view/PoseView`、`SpeechBubble` | L2 | 8h |
| L4 | [`L4-widgets.md`](L4-widgets.md) | Qt Widgets 界面：桌宠外壳与面板 | `src/view/**`（49 个文件） | L3 | 12h |
| L5 | [`L5-data-layer.md`](L5-data-layer.md) | 数据层：Qt SQL / SQLite / 仓储 | `src/model/**`（22 个文件） | L3 | 5h |
| L6 | [`L6-architecture.md`](L6-architecture.md) | 架构与分层：状态机 / 编排 / 依赖方向 | `docs/ARCHITECTURE.md` + 全仓库 | L2~L5 | 5h |
| L7 | [`L7-plugin-system.md`](L7-plugin-system.md) | 插件化：接口 / 注册表 / 三层装载 | `src/plugin/**`、`src/minigame/**` | L6 | 8h |
| L8 | [`L8-network-ipc.md`](L8-network-ipc.md) | 网络与 IPC：QProcess / 本地通道 / JSON-RPC | `src/contextapi/**`、`minigame/chess/UciEngine` | L6 | 6h |
| L9 | [`L9-win32-platform.md`](L9-win32-platform.md) | Win32 平台集成与优雅降级 | `src/platform/**`、`view/GlobalHotkey` | L4 | 4h |
| L10 | [`L10-testing.md`](L10-testing.md) | 自动化测试：Qt Test / 替身 / 端到端 | `tests/**`（40 个源文件、38 个目标） | L2 | 6h |
| L11 | [`L11-packaging.md`](L11-packaging.md) | 打包发布：windeployqt / NSIS / 台账 | `scripts/**`、`docs/release.md` | L1 | 3h |

**总时长约 72 小时**（按每天 2~3 小时约 1 个月）。L2 之后可按兴趣跳分支：
界面方向 L4→L9，后端/架构方向 L5→L7→L8；L6 建议所有人学。

---

## 二、每个阶段的统一结构

每个阶段文件都按同一模板编写，便于自检：

| 小节 | 作用 |
|---|---|
| 阶段目标 | 学完这一阶段「能做什么」 |
| 先修 | 依赖哪些阶段 / 外部知识 |
| 对应源码 | 本阶段的「教材清单」：文件 → 学什么 |
| 知识点清单 | C++/Qt 知识点 → 项目中的真实实例 → 掌握标准 |
| 实践任务 | 由读到改的三级任务，全部**可验证** |
| 自检问题 | 答不上来就回到上一步 |
| 延伸阅读 | 对应的项目设计文档 |

**实践任务的验收口径**：改动后必须能构建（`cmake --build build --config Debug`），
涉及测试的任务必须 CTest 全绿——本项目**禁止**用删除断言、注释用例、放宽比较的方式让测试变绿
（口径见 [`../TESTING.md`](../TESTING.md)、[`../README.md`](../README.md) §六）。

---

## 三、开工前准备

1. **环境**：按 [`../BUILD.md`](../BUILD.md) 装好 Qt 6.8.4（含 WebP 图像插件与 SQLite 驱动）、
   MSVC（VS 18 2026）、CMake 4.4.2。
2. **首次构建**（在仓库根目录）：
   ```powershell
   & 'C:\Program Files\CMake\bin\cmake.exe' -S . -B build -G "Visual Studio 18 2026" -A x64 -DCMAKE_PREFIX_PATH="D:/Qt-debug"
   & 'C:\Program Files\CMake\bin\cmake.exe' --build build --config Debug --parallel
   ```
3. **跑起来**：`build/Debug/WhalePet.exe`，对照根 [`../../README.md`](../../README.md) 的
   「快速上手」把每个功能点一遍——后面所有阶段都会反复引用这些行为。
4. **跑测试**：`$env:QT_QPA_PLATFORM='offscreen'; ctest --test-dir build -C Debug --output-on-failure`。

> **崩溃约定（重要）**：学习过程中一旦遇到进程崩溃（退出码 `0xC0000409` / `-1073740791`、
> `0xC0000005` 等），**立即停止**编译 / 测试 / 复现尝试，不要自行加调试插桩，
> 请自行使用 Qt Creator / WinDbg 定位。

---

## 四、学习方法建议

1. **先读后写**：每个阶段先按「对应源码」通读，再合上文档回答「自检问题」，最后才做实践任务。
2. **改最小的一行**：优先做「加一个字段 / 加一个分支 / 加一条测试」这类小改动，观察构建与测试的反馈。
3. **善用搜索**：项目 280+ 个源文件，找符号用 IDE 的「转到定义 / 查找引用」，
   找报错文本用全文搜索——这正是 [`../pitfalls/`](../pitfalls/) 里 114 条记录的产生方式。
4. **交叉验证**：读完设计文档的描述后，回到源码核对实现；发现文档与代码不一致时，
   以**当前源码**为准并在文档登记（项目约定：技术文档与踩坑记录共用同一入口）。
5. **不要跳 L6**：分层与依赖方向是后面所有阶段（插件化 / IPC / 测试替身）的地基。
