# L11 · 打包与发布：windeployqt / NSIS / 发布台账

> 阶段定位：写完只是三分之一——本项目对发布有完整工程化要求：固定构建目录、
> 三产物命名、无调试符号、空 `engine/` 目录、干净 PATH 冒烟、发布台账。
> 本阶段读透 `scripts/`，跑通一次完整发布。

## 阶段目标

- 理解 `windeployqt` 补齐 Qt 运行库的原理与边界；
- 能跑通 `scripts/package-release.ps1` 产出三产物（免安装目录 / zip / NSIS 安装包）；
- 掌握发布门禁 §8.2 的 11 项清单与「干净 PATH 冒烟」做法；
- 理解发布台账（`docs/release.md`）为何是唯一真源。

## 先修

- L1（构建体系）；
- 建议先完成一次 Release 构建。

## 对应源码（本阶段教材）

| 文件 | 学什么 |
|---|---|
| `scripts/package-release.ps1` | 发布脚本全流程：校验并**复用固定构建目录 `build/`**（绝不新建/清理/切换）→ 暂存 exe（含 `whalepet-mcp.exe`）→ `windeployqt` 补库 → 清除调试符号（`*.pdb` / `*.ilk` / `*.exp` / `*.lib`）→ 清空并重建**空的** `engine/`、清掉 `plugins/` 残留 → 复制 `README.md` / `LICENSE` → 打 zip → `makensis /INPUTCHARSET UTF8` 生成安装包 |
| `scripts/installer.nsi` | NSIS 安装向导：开始菜单 / 桌面快捷方式、`engine/` 目录创建与写权限、卸载与用户数据清理 |
| `cmake/OutputLayout.cmake` | Release 产物落 `build/Release/`（含 PDB 供崩溃分析）——构建产物 ≠ 发布产物 |
| [`../release.md`](../release.md) | **发布记录唯一台账**：版本号、产物名与路径、待确认项 |
| [`../packages.md`](../packages.md) | 安装/卸载「三处对应表」、运行期写权限（`stomach/`）、功能更新时的同步维护清单 |
| [`../TESTING.md`](../TESTING.md) §8.2 | 发布门禁 11 项清单（含干净 PATH 启动存活、安装包静默往返） |

## 知识点清单

| 知识点 | 项目中的实例 | 掌握标准 |
|---|---|---|
| `windeployqt` | 脚本第 3 步：补齐 Qt 运行库与插件（WebP / SQLite 驱动） | 知道它「按依赖图拷贝」而非全量拷贝 |
| 调试符号边界 | `build/Release/` 保留 PDB；暂存阶段清除 `*.pdb` 等 | 能解释「为什么崩溃分析与发布产物要分开」 |
| 空目录语义 | 发布包内 `engine/` 为空（用户自备 UCI 引擎落点）、`plugins/` 清空（保护用户自装插件） | 理解「打包机残留不外泄」 |
| NSIS 安装包 | `installer.nsi` + `APP_VERSION4` 由脚本按版本补零推导 | 知道安装/卸载如何对应用户数据取舍 |
| 干净 PATH 冒烟 | 发布级冒烟不用 offscreen，走「真实平台 + 有界存活」 | 能说出「依赖系统 PATH 上的 Qt dll」这种隐性故障 |
| 脚本工程纪律 | 纯 ASCII（PowerShell 5.1 无 BOM UTF-8 按 ANSI 解析）、退出码显式判定（不用管道末端判据，`P-096`） | 理解 Windows 脚本的两个经典坑 |
| 发布台账 | `docs/release.md` 登记版本与产物；安装包静默往返提权需人工验收时**登记为待验收** | 记住「未过门禁不得宣称发布通过」 |

## 实践任务

### 任务 1 · 读：走一遍脚本流程

通读 `scripts/package-release.ps1`，按执行顺序列出 10 个步骤，标出每步的输入、输出与失败处理。

**验收**：能回答「为什么脚本拒绝在 Debug 构建目录上跑（VS 多配置除外）」以及
「`-Version`、`-QtRoot`、`-ExtraExe`、`-SkipZip` 各控制什么」。

### 任务 2 · 跑：产出一次发布

前置：`build/` 已完成 Release 构建。执行：

```powershell
powershell -ExecutionPolicy Bypass -File scripts/package-release.ps1 -AppName WhalePet -Version 0.3.0
```

**验收**：`dist/` 下三产物齐备且命名合规（`WhalePet-0.3.0-portable/`、`.zip`、`-setup.exe`）；
抽查：无 `*.pdb`、`engine/` 为空、无 `plugins/`、`LICENSE` 随包。

### 任务 3 · 验：干净 PATH 冒烟

在一个不含 Qt 的干净环境启动免安装版 exe（例如临时 PATH 或干净命令行），
确认进程存活、立绘显示、右键菜单可用。

**验收**：能说出如果漏拷某个 Qt 插件（如 WebP）会在哪里暴露（立绘不显示而非启动失败）。

## 自检问题

1. `build/Release/` 里的 exe 和 `dist/WhalePet-0.3.0-portable/` 里的 exe 差在哪？
2. 发布包里为什么有一个**空的** `engine/` 目录？用户往里放什么？
3. 为什么发布脚本必须纯 ASCII？NSIS 脚本又为什么要 UTF-8 + `/INPUTCHARSET UTF8`？
4. 「干净 PATH 冒烟」排查的是什么类故障？为什么发布产物不含 `qoffscreen.dll`？
5. 安装包的「静默安装/卸载往返」为什么常常只能登记为待人工验收？

## 延伸阅读

- [`../packages.md`](../packages.md)（打包与分发权威）
- [`../release.md`](../release.md)（发布台账）
- [`../TESTING.md`](../TESTING.md) §8.2（11 项门禁清单）
- [`../README.md`](../README.md) §六.5（全量回归 = CTest + 发布脚本回归，同轮完成）
- `docs/pitfalls/p10/`（构建/部署目录收敛的真实踩坑：`P-105` / `P-106`）
