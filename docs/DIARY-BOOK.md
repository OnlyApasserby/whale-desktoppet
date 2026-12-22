# 鲸鱼娘的日记本（DIARY-BOOK）

> 阶段：2026-12-22 新功能试点。**实现形态：builtin 插件（`DiaryServicePlugin`）+ 外部独立工具进程（`Keyboard_Input_emulator`）**。
> 规则（零 Qt）：`src/core/DiaryScript.*`；语料加载：`src/viewmodel/DiaryCorpus.*`；编排：`src/viewmodel/DiaryService.*`；
> 内置插件：`src/viewmodel/builtin/DiaryServicePlugin.*`；平台探针：`src/platform/WindowProbe.*`；
> 语料：`assets/corpus/builtin-diary.json`；外部工具：`references/Keyboard_Input_emulator`（v1.1.0，MIT）。

## 1. 已确认的需求口径（用户，2026-12-22）

1. 新增一个可选开关「鲸鱼娘的日记本」，默认**关**。
2. 开启后触发写日记事件：打开系统**记事本**，由外部 `KeyboardInputEmulator` 输入；
   输入过程中按「**打出心里话 → 停顿 → 打括号（默认 `（划掉）`） → 继续嘴硬正文**」演出。
3. 最终日记落盘到 `<数据目录>/diary/`；记事本完成后关闭，并**触发一次聊天**（预设对话面板，等价于「我想问鲸鱼娘…」的强制入口）。
4. **每日只触发一次**；当用户**空闲达到 100 秒**时必定触发一次（开启且今日未触发的前提下）。
5. 允许改造 `Keyboard_Input_emulator`，要求**完全不使用 PyQt6**（v1.1.0 已移除 PyQt6，回到 tkinter 标准库界面并恢复 MIT 许可）。
6. 先采用「**builtin 插件 + 外部独立工具进程**」进行试点，不作为外部进程插件/DLL 插件开发。

## 2. 架构与边界

```
PetWindow.applySettings(data)
  → applyDiarySettings(): DiaryService.setEmulatorPath()/setEnabled()
DiaryService（QTimer 1s）
  → 触发判定：enabled && 今日未触发 && 空闲 >= 100s && 宿主门槛 diaryCanTrigger() && 外部工具存在
  → 创建 <数据目录>/diary/<yyyy-MM-dd>.txt → 记录 meta `diary.last_day`
  → QProcess::startDetached("notepad.exe", [path]) → 轮询并置前记事本窗口
  → QProcess 启动 KeyboardInputEmulator（CREATE_NO_WINDOW）：
       launch.py --auto-plan <plan.json> --result <result.json> --parent-pid <WhalePet pid>
  → 轮询前台窗口（必须仍是该记事本窗口）+ 输入超时
  → 成功：核对/兜底落盘正文 → WM_CLOSE 关闭记事本 → 发 diaryCompleted
  → PetWindow：300ms 后调用 askDialogueNow() 触发一次预设对话聊天
```

- **为什么不是外部进程插件 / DLL 插件**：外部进程插件层只注册 MCP tool，宿主无主动调用/定时触发/设置与界面贡献通道；
  DLL 层无独立 SDK/稳定 ABI，且设置项仍属宿主。本功能与宿主设置、空闲检测、记事本窗口/焦点安全性强耦合，
  因此沿用 P9-A 的 builtin 服务插件范式；真正的外部部分保持为**独立进程工具**（`--auto-plan`），天然进程隔离。
- 宿主门槛 `PetWindow::diaryCanTrigger()`：桌宠可见、设置面板未打开、问答面板未打开、工作台会话不进行中、无可见小游戏窗口。
  （空闲判定不依赖 `work_aware_enabled`；日记输入期间 `dialogueCanAsk()` 返回 false，阻止其它主动打扰。）
- 不新增/不修改状态机通道；日记写完后由既有预设对话链路弹出「主人的问题」。

## 3. 设置项

| 键 | 默认 | 说明 |
|---|---|---|
| `diary_enabled` | **关** | 开关；`SettingsDialog`「外观与互动 → 陪伴表现」组 |
| `diary_emulator_path` | 空 | 外部输入工具路径（`.exe` 或 `launch.py`）；空 = 自动查找 `<数据目录>/tools/`、`<应用目录>/tools/` 下的 `KeyboardInputEmulator(.exe)` |

## 4. 日记语料（`assets/corpus/builtin-diary.json`）

- 沿用 `whalepet-corpus` 文件头（`format=whalepet-corpus`、`version=1`），条目 `type:"diary"`，由独立的 `DiaryCorpusLoader` 解析（不影响气泡语料）。
- 每条包含 `id` 与 `ops`；操作与 `--auto-plan` 对齐：`text` / `pause(ms)` / `backspace(count)` / `enter` / `save`。
- 内置 10 条，每条均包含：正文铺垫 → **心里话** → `pause`（900–1500ms）→ **（划掉）** → 嘴硬正文；
  单条约 60–90 字，预计 30–60 秒内完成。
