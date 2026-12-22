# WhalePet · 参考项目归置说明

> 本目录（`references/`）存放**只读参考**的第三方项目资料。
> `.gitignore` 规则为 `/references/*` + `!/references/README.md`：
> **本文件是 `references/` 下唯一进入仓库的文件**，其余内容（含嵌套 git 仓库）一律不入库。

---

## 一、纪律

1. **只读**：参考项目用于「读思路、抄规则、对标资源」，**不得在其中修改任何文件**，也不得把它纳入本项目的构建（`CMakeLists.txt` 不得 `add_subdirectory` 到本目录）。
2. **不随包分发**：`references/` 不参与构建与打包，不进 `dist/`。
3. **不入库**：参考项目体积大且自带版本历史，本地保留即可；仓库只保留本说明文件。
   （历史上 `referances/DesktopPet`、`referances/dsh-whale-musume` 曾被 `git add` 成 gitlink 且无 `.gitmodules`，
   属于「半子模块」坏状态；已改为「本地目录 + 忽略」，避免 `git submodule` 报错。）
4. **不便归置的第三方源码**放根目录 `dummy/`（已忽略），不要再往 `references/` 里塞。

---

## 二、清单与复用边界

| 参考项目 | 本地路径 | 形态 | 复用什么 | 不复用什么 |
|---|---|---|---|---|
| DesktopPet | `references/DesktopPet/` | Qt/C++ 桌宠（Qt 6.9.1 + MinGW） | 透明置顶窗口 / 拖拽 / 右键菜单的实现思路；分层解耦思路 | 其构建系统、GIF 播放路线、RPG 玩法 |
| dsh-whale-musume | `references/dsh-whale-musume/` | Node/前端（注入式宿主插件） | 92 张立绘；状态机纯逻辑；养成/成就/任务/签到/日记规则；台词库与关键词感知 | DSH DOM 契约层、天气、余额、TTS、无障碍、主题适配、注入式设置 |
| assets-for-whale-desktoppet01 | `references/assets-for-whale-desktoppet01/` | **美术素材包（MIT）**：完整卧室背景 1 张 + 角色雪碧图 1536×2288（8 列 × 11 行，单格 192×208，73 个有效姿态，含 16 向视线）与 `manifest.json` 逐帧时长 | **EX11 房间**：背景裁掉底部 110px 生成水印后复制为 `assets/room/bedroom.webp`；图集复制为 `assets/room/jinglan-spritesheet.png`（只取 `idle` 行做逐帧待机） | 素材包内其余 9 张道具图（床 / 台灯 / 地毯等，均为无 alpha 的独立渲染图，无法分层合成）已在用户指示下删除；其生成水印、3D 渲染风格与本项目 2D 立绘的差异记录于 `docs/ROOM.md` §2 |
| Keyboard_Input_emulator | `references/Keyboard_Input_emulator/` | 个人项目（Python + tkinter + Win32 `SendInput`，v1.1.0 已移除 PyQt6） | **鲸鱼娘的日记本**：作为**外部独立工具进程**调用其 `launch.py --auto-plan` 无界面输入计划（不复制其源码、不随 WhalePet 打包）；v1.1.0 起为 **MIT**（底座 AutoTyper MIT） | 其 GUI 本体、PyQt6 历史宿主（仅在它自己的工作区维护） |
| dsh-pet-indesktop | `references/dsh-pet-indesktop/` | PySide6/Qt 桌宠（Python；106 段 640×360@24fps 透明 webm 动作 + 派生的 webp 帧序列） | **仅代码设计思路**（2026-10-21 用户裁决）：字节预算 LRU、不可见四档降频 + 滞回、`QLockFile` 单实例门、大图空闲释放（双触发 + 严格判据）、进程内内存自报；研判结论见 [`docs/NEXT-DIRECTIONS2.md`](../docs/NEXT-DIRECTIONS2.md) | **美术资源全部不引**：`assets/characters/**` 单独声明「CC BY-NC-SA 类、仅限个人非商业」且 OC 形象权属画师（`THIRD_PARTY_NOTICES.md:50-56`、`:337-338`），与本项目 MIT 冲突；其 ffmpeg 解码链、序列帧播放器、多实例共享解码亦不复用 |

---

## 三、开源协议检测结论

