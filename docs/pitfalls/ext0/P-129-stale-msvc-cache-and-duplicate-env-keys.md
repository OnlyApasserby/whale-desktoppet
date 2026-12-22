# 已有 build 缓存绑定旧 MSVC 工具集 + 环境变量大小写重复，导致构建无法增量重配

> **原编号**：`TRAP-EXT0-007`　**阶段**：EXT0（构建环境）　**类型**：构建配置 / 环境
> **字段规范**：现象（可复现步骤 / 报错原文）→ 根因 → 解决或规避 → 影响与关联文档。
> **索引**：`docs/pitfalls/index.md`（由 `docs/README.md` 踩坑记录区指向）。

---

**日期**：2026-12-22　**影响面**：`build/` 增量配置与 MSBuild 编译（非产品代码缺陷）

### 现象

在已有的 `build/`（VS 18 2026 生成器）上执行 `cmake --build build --config Debug` 时触发自动重配并失败：

```
CMake Error at CMakeLists.txt:35 (project):
  The CMAKE_CXX_COMPILER:
    C:/Program Files/Microsoft Visual Studio/18/Community/VC/Tools/MSVC/14.51.36231/bin/HostX64/x64/cl.exe
  is not a full path to an existing compiler tool.
```

确认 `VC/Tools/MSVC/` 下现存版本为 `14.52.37025`（`verify-env.ps1` 报 OK）。把 `-DCMAKE_CXX_COMPILER` 指向新路径后，重配在 TryCompile 阶段报另一种错误：

```
error MSB6001: ... System.ArgumentException ... System.Collections.Hashtable.Insert(Object key, Object nvalue, Boolean add)
... System.Diagnostics.ProcessStartInfo.get_EnvironmentVariables()
```

（中文系统输出为「已添加具有相同键的项」，并提到 `HTTP_PROXY` / `http_proxy`。）

### 根因

1. `build/CMakeCache.txt` 仍固定为旧工具集 `14.51.36231` 的 `cl.exe` 绝对路径；机器上 VS 已升级到 `14.52.37025`，缓存不自动跟随。
2. 工具宿主进程环境块中同时存在仅大小写不同的 `HTTP_PROXY` 与 `http_proxy`（`GetEnvironmentStringsW` 实测 5 个代理键）。MSBuild 的 `TrackedVCToolTask` 在构造子进程环境时使用 .NET Framework 的 `Hashtable`（区分大小写），插入重复键抛 `ArgumentException`，导致所有 CL.exe 调用失败。它只在真正重配触发 TryCompile 时暴露，与产品代码无关。

### 解决或规避

1. **不删除、不重建构建目录**，在已有 `build/` 上重跑 CMake 配置并更新缓存中的编译器路径（同时保留 `CMAKE_PREFIX_PATH=D:/Qt-debug` 与 `Release;Debug`）：

```
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 ^
  -DCMAKE_CONFIGURATION_TYPES="Release;Debug" ^
  -DCMAKE_PREFIX_PATH=D:/Qt-debug ^
  -DCMAKE_CXX_COMPILER="C:/Program Files/Microsoft Visual Studio/18/Community/VC/Tools/MSVC/14.52.37025/bin/Hostx64/x64/cl.exe"
```

2. 给子进程传入**清理掉代理键（或按键去重）后的环境块**再调用 CMake/MSBuild（本次用 Python `subprocess.run(..., env=...)` 去除 `http_proxy/https_proxy/all_proxy` 后执行，配置与构建均成功）。
3. 构建后仅出现历史依赖路径 `MSB8064` 警告（旧 include 路径不存在），不影响编译与链接；但需知增量依赖可能不完整。

### 影响与关联文档

- 关联：`docs/BUILD.md`（构建基线）、`docs/pitfalls/p3/P-021-stale-cmake-shadowing-path.md`（工具链遮蔽同类）、本轮 Debug 构建与 48/48 CTest。
- 教训：**环境升级后旧 build 缓存会锁死旧编译器路径**；遇到 `MSB6001 ... HTTP_PROXY` 时先检查原始环境块是否有大小写重复键，而不是怀疑代码或清理构建目录。
