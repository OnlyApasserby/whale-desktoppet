# WhalePet · 发布记录

> **本文件是发布相关内容的唯一台账**：版本号、产物名与路径、协议关联、待确认项。
> 打包/安装的**操作步骤与维护清单**见 [`packages.md`](packages.md)；构建目录归属与复用记录见 [`BUILD.md`](BUILD.md) §10；目录与命名规范见 [`README.md`](README.md) §二。

---

## 一、发布流程与命名规范

### 1.1 目录与产物命名（固定）

| 项 | 约定 | 本工程取值 |
|---|---|---|
| 打包构建目录 | **固定 `build/`，只复用**；**禁止新建、删除或切换构建目录** | `build/`（VS 多配置，`--config Release`；Release 产物落 `build/Release/`，含 PDB 供崩溃分析） |
| 免安装版目录 | `dist/<App>-<Version>-portable/` | `dist/WhalePet-0.4.1-portable/` |
| 免安装版压缩包 | `dist/<App>-<Version>-portable.zip` | `dist/WhalePet-0.4.1-portable.zip` |
| 安装版 | `dist/<App>-<Version>-setup.exe` | `dist/WhalePet-0.4.1-setup.exe` |
| 发布产物存放 | **只进 `dist/`**，其他位置不得存放发布产物 | — |
| 中间目录（非发布产物） | `build/Release/`（开发用 Release + PDB，落在构建目录内，不入库） | — |

### 1.2 脚本

| 脚本 | 作用 |
|---|---|
| `scripts/package-release.ps1` | **唯一发布驱动**：复用既有构建目录 → 暂存 `dist/<App>-<Version>-portable/` → `windeployqt` → 调试文件清理 / `engine/` 置空 / `plugins/` 清理 / 随包 `README.md`+`LICENSE` → 打 zip → 调 `makensis` 产出 `-setup.exe` |
| `scripts/installer.nsi` | NSIS 安装包定义：消费 `/DAPP_NAME` `/DAPP_VERSION` `/DAPP_VERSION4` `/DSRC_DIR` `/DOUT_FILE`（绝对路径）；保留完整性级别（UIPI 拖拽）、运行期写权限、64 位安装视图与卸载清理等既有修复（见 `packages.md`） |
| `scripts/init-workspace.ps1` | 工作区目录初始化（技能第 1～2 步）。本工作区已完成该步，**仅在新建工作区时使用** |
| `scripts/init-git-remote.ps1` | `git init` 与远程仓库确认流程 |

用法：

```powershell
# 必须在工作区根目录执行；build/ 必须已存在且已完成 Release 构建（脚本只复用，不新建）
powershell -ExecutionPolicy Bypass -File scripts/package-release.ps1 `
    -AppName WhalePet -Version 0.4.1
