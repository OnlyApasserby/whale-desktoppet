# L9 · Win32 平台集成与优雅降级

> 阶段定位：项目目标平台**仅 Windows**，但 Win32 代码被刻意关在小笼子里——
> 头文件不泄漏 `windows.h`，失败一律降级不崩溃。本阶段读透 `src/platform/`（10 个文件）
> 与 `view/GlobalHotkey`，学「如何安全地写平台相关代码」。

## 阶段目标

- 掌握「Win32 细节全部关在 .cpp 内」的封装纪律（避免宏污染头文件）；
- 会用 `QAbstractNativeEventFilter` 在 Qt 事件流里截获原生消息；
- 理解低层钩子的安装/卸载时机（只在采集期间存在）；
- 能把「优雅降级」写成可测路径（非 Windows / 注册失败 / API 失败各有归宿）。

## 先修

- L4（Widgets 事件基础）；
- Windows 消息循环的常识（消息 → 窗口过程）。

## 对应源码（本阶段教材）

| 文件 | 学什么 |
|---|---|
| `src/platform/DesktopObserver.{h,cpp}` | 平台接口：前台窗口标题 / 进程名、空闲时长、键鼠活跃度、会话锁定 / 屏保——**只计数不记录内容**的隐私边界 |
| `src/platform/EmptyDesktopObserver.{h,cpp}` | 空实现：非 Windows 或关闭感知时的零成本替身（返回「未知」而非伪造数据） |
| `src/platform/Win32DesktopObserver.{h,cpp}` | Win32 真实采集：`GetForegroundWindow`、`GetLastInputInfo`、`SetWindowsHookExW` 低层键鼠钩子（**只计数**）、`OpenInputDesktop` / `SystemParametersInfoW` 会话状态；`setObserving()` 生命周期（钩子只在采样期间存在，默认关闭 = 零系统资源） |
| `src/platform/Win32TextUtil.{h,cpp}` | 纯函数工具：宽字符 → UTF-8、路径取文件名（可脱系统单测） |
| `src/platform/Win32ScreenColorPicker.{h,cpp}` | P11 屏幕取色：**1×1 BitBlt**（刻意不用 `GetPixel`）+ 系统 Magnification API 放大镜 + `MagInitialize` 失败自动降级为自绘放大镜 |
| `src/view/GlobalHotkey.{h,cpp}` | 全局热键：`RegisterHotKey(nullptr, ...)` 注册到**当前线程消息队列**（不需要 HWND），`nativeEventFilter` 截获 `WM_HOTKEY` → `emit activated()`；注册失败（键位被占用）返回 false 并写明原因，调用方降级为「只保留菜单入口」 |
| `src/viewmodel/RecycleBinService.{h,cpp}` | `SHQueryRecycleBin` 随机轮询回收站；查询失败或非 Windows 一律视为「未知」——**不伪造「非空」、不提醒** |
| `cmake/Libraries.cmake` 的 `if(WIN32)` 段 | 平台条件编译与系统库链接：`user32` / `gdi32` / `magnification` / `shell32`（均为 Windows SDK 随附，非第三方依赖） |

## 知识点清单

| 知识点 | 项目中的实例 | 掌握标准 |
|---|---|---|
| 头文件洁癖 | `GlobalHotkey.h` **刻意不包含 `windows.h`**，Win32 细节全在 .cpp | 能解释 `windows.h` 宏污染的经典事故（`max`/`min` 宏，见 `TRAP-P7-014`） |
| `QAbstractNativeEventFilter` | `GlobalHotkey::nativeEventFilter`（`eventType == "windows_generic_MSG"`） | 知道原生消息如何进入 Qt 事件流 |
| 线程消息队列 | `RegisterHotKey` 到当前线程（无窗口） | 理解「为什么不需要 HWND」 |
| 低层钩子生命周期 | `Win32DesktopObserver::setObserving()` | 能回答「钩子常驻会发生什么」（全局性能与隐私风险） |
| 隐私最小化 | 键鼠只计次不记录；空闲用 `GetLastInputInfo` | 理解「采集边界写进接口注释」的工程习惯 |
| 优雅降级三态 | 非 Windows / API 失败 / 资源缺失各有明确行为 | 能把降级路径写成一等公民（可测） |
| GDI 取色 | 1×1 `BitBlt` vs `GetPixel`（前者兼容多显示器 DPI 场景） | 说得清两种取色的差异与选型理由 |
| 系统库链接 | CMake `target_link_libraries(... user32 gdi32 magnification shell32)` | 知道这些是 SDK 系统库，不算第三方依赖 |

## 实践任务

### 任务 1 · 读：一次感知采样的全程

从 `viewmodel/EnvironmentService` 的采样定时器出发，经 `DesktopObserver` 接口到
`Win32DesktopObserver` 的各 Win32 API，再到 `core::WorkStateRules` 判定，最后驱动立绘。

**验收**：能回答「关闭感知时钩子何时卸载」「会话锁定如何让桌宠暂停」。

### 任务 2 · 读：降级清单

把 `EmptyDesktopObserver`、`Win32ScreenColorPicker` 的 `MagInitialize` 失败分支、
`RecycleBinService` 的查询失败分支、`GlobalHotkey` 的注册失败分支列成一张表：
触发条件 → 行为 → 用户可见什么。

**验收**：表中不存在「崩溃」或「静默无反馈」两列（本项目口径：不崩溃、不静默）。

### 任务 3 · 改：给 Win32TextUtil 补测试

仿照 `tests/test_win32_observer.cpp`，为 `Win32TextUtil` 的宽字符 → UTF-8 转换补一条测试
（构造一个含非 ASCII 的宽字符串，断言往返正确）。

**验收**：CTest 全绿；能解释为什么这个「纯函数工具」值得单独拆出来（可脱系统单测）。

## 自检问题

1. 为什么 `GlobalHotkey.h` 不 include `windows.h`？如果包含了会惹什么麻烦？
2. `RegisterHotKey` 注册到线程消息队列，消息如何被 `QAbstractNativeEventFilter` 看到？
3. 低层钩子为什么「只在采集期间存在」？默认关闭时系统开销是什么？
4. 屏幕取色为什么用 1×1 `BitBlt` 而不是 `GetPixel`？
5. 回收站提醒的「边沿触发」指什么？为什么查询失败不能当作「非空」？

## 延伸阅读

- [`../BUILD.md`](../BUILD.md)（Win32 相关构建选项）
- [`../DRAWING.md`](../DRAWING.md) §5.1（屏幕取色实现与依赖口径）
- [`../SETTINGS.md`](../SETTINGS.md) §「智能感知」（隐私边界设置项）
- `docs/pitfalls/p7/`（`TRAP-P7-014`：`windows.h` 的 `max` 宏；钩子相关条目）
- `tests/test_win32_observer.cpp`、`tests/test_platform_skeleton.cpp`