检测范围：`references/**`（关键词 `GPL` / `AGPL` / `GNU GENERAL PUBLIC` / `SPDX-License-Identifier` / `CC-BY` / `Copyleft`）。
**结论：未命中任何强著佐权（Copyleft）信号；本项目维持 `LICENSE` 的 MIT 授权，无需调整为 GPL-3.0。**

> **2026-12-22 复查（新增 `Keyboard_Input_emulator`）**：该参考项目曾因运行时依赖 PyQt6 而声明 `GPL-3.0-only`；
> 按其所有者（即本项目用户，个人项目、未发布）指示，已在 v1.1.0 中**彻底移除 PyQt6**（默认改回 tkinter 标准库界面）
> 并恢复 **MIT**（证据：`references/Keyboard_Input_emulator/LICENSE` 首行 `MIT License`、`pyproject.toml` `license = { text = "MIT" }`、`dependencies = []`）。
> 本项目仅以独立进程方式调用该工具，不复制其源码、不随包分发；协议维持 MIT。

**2026-10-21 复查（新增 `dsh-pet-indesktop`）**：其**代码**为 MIT（`LICENSE:1-3`，Copyright 2026 Merzlin），
但与 MIT 相容不等于素材可用 —— 其**角色美术**单独声明为「CC BY-NC-SA 类、仅限个人非商业」且 OC 形象权属画师
（`THIRD_PARTY_NOTICES.md:50-56`；派生 webp 沿用同限制 `:337-338`）。该声明虽非 Copyleft，但含
「非商业 + 相同方式共享」限制，**与本项目 MIT（可商用）冲突**，故按用户裁决**全部否决、零引入**，
只借鉴其代码设计思路（独立重写，不复制源码）。详见 [`docs/NEXT-DIRECTIONS2.md`](../docs/NEXT-DIRECTIONS2.md) §1.1。

| 参考项目 | 检测结果 | 证据（原文） |
|---|---|---|
| dsh-whale-musume | **MIT（已验证）** | `references/dsh-whale-musume/LICENSE:1` → `MIT License`；`:3` → `Copyright (c) 2026 Sutera-Diffusus`；`references/dsh-whale-musume/package.json:29` → `"license": "MIT",` |
| DesktopPet | **声明 MIT，但仓库内未落盘授权文件（已验证）** | `references/DesktopPet/README.md:232` → `本项目采用 [MIT License](LICENSE) 许可证。`；全目录 `LICENSE*` 检索**仅命中 dsh 的 1 个文件**，`references/DesktopPet/` 下不存在 `LICENSE` |

**风险与处置（DesktopPet）**：README 的链接指向不存在的 `LICENSE`，属「声明 MIT 但授权文本缺失」，
严格口径下不能据 README 一句话视为已授权。故本项目对 DesktopPet 的复用**收敛为「实现思路 / 架构参考」**，
不复用其源码与美术资产；若后续确需复用代码或资源，须先向原作者确认授权并补齐授权文本。

**移除记录（WinEase / 原 `references/src/`，2026-10-11）**：该拷贝是为 P11（屏幕取色）调研临时放入的
**部分源码拷贝**（只含上游 `src/` 子树，148 个文件），**已于同日按用户指示整目录移除**
（`references/src/` 当前不存在；**当时** `references/` 下只剩 `DesktopPet/` 与 `dsh-whale-musume/`，
后于 2026-10-20 加入 `assets-for-whale-desktoppet01/`、2026-10-21 加入 `dsh-pet-indesktop/`）。

- 移除前只读核对到的两点事实（供后续追溯）：**其中没有取色器本体**（只有 `ScreenCapture` /
  `Magnifier` / `OverlayWindow` / 钩子等底层件），且**未随附任何授权声明**；
- P11 的取色与放大镜是**按官方 API 语义独立实现**（`src/platform/Win32ScreenColorPicker.cpp`、
  `src/view/ui/ScreenColorPickerOverlay.cpp`），**未复制其源码**；
- 该参考来源属**用户本人的个人项目**，故不构成第三方协议待确认项 ——
  [`docs/release.md`](../docs/release.md) 待确认项 #7 已随之消除；本项目维持 `LICENSE` = **MIT**。

---

## 四、关联文档

- 设计与复用边界：`docs/README.md` §四「参考项目与复用边界」
- 资产来源：`docs/PRESENTATION.md`、`docs/POSE-ASSETS.md`
- 协议与发布流程：`docs/packages.md`