```

WhalePet 专属默认值（可用参数覆盖）：`-ExtraExe whalepet-mcp.exe`（MCP 桥接随包）、
`-PurgeDebugFiles`（清理 `*.pdb/*.ilk/*.exp/*.lib`）、`-EmptyFolders engine`（空目录随包）、
`-PurgeFolders plugins`（第三方插件绝不随包）、`-ShipFiles README.md,LICENSE`（MIT 要求随包携带声明）。
其余：`-QtRoot`、`-NsisExe`、`-NsiScript`、`-NsisInputCharset`、`-SkipZip`、`-SkipInstaller`。

> **历史脚本已退役**：旧 `scripts/make-package.ps1` 因**自行新建** `build-package/` 构建目录，
> 与「禁止新建构建目录」约束冲突，且与 `package-release.ps1` 职责重复，已删除；其 WhalePet 特有
> 后处理（mcp 随包、调试文件清理、`engine/` 置空、`plugins/` 清理、`README.md`/`LICENSE` 随包）
> 已全部迁入 `package-release.ps1` 并参数化。

### 1.3 发布脚本回归要求（**属于全量回归的一部分**）

> 完整清单与判定表见 [`TESTING.md`](TESTING.md) **§8**（含触发条件、11 项清单、发布级冒烟口径）。

- **何时必须跑**：改动过 `CMakeLists.txt` / `cmake/*` / `scripts/*` / 随包二进制 / 资源清单 / 版本号
  后，**同轮**的全量回归里必须包含打包回归；不得因为「没动脚本」而跳过。
- **顺序**：`build` 重新 configure → Release 构建 → `package-release.ps1`
  → 逐条核验清单 → 登记本文件 §三。
- **三条容易踩空的口径**（本轮实测确认）：
  1. 脚本退出码必须**显式打印 `$LASTEXITCODE`** 判定，不能用管道末端 cmdlet 当判据（`P-096`）；
  2. 发布产物 `platforms/` **只有 `qwindows.dll`**，不含 `qoffscreen.dll`，发布级冒烟只能用
     **干净 PATH + 真实平台 + 有界存活**，不能用 offscreen（`P-097`）；
  3. 安装包 `RequestExecutionLevel admin`，静默安装/卸载往返**需提权**，自动化会话无法完成时
     **登记为待人工验收，不得记作通过**（`P-098`）。

---

## 二、协议关联

| 项 | 结论 | 依据 |
|---|---|---|
| 本项目协议 | **MIT** | 根目录 `LICENSE`（`Copyright (c) 2026 OnlyApasserby`），与技能 `assets/LICENSE-MIT.txt` 模板一致 |
| 参考项目检测 | **未命中 Copyleft（GPL/AGPL/CC-BY/SPDX 均无）**，**无需调整为 GPL-3.0** | 检测范围 `references/**`，详见 [`../references/README.md`](../references/README.md) §三 |
| 参考项目 1：dsh-whale-musume | **MIT（已验证）** | `references/dsh-whale-musume/LICENSE`、`package.json` 均声明 MIT |
| 参考项目 2：DesktopPet | **声明 MIT 但仓库内未落盘授权文件（已验证）** | `references/DesktopPet/README.md:232` 链接指向不存在的 `LICENSE` |
| 处置 | DesktopPet 复用**收敛为「实现思路 / 架构参考」**，不复用其源码与美术资产；如需复用须先补齐授权 | 同上 |

**分发注意**：免安装版压缩包与安装包内**必须随包携带 `LICENSE`**（MIT 要求保留版权与许可声明）；
这一条已由 `package-release.ps1 -ShipFiles`（默认含 `README.md`、`LICENSE`）与 `installer.nsi` 的
`File /r` + 卸载 `Delete "$INSTDIR\LICENSE"` 对应关系共同保证。

---

## 三、已发布记录

| 版本 | 日期 | 产物 | 路径 | 命名是否符合 §1.1 | 备注 |
|---|---|---|---|---|---|
| **0.4.1** | **2026-12-22（鲸鱼娘的日记本 + 发布口径收口）** | 免安装版目录 | `dist/WhalePet-0.4.1-portable/`（42.86 MiB） | ✅ 符合 | `package-release.ps1 -AppName WhalePet -Version 0.4.1`（复用既有 `build`，Release 构建退出码 0）；核验：调试符号 **0 个**、`WhalePet.exe`（资源版本 **0.4.1**）+ `whalepet-mcp.exe` 齐备、**9 个运行库/插件目录齐备（含 `multimedia/`）**、`engine/` 为空、无 `plugins/`·`data/`·`stomach/`、`LICENSE` + `README.md`（0.4.1）随包、**语音资产守卫通过（目录与 zip 均零音频 / 无 voice 目录，语音仍为本地独立资产）**、**干净 PATH + 真实平台存活 12s 且生成 `data/whalepet.db` 与日志**（冒烟后已清理暂存目录的 `data/`/`stomach/`） |
| **0.4.1** | **2026-12-22（鲸鱼娘的日记本 + 发布口径收口）** | 免安装版压缩包 | `dist/WhalePet-0.4.1-portable.zip`（22.04 MiB，31 条目） | ✅ 符合 | 与暂存目录内容一致；含 `WhalePet.exe`、`whalepet-mcp.exe`、`Qt6Multimedia.dll`、`multimedia/windowsmediaplugin.dll`；**无音频 / 无 voice / 无 `data`·`stomach`·`plugins` / 无调试符号**；注：`Compress-Archive` 不写入空目录，zip 内无 `engine/`（解压后可手动创建或用游戏窗口指定引擎路径；免安装目录与安装版仍含空 `engine/`） |
| **0.4.1** | **2026-12-22（鲸鱼娘的日记本 + 发布口径收口）** | 安装包 | `dist/WhalePet-0.4.1-setup.exe`（17.17 MiB） | ✅ 符合 | `makensis 3.12 /V2 /INPUTCHARSET UTF8`（`/DAPP_VERSION4=0.4.1.0`）；`installer.nsi` 已补 `RMDir /r "$INSTDIR\multimedia"` 卸载对应、`File /r` 排除音频/voice 目录；**静默安装 → 静默卸载往返待人工验收**（需提权，见 §四.10） |
| 0.2.0 | 2026-10（历史） | 免安装版目录 | `dist/WhalePet/` | ❌ 不符合 | 由旧 `make-package.ps1` 产出 |
| 0.2.0 | 2026-10（历史） | 免安装版压缩包 | `dist/WhalePet.zip` | ❌ 不符合 | 同上 |
| 0.2.0 | 2026-10（历史） | 安装包 | `dist/WhalePet-Setup-0.2.0.exe` | ❌ 不符合 | 同上，NSIS 旧默认 `OutFile` |
| **0.2.0** | **2026-10-06** | 免安装版目录 | `dist/WhalePet-0.2.0-portable/`（36.9 MB） | ✅ 符合 | `package-release.ps1`（复用既有 `build-package`） |
| **0.2.0** | **2026-10-06** | 免安装版压缩包 | `dist/WhalePet-0.2.0-portable.zip`（17.4 MB） | ✅ 符合 | 同上；免安装版 offscreen 冒烟通过 |
| **0.2.0** | **2026-10-06** | 安装包 | `dist/WhalePet-0.2.0-setup.exe`（13.3 MB） | ✅ 符合 | `makensis`（`/INPUTCHARSET` 拆分修复，见 `P-086`） |
| **0.3.0** | 2026-10-09（开发中） | — | — | — | **功能移除**：外部游戏陪玩（EX1）整体移除，代码 / 测试 / 专题文档归档至 `dump/`（不入库）；陪玩管线（判定 / 状态机通道 / 编排）保留并已由 EX4 接入小游戏 |
| **0.3.0** | **2026-10-09** | 免安装版目录 | `dist/WhalePet-0.3.0-portable/`（36.6 MB） | ✅ 符合 | `package-release.ps1`（复用既有 `build-package`，`-DWHALEPET_PACKAGE=ON`）；核验：调试符号 0 个、`engine/` 为空、无 `plugins/`、`LICENSE`/`README.md` 随包、**干净 PATH 启动存活 12s** |
| **0.3.0** | **2026-10-09** | 免安装版压缩包 | `dist/WhalePet-0.3.0-portable.zip`（17.2 MB） | ✅ 符合 | 同上 |
| **0.3.0** | **2026-10-09** | 安装包 | `dist/WhalePet-0.3.0-setup.exe`（13.2 MB） | ✅ 符合 | `makensis /V2 /INPUTCHARSET UTF8`（`/DAPP_VERSION4=0.3.0.0`）；**静默安装 → 静默卸载往返待人工验收**（需提权，见 §四.6） |
| **0.3.0** | **2026-10-09（EX4 追加：接 Token 插件）** | 三产物同版本重出 | `dist/WhalePet-0.3.0-portable/`（36.6 MB）、`dist/WhalePet-0.3.0-portable.zip`（17.2 MB）、`dist/WhalePet-0.3.0-setup.exe`（13.2 MB） | ✅ 符合 | 因新增小游戏「接Token」（改动 `cmake/Libraries.cmake`、`cmake/Tests.cmake`、`assets/assets.qrc`、`project.qss`）触发的**发布脚本回归**：`build-package` 复用重配 + Release 构建后由 `package-release.ps1` 重出；`TESTING.md` §8.2 第 1～9 项逐条通过（脚本退出码 0 / 三产物齐备 / 命名合规 / 调试符号 0 个 / `WhalePet.exe`+`whalepet-mcp.exe` 齐备 / 5 个插件目录齐备 / `engine/` 为空且无 `plugins/`·`data/`·`stomach/` / `LICENSE`+`README.md` 随包 / **干净 PATH + 真实平台存活 12s**）；第 10 项同 §四.6 **待人工验收** |
| **0.3.0** | **2026-10-11（P10：构建目录收敛）** | 三产物同版本重出 | `dist/WhalePet-0.3.0-portable/`（37.8 MB）、`dist/WhalePet-0.3.0-portable.zip`（17.6 MB）、`dist/WhalePet-0.3.0-setup.exe`（13.5 MB） | ✅ 符合 | 构建目录**固定为 `build/`**（`build-package/`、`deploy-release/` 删除）后触发的**发布脚本回归**：`build` 重新 configure + `--config Release` 构建 → `package-release.ps1`（无 `-BuildDir`）重出；脚本第 1 步日志 `reusing existing build directory: build`、主程序定位 `build\Release\WhalePet.exe`；`TESTING.md` §8.2 第 1～9 项逐条通过（脚本退出码 0 / 三产物齐备 / 命名合规 / 调试符号 0 个 / `WhalePet.exe`+`whalepet-mcp.exe` 齐备 / 8 个插件目录齐备 / `engine/` 为空且无 `plugins/`·`data/`·`stomach/` / `LICENSE`+`README.md` 随包 / **干净 PATH + 真实平台存活 12s 并生成 `data/whalepet.db`**）；第 10 项同 §四.6 **待人工验收**；CTest Debug / Release 各 **35/35**；踩坑 `P-105` / `P-106` |
| **0.3.0** | **2026-10-11（EX8：工作台「学习」栏）** | 三产物同版本重出 | `dist/WhalePet-0.3.0-portable/`（38.1 MB）、`dist/WhalePet-0.3.0-portable.zip`（17.7 MB）、`dist/WhalePet-0.3.0-setup.exe`（13.5 MB） | ✅ 符合 | 新增**工作台「学习」栏**（`builtin.study` 的 `WorkbenchPage` 贡献点：手动导入干活条目 + 外部代码文本、拼接预览的 import 归位去重、清单持久化 `study_imported`；改动 `src/core/PythonImports.*`、`src/viewmodel/{StudyService.*, WorkService.*, builtin/**}`、`src/view/ui/{StudyPanel.*, StudyUiPlugin.*}`、`src/view/PetWindow.*`、`src/model/Settings*`、`cmake/*`、`tests/*`、`docs/*`）触发的**发布脚本回归**：`build` 直接复用（`reusing existing build directory: build`，Release 构建退出码 0）→ `package-release.ps1` 重出；`TESTING.md` §8.2 第 1～9 项逐条通过（脚本退出码 0 / 三产物齐备 / 命名合规 / 调试符号 0 个 / `WhalePet.exe`+`whalepet-mcp.exe` 齐备 / 8 个插件目录齐备 / `engine/` 为空且无 `plugins/`·`data/`·`stomach/` / `LICENSE`+`README.md` 随包 / **干净 PATH + 真实平台存活 12s 并生成 `data/whalepet.db`**；冒烟产生的 `data/`、`stomach/` 已清理，暂存目录与压缩包内容一致）；第 10 项同 §四.6 **待人工验收**；CTest Debug / Release 各 **38/38**；踩坑 `P-113` / `P-114` |
| **0.4.0** | **2026-10-20（EX12：优化收口）** | 免安装版目录 | `dist/WhalePet-0.4.0-portable/`（41.3 MB） | ✅ 符合 | `package-release.ps1`（复用既有 `build`，日志 `reusing existing build directory: build`）+ Release 构建；核验：调试符号 **0 个**、`WhalePet.exe` + `whalepet-mcp.exe` 齐备、8 个运行库目录齐备、`engine/` 为空、无 `plugins/`·`data/`·`stomach/`、`LICENSE` + `README.md` 随包、**干净 PATH + 真实平台存活 12s** 且生成 `data/whalepet.db` 与 `data/logs/whalepet-YYYYMMDD.log`（日志中文可读，含 BOM）；`WhalePet.exe` 资源版本 = **0.4.0** |
| **0.4.0** | **2026-10-20（EX12：优化收口）** | 免安装版压缩包 | `dist/WhalePet-0.4.0-portable.zip`（20.9 MB） | ✅ 符合 | 同上；暂存目录已清理冒烟产生的 `data/` / `stomach/`，压缩包与暂存目录一致 |
| **0.4.0** | **2026-10-20（EX12：优化收口）** | 安装包 | `dist/WhalePet-0.4.0-setup.exe`（16.7 MB） | ✅ 符合 | `makensis /V2 /INPUTCHARSET UTF8`（`/DAPP_VERSION4=0.4.0.0`）；**静默安装 → 静默卸载往返待人工验收**（需提权，见 §四.9） |
| **0.4.0** | **2026-11-14（EX14：语音播报 V2/V3 落地）** | 三产物同版本重出 | `dist/WhalePet-0.4.0-portable/`（41.8 MB）、`dist/WhalePet-0.4.0-portable.zip`（21.43 MB）、`dist/WhalePet-0.4.0-setup.exe`（17.12 MB） | ✅ 符合 | 新增**语音播报运行期**（`QT += Multimedia`、`core` 之外的 `viewmodel/{AudioKey,AudioRules,IVoiceSink,VoicePackLoader}`、`view/AudioService`、`PosePresenter` 点击去抖、4 个 `voice_*` 设置项）触发的**发布脚本回归**：`build` 复用 + Release 构建退出码 0 → `package-release.ps1 -AppName WhalePet -Version 0.4.0` 重出；`TESTING.md` §8.2 第 1～9 项逐条通过（脚本退出码 0 / 三产物齐备 / 命名合规 / 调试符号 **0 个** / **`Qt6Multimedia.dll` 1.04 MB + `windowsmediaplugin.dll` 已部署** / `engine/` 为空且无 `plugins/` / `LICENSE` 随包 / **干净 PATH + 真实平台存活 10s**）；第 10 项（安装包静默往返）**待人工验收**（需提权）；CTest Debug / Release 各 **46/46**；踩坑 `P-124` / `P-125` ｜ **2026-11-15 追加**：修复 `P-126`（`AudioService::ready()` 与 `play()` 互等导致语音 100% 静默）后三产物**同版本重出**，`WhalePet.exe` 时间戳 2026-11-15 14:31，CTest Release 仍 46/46，干净 PATH 存活 8 s，包内**无** `voice_probe.exe` |
| **0.3.0** | **2026-10-11（P10：工作能力插件）** | 三产物同版本重出 | `dist/WhalePet-0.3.0-portable/`（37.8 MB）、`dist/WhalePet-0.3.0-portable.zip`（17.6 MB）、`dist/WhalePet-0.3.0-setup.exe`（13.5 MB） | ✅ 符合 | 新增**工作台（工作能力插件）**并把戳一戳彩蛋迁移进该插件（改动 `src/core`、`src/viewmodel`、`src/view/ui`、`src/view/{PetWindow,SettingsDialog}`、`assets/{assets.qrc,lines/lines.txt,python/blocks/**}`、`cmake/*`、`tests/*`）触发的**发布脚本回归**：`build` 直接复用（`reusing existing build directory: build`）+ Release 构建 → `package-release.ps1` 重出；`TESTING.md` §8.2 第 1～9 项逐条通过（脚本退出码 0 / 三产物齐备 / 命名合规 / 调试符号 0 个 / `WhalePet.exe`+`whalepet-mcp.exe` 齐备 / 插件目录齐备 / `engine/` 为空且无 `plugins/`·`data/`·`stomach/` / `LICENSE`+`README.md` 随包 / **干净 PATH + 真实平台存活 12s 并生成 `data/whalepet.db`**）；第 10 项同 §四.6 **待人工验收**；CTest Debug / Release 各 **36/36**；踩坑 `P-107` / `P-108` / `P-109` |

---

## 四、待确认项

| # | 事项 | 状态 | 说明 |
|---|---|---|---|
| 1 | 按 §1.1 规范重出 0.2.0 三个产物（覆盖旧命名） | ✅ 已完成（2026-10-06） | 用户指示下执行：`cmake --build build-package --config Release` + `package-release.ps1 -Version 0.2.0 -BuildDir build-package`；三产物均按 §1.1 命名产出，免安装版 offscreen 冒烟通过；脚本两处缺陷见 `pitfalls/ex2/`（`P-085` / `P-086`） |
| 2 | 旧发布脚本 `make-package.ps1` 的去留 | ✅ 已决 | 已删除并替换为 `package-release.ps1`，WhalePet 特有后处理已迁入（§1.2） |
| 3 | `installer.nsi` 与技能 `/D` 契约对齐 | ✅ 已完成 | 已改为消费 `APP_NAME/APP_VERSION/APP_VERSION4/SRC_DIR/OUT_FILE`，并保留 UIPI 拖拽、卸载残留、64 位安装视图、运行期写权限等既有修复 |
| 4 | `VIProductVersion` 手工同步风险 | ✅ 已消除 | 4 段版本改由发布脚本按 `-Version` 补零推导（`/DAPP_VERSION4`） |
| 5 | DesktopPet 授权补齐后可扩大复用范围 | ⏳ 待用户确认 | 需用户向原作者确认 |
| 6 | 0.3.0 安装包**静默安装 → 静默卸载**往返验证 | ⏳ 待用户验收 | `installer.nsi` 为 `RequestExecutionLevel admin`，自动化会话无法静默提权（会弹 UAC）。已按 `TESTING.md` §8.2 第 10 项**如实登记为未完成**，不得记作通过。验证要点见 `packages.md` §四「安装 / 卸载对应表」。**2026-10-11 经 P10 构建目录收敛与 EX8 学习页两次重出的 0.3.0 安装包（13.5 MB）同样适用本项**，仍待人工验收 |
| 7 | ~~`references/src/`（WinEase 部分源码拷贝）的授权状态未知~~ | ✅ 已消除（2026-10-11） | 用户说明该参考为其**个人项目**，并指示**整目录移除** `references/src/`（148 个文件，已删；`references/` 现只剩 `DesktopPet/` 与 `dsh-whale-musume/`）。移除前只读核对：其中无取色器本体、未附授权声明；P11 的取色 / 放大镜为**独立实现、未复制其源码**。**不再构成待确认项**；本项目维持 `LICENSE` = **MIT**。记录见 `references/README.md` §三「移除记录」 |
| 8 | `WhalePet.exe` 自 P11 起静态导入 `Magnification.dll` | ⏳ 待用户知晓（非阻塞） | 系统库（Windows Vista+ 客户端均含），不随包分发、不产生卸载条目（`packages.md` §2 已登记）。极简版系统若缺该 DLL 属「不支持的目标系统」；`MagInitialize` 失败才是运行期降级路径（覆盖层写明「放大镜已降级」） |
| 9 | 0.4.0 安装包**静默安装 → 静默卸载**往返验证 | ⏳ 待用户验收 | 与 §四.6 同源：`installer.nsi` 为 `RequestExecutionLevel admin`，自动化会话无法完成（会弹 UAC）。判定要点见 `packages.md` §四「安装 / 卸载对应表」；**未通过前不得把 0.4.0 安装包记作已验证** |
| 10 | 0.4.1 安装包**静默安装 → 静默卸载**往返验证 | ⏳ 待用户验收 | 与 §四.6/§四.9 同源（UAC 提权无法自动化）；重点核对卸载后安装目录无 `multimedia/` 等残留与 `docs/packages.md` §四对应表；**未通过前不得把 0.4.1 安装包记作已验证** |

---

## 五、变更历史

| 日期 | 变更 | 说明 |
|---|---|---|
| 2026-10-05 | 建立本文件 | 目录改造（`packaging/` → `scripts/`、`referances/` → `references/`、`traps-*.md` → `pitfalls/`）的一部分，补上此前缺失的发布台账 |
| 2026-10-05 | 发布脚本换代 | `make-package.ps1` → `package-release.ps1`（复用既有构建目录 + §1.1 命名）；`installer.nsi` 改为 `/D` 契约并自动推导 4 段版本 |
| 2026-10-05 | 踩坑记录重组 | `docs/pitfalls/` 改为**按阶段分文件夹**（`p1/` … `p8/`、`ext0/`、`ex1/`，共 80 条），索引统一为 `docs/pitfalls/index.md` |
| 2026-10-06 | 首个规范发布（0.2.0）+ 发布脚本修复 | 按 §1.1 产出 portable / zip / setup 三产物（§三）；修复 `package-release.ps1` 两处缺陷：PS 5.1 `Start-Process -PassThru` 退出码不可读（`P-085`）、makensis `/INPUTCHARSET` 取值须为独立 token（`P-086`） |
| 2026-10-09 | 版本升至 0.3.0（EX3 移除外部游戏陪玩） | 移除 EX1 外部游戏陪玩：`src/gamestate`（31 文件）+ 6 个测试 + 4 份专题文档 + 桥接样例归档至 `dump/`（`.gitignore` 已忽略）；`IGameStateAdapter` 泛化为 `IGameCompanionSource`；移除菜单项与旧设置键（启动清理）；版本 0.2.0 → 0.3.0；详见 `docs/ARCHITECTURE.md` 附录 B |
| 2026-10-09 | **发布脚本可用性验证 + 全量回归口径固化** | 复用既有 `build-package`（`WHALEPET_PACKAGE=ON`）重出 0.3.0 三产物（§三），核验 `TESTING.md` §8.2 前 9 项**通过**、第 10 项（安装包静默往返）**需提权 → 待人工验收**（§四.6）。新增 `TESTING.md` §8「构建 / 发布脚本回归」、`README.md` §六.5 硬约束、`BUILD.md` §10 要点、`release.md` §1.3；踩坑 `P-097` / `P-098` |
| 2026-10-11 | **P10 立项（工作能力插件）+ 构建/部署目录收敛** | 按用户指示固定构建目录为 `build/`：`package-release.ps1` 取消 `-BuildDir`（硬固定 `build`，并修正 VS 多配置目录被误判为 Debug，`P-105`）；删除 `build-package/` 与 `deploy-release/`；CMake 产物落点收敛到 `build/Release/`（`WHALEPET_RELEASE_DIR` 取代 `WHALEPET_DEPLOY_DIR` / `WHALEPET_DIST_DIR` / `WHALEPET_PACKAGE`）；`.gitignore` 移除两条专属规则；原 `deploy-release/data/` 存档迁入 `build/Release/data/`；回归 CTest Debug / Release 各 **35/35** + 发布脚本回归（§三），踩坑 `P-105` / `P-106`。**同日用户确认 P10 范围与架构口径**：工作能力插件按「纯产出」立项（不引入 Python 解释器依赖）、新增「桌宠互动（菜单选项）」状态机通道（优先级仅低于深夜）并由其向工作插件暴露接口、旧 `code_egg_*` 设置键退役改用 `work.*`；阶段归档目录 `ex7/` → `p10/` |
| 2026-10-11 | **EX8 工作台「学习」栏交付** | 工作台页签新增「学习」（又一 `WorkbenchPage` 贡献点，`order = 5`；宿主与贡献点契约一行未改）：手动导入「干活」功能块条目 + 外部代码文本并只读阅读、拼接整脚本（新增 `core::hoistImports`：顶层 import 归位到注释头之后 + 去重，仅作用于学习页预览）、清单持久化到新键 `study_imported`（坏文本不静默清空）；新增 `test_study`（14 例），**Debug / Release CTest 各 38/38**；因改动 `cmake/*` 触发发布脚本回归重出 0.3.0 三产物（§三）；踩坑 `P-113` / `P-114`；详见 [`STUDY.md`](STUDY.md) |
| 2026-10-20 | **版本升至 0.4.0（EX12 优化收口）** | 版本 0.3.0 → **0.4.0**：`CMakeLists.txt` 的 `project(VERSION)` 为唯一真源，文档 / 脚本示例 / 测试门禁同步；可执行文件新增 `VERSIONINFO`（由 `project(VERSION)` 派生，资源管理器可直接查看版本）。功能面：poses 索引治理（`poses.json` + 生成器 + 审计 + A1~A9 门禁）、M9 预载命中率埋点、运行日志落盘 + `log_level` 设置项、数据层 schema v2（跳过重复建表 + 日记索引）、A2 隐藏即停表、A4 拖动位移合并；**M12 冷启动 517 ms 裁决为已知缺陷不修复**（根 `README.md`「已知缺陷」）。CTest Debug / Release 各 **43/43**；三产物按 §1.1 重出（§三）；踩坑 `P-118` / `P-119` / `P-120` / `P-121` |
| 2026-10-11 | **P10 工作能力插件交付** | 工作台（预制 Python 功能块 → 到点 / 手动产出脚本到用户指定目录）+ 状态机「桌宠互动（菜单选项）」通道（优先级**仅低于深夜**）+ 戳一戳彩蛋迁移（会话内**至多一次**，写进生成的脚本）；`service.easterEgg` 与 `EasterEggService` 整体退役、新增 `service.work`；旧设置键 `code_egg_*` 退役、新增 `work.*` 三键；新增 `test_python_blocks`，**Debug / Release CTest 各 36/36**；发布脚本回归重出 0.3.0 三产物（§三）；踩坑 `P-107` / `P-108` / `P-109`；详见 [`ROADMAP-P10.md`](ROADMAP-P10.md) 与 `ARCHITECTURE.md` 附录 D |
| 2026-10-09 | **接 Token 插件接入（EX4 追加）→ 发布脚本回归** | 新增小游戏「接Token」（`core::TokenCatch` + 视图 + 插件 + 注册一行 + `assets/lines/tokencatch.txt` + `#TokenCatchBoard` 样式），并作为「新增小游戏零改动陪玩」的**实战测试用例**（宿主 / 结算 / 成就 / 陪玩侧一行未改）；因改动 `cmake/*` 与资源清单触发发布脚本回归：`build-package` 复用重配 + Release 构建 → `package-release.ps1` 重出 0.3.0 三产物（§三），§8.2 第 1～9 项通过、第 10 项待人工验收；CTest Debug / Release 各 **34/34**；踩坑 `P-099` / `P-100` |
| 2026-12-22 | **版本升至 0.4.1（日记本 + 文档/打包口径收口）** | 版本 0.4.0 → **0.4.1**：新增「鲸鱼娘的日记本」（builtin `DiaryServicePlugin` + 外部 `KeyboardInputEmulator` v1.1.0 无界面 `--auto-plan`；v1.1.0 移除 PyQt6、恢复 MIT、仍为本地独立资产）；`whalepet-mcp` 版本改为由 `PROJECT_VERSION` 注入；打包脚本新增语音资产守卫、`installer.nsi` 补 `multimedia/` 卸载与音频排除；`__pycache__/` 与 `*.pyc` 不再跟踪；新增文档审计 [`CONSISTENCY-AUDIT.md`](CONSISTENCY-AUDIT.md)；三产物按 §1.1 重出（§三）；CTest Debug / Release 各 **48/48**；踩坑 `P-129`（构建环境）+ KIE `P4-002` |
