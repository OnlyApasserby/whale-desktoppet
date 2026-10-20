# P-121 用 `--version` 探测 GUI 程序会把桌宠真的跑起来，并锁住 exe（LNK1104）

| 字段 | 取值 |
|---|---|
| 阶段 | EX12 优化收口（发布构建） |
| 模块 | `build/Release/WhalePet.exe`（GUI 子系统）/ CMake 链接阶段 |
| 报错分层 | build |
| 严重度 | minor |
| 原始编号 | TRAP-EX12-004 |

## 1. 现象（可复现步骤）

1. 版本号升到 0.4.0 后想核验「代码内置版本号」，执行：

```powershell
& 'build/Release/WhalePet.exe' --version
```

命令**立即返回**（GUI 子系统无控制台、不打印任何东西），看起来像「不支持该参数」；
2. 随后改 `cmake/Executables.cmake`（给 .rc 加 `VERSIONINFO`）并重建 Release：

```
LINK : fatal error LNK1104: 无法打开文件"F:\develop\desktoppet\build\Release\WhalePet.exe"
```

3. `Get-Process WhalePet` 显示进程仍在运行（启动时间正是上一步），桌宠窗口也确实出现在屏幕上。

## 2. 原因分析

- `WhalePet.exe` 是 **WIN32 子系统**程序：`--version` 既没有解析逻辑，也不会打印，**但进程会正常启动并常驻**；
- PowerShell 的 `&` 只是「启动并等待控制台输出」，对 GUI 程序不等待退出，于是命令看起来「秒回」；
- 运行中的 exe 被 Windows 文件锁持有，链接器无法覆盖同名输出 → `LNK1104`；
- 同类陷阱：任何「用参数探测 GUI 程序行为」的尝试都不成立，GUI 程序只能看**资源版本信息**或运行后读日志。

## 3. 解决方案

1. 确认并停止自己启动的进程（`Stop-Process -Name WhalePet`），再重建；
2. 核验版本改用**文件资源**，不启动程序：

```powershell
(Get-Item build/Release/WhalePet.exe).VersionInfo | Select-Object FileVersion,ProductVersion
# FileVersion : 0.4.0
```

3. 顺带把 `VERSIONINFO` 写进 CMake 生成的 .rc（由 `project(VERSION)` 派生），
   让「版本可核验」不再依赖运行程序。

## 4. 预防措施

- **不要用命令行参数探测 GUI 程序**（`--version` / `--help`）；版本一律读 `VersionInfo` 或日志首行；
- 构建失败出现 `LNK1104 / 无法打开文件 <自己的 exe>` 时，**第一反应是查同名进程**，
  而不是去怀疑链接器、杀软或增量构建污染；
- 发布前的冒烟必须用「有界运行 + 主动 Stop-Process」的方式（`TESTING.md` §8.3），
  跑完立即确认进程已退出，再进入下一次构建 / 打包。