- 最终正文由 `core::diaryFinalText()` 推算（text 拼接、enter 换行、backspace 删除末尾）；`pause`/`save` 不影响正文。

## 5. 每日一次与中止语义

- `meta.diary.last_day` 记录最近触发日（`yyyy-MM-dd`）；**外部工具缺失/路径无效属于启动前失败，不消耗当日次数**（10 分钟退避后重试）。
- 成功启动记事本后即记为今日已触发；无论完成/中止，当日不再触发。
- 中止条件：等待记事本窗口超时（10s）→ 关闭已找到的窗口并删除空文件；输入中前台窗口切换 / 记事本被关闭 / 超过估算耗时 ×2 + 10s /
  KIE 自身检测到真实用户输入或父进程退出（exit 10/11/12/13）。中止时终止 KIE 进程并保留已输入的半截草稿与记事本窗口（不强行关闭，避免触发保存确认）。
- 完成收尾：等待 Ctrl+S 刷盘（最多 1.5s）并核对文件内容；若 KIE 保存未生效，宿主用 `QSaveFile`（失败则直接写）兜底写入最终正文；
  再 `WM_CLOSE` 关闭记事本（最多等待 1.5s，未关闭仅告警）。运行期临时文件 `.run-plan.json` / `.run-result.json` 清理。

## 6. 外部工具协议（KeyboardInputEmulator v1.1.0）

- 入口：`launch.py --auto-plan <plan> --result <result> [--config <cfg>] [--parent-pid <pid>] [--dry-run]`；**不导入 tkinter/任何 GUI 库**。
- 计划：`version=1`，`target {process,title_contains}`、`target_wait_ms`、`pacing`、`ops`；宿主的计划固定 `target.process=notepad.exe`、
  `title_contains=<日记文件名>`，追加 `save`（Ctrl+S）。
- 守卫（KIE 内）：等待并校验前台目标；逐字/逐动作前校验前台窗口签名（HWND/PID）；低级键盘/鼠标钩子只对**非注入**事件置位
  （`LLKHF_INJECTED` / `LLMHF_INJECTED` 忽略）；`--parent-pid` 监控父进程存活。
- 退出码：0 完成；2 配置/计划错误；10 焦点丢失；11 真实用户输入；12 父进程退出；13 等待目标窗口超时；结果 JSON 同文件。
- 许可：KIE v1.1.0 移除 PyQt6 后为 **MIT**（底座 AutoTyper 仍为 MIT）；WhalePet 默认**不随包分发**该工具，由用户在设置中指定路径。

## 7. 测试与人工验收

- 自动化：
  - `test_diary`（剧本校验/最终正文推算/每日触发规则/语料解析与内置 10 条结构/设置键往返/工具缺失不消耗当日次数）；
  - `test_service_plugins`（7 个 builtin 服务 + `service.diary` 只读状态）；
  - KIE 侧 `unittest` **70 项通过**，其中 `test_auto_plan` 覆盖解析/执行/焦点丢失/真实输入/父进程退出/CLI dry-run；
  - WhalePet Debug / Release 构建退出码 0，CTest 各 **48/48 通过**（2026-12-22）。
- **已完成的真实桌面受控验证（2026-12-22）**：
  - 打包版 `KeyboardInputEmulator-1.1.0-portable/KeyboardInputEmulator.exe`（console=False）`--smoke`、`--self-test`、`--auto-plan --dry-run` 退出码均为 0；
  - 对临时 Tk 文本窗口执行 `--auto-plan`（target = python.exe + 唯一标题，含 pause）：退出码 0，`result.status=completed`，窗口内容与「今天主人出门了。其实有点想主人（划掉）才没有呢。」逐字一致（24 字符）；
  - 对真实 `notepad.exe` 执行 `--auto-plan`（target = notepad.exe + 文件名；ops 含 text/pause/text/save）：窗口标题实测为 `diary-e2e-notepad.txt - Notepad`，退出码 0，Ctrl+S 保存后的文件内容与「鲸鱼娘测试日记（划掉）才没有呢。」逐字一致，`WM_CLOSE` 正常关闭记事本；
  - 期间发现并修复 `auto_plan.py` 真实模式漏传前台探针的缺陷（见 KIE `docs/pitfalls/P4-分段与交付/P4-002-auto-plan-foreground-probe-missing.md`），重新打包后上述验证通过。
- **待人工验收（需要真实桌面 + WhalePet UI）**：
  1. 设置开启并确认工具路径 → 无操作等待 100 秒 → 记事本打开、置前、打字（心里话→停顿→（划掉）→嘴硬正文）→ 自动保存并关闭 → 弹出「主人的问题」聊天面板；
  2. 同日再次空闲不再触发；次日重新触发一次；
  3. 输入中切换前台/按键/关闭记事本 → 立即停止输入；
  4. Windows 11 记事本多标签/已有记事本窗口、UAC 提权场景、空闲 100 秒边界与「必定触发」的完整服务链路（服务与宿主 UI 的自动测试仅覆盖无外部工具/无桌面部分）。
