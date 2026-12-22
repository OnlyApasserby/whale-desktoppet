# 测试策略（TESTING）

> 不沿用参考项目的测试体系（GTest / node:test）；**自行编写测试用例**，基于 **Qt6::Test**。面向个人使用，聚焦核心逻辑正确性。

## 1. 原则

- **只测核心逻辑**（`core/` + `model/`），UI 交互以最小冒烟为主。
- 所有测试命令**必须带超时**（禁止裸跑）：`ctest ... --timeout 120`，并在 CMake 中固化 `TIMEOUT`。
- 无显示环境用 `QT_QPA_PLATFORM=offscreen`；仍不可用则 `SKIP_RETURN_CODE 77` 并写明原因。
- 禁止以删除断言 / 注释用例 / 放宽比较 / 吞异常的方式让结果「变绿」。
- **全量回归必须包含构建 / 发布脚本回归**（见 §8）：改动过 `CMakeLists.txt` / `cmake/*` /
  `scripts/*` / 资源清单 / 新增随包二进制后，除 CTest 外**必须**重跑 `scripts/package-release.ps1`
  并逐条核验 §8.2 清单；**不得**因为「只改了代码、没动脚本」就跳过——脚本同样可能被间接改坏。

## 2. 测试对象与用例

| 模块 | 用例要点 |
|---|---|
| `PetStateMachine` | 各事件转移；`AFK`/`SUCCESS`/`CURIOUS` 窗口超时回落；**主动说话**节流（≥6s）与**用户交互不节流**；表现批次序号（同一缓存态重放不改号、新事件递增、回落归零）；深夜静默；不打断规则；**静息态节日换装**（`core::FestivalRules` 的 5 个节日日期与换装让位规则，见 `STATE-MACHINE.md` §5.1）。随机源用**固定序列 RNG**保证可复现 |
| `workStateIsBusy`（工作 / 未工作分类） | 与参考 `BUSY_STATES` 对齐的两分法：`Reading`/`Coding`/`VibeCoding`/`Debugging`/`Meeting` 为忙，`Unknown`/`Idle`/`Browsing`/`Game`/`Afk` 为未工作；`WorkState::Idle` 立绘对齐 `idle-cute` |
| `GrowthService` | 经验/升级曲线；心情/饱食边界（0/100 夹取）；饱食随时间衰减；连续签到跨天判定 |
| `AchievementService` | 39 项判定条件；重复解锁幂等；解锁写日记 |
| `QuestService` | 每日 3 槽刷新（跨 `day_key`）；领取幂等；进度累加 |
| `SigninService` | 周签到格；1/3/7 里程碑奖励 |
| `ChatService` | 场景选词；最近 N 条去重；关键词→`meme-*` 映射；开关关闭时不触发 |
| `Database` | 建表/迁移；单例读写；事务回滚；安装目录不可写时的降级路径 |
| `LineTable` | 台词文件解析；缺失文件降级（空表 + 日志） |
| `ChessGame`（国际象棋） | FEN 往返；合法着法（含王车易位 / 吃过路兵 / 兵升变）；将军 / 将死 / 逼和 / 和棋；UCI 着法串互转；非法着法拒绝；结算折算与难度表 |
| `CapabilityRegistry` / `PluginRegistry`（P7） | 插件注册（空 id / 重复 id）、能力冲突仲裁（Builtin > Dll > Process）、同步失败与异步受理的**契约区分**、生命周期容错、内置层装载器、小游戏兼容适配 |
| `WorkStateRules`（P7） | 应用类别归一化、各工作状态判据、Coding vs Vibe Coding、置信度阈值、最短驻留滞回、无数据立即降级；P7.1 追加：真实输入画像回归、会话暂停（锁屏 / 屏保）优先于「无数据」|
| 感知层（P7） | 空实现恒「无数据」、组合观察者的类别/切换/停留/滚动窗口、采集失败不伪造数据 |
| 真实 Win32 感知（P7.1） | 宽字符→UTF-8 / 路径取进程名；三个采样器（前台 / 输入 / 系统状态）在注入替身读数下的填值、失败不伪造、差分降级每次至多计 1；注入替身**绝不安装系统钩子**；锁屏 + 读不到前台窗口 → `afk` |
| `JsonRpcDispatcher` / 三通道（P7） | JSON-RPC 2.0 校验与错误码、能力别名路由、门控与回环绑定、MCP 方法映射、三通道（HTTP 回环 / stdio / 命名管道）结果一致 |
| 命名管道 + MCP 桥接（P7.2） | 命名管道承载**完整 MCP 会话**（`initialize` / `tools/list` / `tools/call`）、token 门控（`-32003`）、**总开关同时启停 HTTP 与管道**、**真实桥接进程 `whalepet-mcp.exe` 端到端**（stdio ↔ 管道 + `Content-Length` 分帧 + `--token` 注入） |
| DLL 插件装载（P7.3） | 真实 DLL 装载与能力注册（`origin = Dll`）、`apiVersion` 协商（不兼容被跳过且不影响其它插件）、失败降级、缺失目录 / 非插件文件 / IID 不匹配不报错 |
| `MiniGameService`（小游戏结算） | 档位奖励数值；每日 3 局上限；按「游戏 + 难度」分桶的个人最快与跨天清零；落库往返；旧版纪录键迁移 |
| ACP 显式信号（P7.5） | `AcpSignalSource` 增量读取（顺序 / 非法行忽略 / 未换行尾部 / 截断重置）；`AcpAgentBridge` 会话幂等与事件落盘；`AcpSignalRules` kind 映射与 `payload` 显式覆盖；`AcpSignalService` 轮询广播；显式信号覆盖推断且窗口过期回落 |
| 外部进程插件 / MCP Client（P7.4 / P9-B） | `ProcessServerSpec` 配置校验；`McpStdioClient` 分帧收发与请求应答配对；`McpPluginSession` 握手 / `tools/list` 发现 / `tools/call` 异步转发；调用超时与子进程崩溃隔离；**P9-B**：`ProcessPluginConfig` 纯逻辑解析（合法数组 / 非数组 / 非对象条目）与会话状态只读快照 `sessionStates()` |
| 宿主服务注册化（P9-A / P10） | 无 UI 服务（养成 / 胃袋 / 对话 / **工作台（P10 取代已退役的彩蛋插件）** / 回收站 / 随机闪现）以 builtin 插件注册进能力总线；各暴露 1 个只读状态能力（`service.*`，id 与 `builtinServiceCapabilityIds()` 一致）；服务未启动时返回 `-32002`（不伪造数据）；`startAll` 回填服务句柄；缺 `PetController` 时对话插件优雅降级 |
| ACP 事件映射与客户端（P7.6） | `AcpEventMapper` 以**真实 dsh 报文夹具**驱动（`session/update` → `CoreSignal`，工具按 `title` 细分，未知变体忽略）；`AcpClient` 端到端（握手 / 会话方法 / 权限自动应答 / 崩溃隔离） |

> **已落地的测试目标**（截至 **2026-12-22 共 48 个**，均在 CTest 注册、带 `TIMEOUT`；`test_win32_observer` 与 `test_dll_plugin` 仅在 `WIN32` 下注册）：
>
> | 目标 | 文件 | 对应上面哪一行 |
> |---|---|---|
> | `test_smoke` | `tests/test_smoke.cpp` | 冒烟 + 表现层去重 + `PetWindow`/`PoseView` + 小游戏界面回归（扫雷棋盘尺寸 / 找小猫按键与场景 / 国际象棋棋盘点击与拖动交互 / **接 Token 网格尺寸守卫 + 真实视图经 EX4 通用聚合读取陪玩快照**）+ **EX7 菜单结构守卫（右键菜单不含任何已迁入设置面板的开关项，动作入口保留）** |
> | `test_state_machine` | `tests/test_state_machine.cpp` | `PetStateMachine`（含静息态节日换装：5 个节日日期 / 静息两档换装 / 工作·深夜·挂机·互动让位 / 非节日零回归；**2026-11-14 新增 6 例锁定庆祝类表现的延迟通道**：不覆盖交互姿态 / 3s 门槛独立生效 / 批量解锁合并 / 队列顺序接续 / 拖拽阻塞兑现 / 全成就同走延迟） |
> | `test_line_table` | `tests/test_line_table.cpp` | `LineTable`（多文件加载 + 状态机场景覆盖） |
> | `test_database` | `tests/test_database.cpp` | `Database`（建表 / 迁移幂等 / 单例往返 / 事务回滚 / 目录三级降级） |
> | `test_growth` | `tests/test_growth.cpp` | `GrowthService` + `core/GrowthRules`（升级曲线 / 增量表 / 夹取 / 饱食衰减 / 跨天签到 / 升级信号 / 持久化） |
> | `test_content` | `tests/test_content.cpp` | `AchievementService`/`QuestService`/`SigninService` + `DiaryRepo`（39 项判定 / 3 槽抽签 / 周签到里程碑 / 日记上限） |
> | `test_chat` | `tests/test_chat.cpp` | `ChatService` + `core/ChatRules`（分时问候 / 深夜静默 / 心情分层 / 羁绊跨档 / 21 项关键词映射与开关 / 节流与序号 / 真实语料覆盖与立绘存在性） |
> | `test_hotword` | `tests/test_hotword.cpp` | 自定义热词优先匹配 / 归一化去重 / 热词表 CRUD / 显式录入不受开关门控 |
> | `test_settings` | `tests/test_settings.cpp` | 设置项「生效」：`night_quiet`（`PetStateMachine`）/ `pose_size` 与 `particles_enabled`、`drag_inertia`（`PoseView`）/ `bubble_enabled`（`SpeechBubble`） |
> | `test_minesweeper` | `tests/test_minesweeper.cpp` | 扫雷纯逻辑 `core::Minesweeper`（预设与自定义校验 / 首点安全布雷 / 连通区展开 / 翻格与插旗 / 胜负与全对插旗 / 峰值连翻 / 档位判定 / 随机源确定性） |
> | `test_minigame` | `tests/test_minigame.cpp` | 小游戏通用结算 `MiniGameService`（档位奖励数值 / 每日 3 局上限 / 按「游戏 + 难度」分桶的个人最快与跨天清零 / 落库往返 / 旧版纪录键迁移） |
> | `test_kitten` | `tests/test_kitten.cpp` | 找小猫纯逻辑 `core::RfkWorld`（物体表解析与非法行跳过 / 地图解析与错误 / 移动与撞墙 / 物体一次性消费 / 场景切换 / 通关与结算快照 / 主动结束 / 通用结算折算 / 难度表）+ 随包地图可达性与物件台词覆盖校验 |
> | `test_chess` | `tests/test_chess.cpp` | 国际象棋纯逻辑 `core::ChessGame`（FEN 往返 / 初始合法着法 / UCI 着法串 / 双步与吃过路兵 / 王车易位与路径被攻击的拒绝 / 兵升变四选一 / 将军·将死·逼和·和棋 / 非法着法拒绝 / 结算折算与难度表） |
> | `test_tokencatch`（EX4 追加：接 Token） | `tests/test_tokencatch.cpp` | 接 Token 纯逻辑 `core::TokenCatch`（预设与常量 / 新局与「首次输入才开局」/ 生成节奏与列冲突避让 / 逐行下落与接取 / 漏接清零连击 / 漏接白饭无害 / 接白饭立即结束与 `danger` 危险态 / 达成目标通关与 `perfect` / 时限三档判定 Win·Draw·Lose / 接取区移动夹取 / 落物不重叠且不落在接取行 / 结算折算 + 句柄级不变量：返回 `MiniGameResult` 经 `gameGrade` 判档）+ 随包 JSON 语料的 `tokencatch.*` 场景覆盖与结束立绘 `daily-picnic` 在 `core::kPoses` 中的登记校验 |
> | `test_room`（**EX11 房间**） | `tests/test_room.cpp` | 舞台几何 `core::RoomStage`（纵深夹取 / 远近视差左右界 / 夹取结果恒在可行走梯形内 / 角色矩形底边贴脚底且保持单格宽高比 / 高度随纵深递增）+ 逐帧动画 `core::SpriteClip`（帧时长边界与循环 / 零时长容错 / 起始列偏移）+ **真实窗口拖拽守卫**（`setFeetNormalized` 越界被夹、鼠标拖到屏幕角落后脚底仍合法且矩形不跑出窗口） |
> | `test_plugin_registry`（P7） | `tests/test_plugin_registry.cpp` | 插件注册与能力收集 / id 冲突与优先级仲裁 / 调用路由与错误码 / 异步能力取走回调的契约 / 装载器容错 / `minigame.*` 兼容适配（内置小游戏数 4、含 `minigame.tokencatch`） |
> | `test_platform_skeleton`（P7） | `tests/test_platform_skeleton.cpp` | 空实现恒「无数据」/ 组合观察者的类别·切换·停留·滚动窗口 / 失败不伪造数据 |
> | `test_work_state`（P7） | `tests/test_work_state.cpp` | 各工作状态判据 / Coding vs Vibe Coding / 置信度与滞回 / 状态机工作态通道（专注态静默与 `work.*` 豁免、不打断一次性表现、`Unknown` 零回归）/ 工作·未工作分类（`workStateIsBusy`）与 `Idle → idle-cute` 对齐 / P8：编程族常驻 `running`、其余 busy 态走 `work-*` 立绘池 |
> | `test_preset_dialogue`（P8） | `tests/test_preset_dialogue.cpp` | 时段划分与每段空闲立绘（07:00/17:59/18:00/22:59/23:00/06:59 与非法小时）/ 彩云中文天气 → 类型（雷·雹·雪·雨·雾霾尘·阴·云·晴 的优先级与「阴转多云」等边界）/ 天气立绘可达与 id 往返 / 工作立绘池（一轮 13 张不重复、`note()` 避重、编程族与池态互斥）/ 问答语料解析（同 slot 多条候选、脏行与孤儿回答丢弃、sceneKey 稳定）/ **五选一**（恒 5 项且槽位顺序固定、随机三题避开上一轮、语料不足时占位禁用）/ 槽位可用性（天气未配置 API → 禁用；敏感好感度 < 5000 → 禁用；当日三次用尽 → 禁用）/ 回答选取（普通题随机 slot、天气题按类型并逐级回落）/ 独立立绘池成员可达与避重 |
> | `test_context_dispatch`（P7） | `tests/test_context_dispatch.cpp` | JSON-RPC 2.0 校验与错误码 / 能力别名路由 / 门控（默认不监听、关闭后能力不可用）/ token 鉴权 / MCP `initialize`·`tools/list`·`tools/call` 映射 / 本地 HTTP 回环与 stdio 内存设备结果一致 |
> | `test_context_pipe`（P7.2） | `tests/test_context_pipe.cpp` | 命名管道承载完整 MCP 会话 / token 门控（`-32003`）/ **总开关同时启停 HTTP 与命名管道** / **真实桥接进程 `whalepet-mcp.exe` 端到端**（`QProcess` stdio ↔ 管道，含 `Content-Length` 分帧与 `--token` 注入）/ **重复 `start()` 幂等**（设置恢复路径下两通道均在监听，P-089 回归守卫）。依赖宏 `WHALEPET_MCP_EXE` 指向构建产物 |
> | `test_dll_plugin`（P7.3） | `tests/test_dll_plugin.cpp`（示例插件 `src/plugin/examples/hello`（`ext_hello`）与 `badabi`（`ext_badabi`）） | 真实 DLL 装载 / `apiVersion` 协商（不兼容被跳过且不影响其它插件）/ 失败降级 / 缺失目录、非插件文件、IID 不匹配均不报错 / 能力可见且可调用 |
> | `test_win32_observer`（P7.1） | `tests/test_win32_observer.cpp` | UTF-16→UTF-8 与路径取进程名 / 前台采样器填值且失败不伪造 / 输入采样器的空闲与差分降级（每次至多计 1，含时钟回绕保护）/ 注入替身不安装系统钩子且默认装配倾向钩子 / 系统状态 → `systemPaused` / 组合切换与停留 / 生命周期清空聚合记忆 / 锁屏无可读前台窗口 → `afk` |
> | `test_acp`（P7.5） | `tests/test_acp.cpp` | JSONL 信号源增量读取与顺序 / 非法行与缺 `kind` 忽略（不产假信号）/ 未换行尾部不消费 / 文件截断重置 / `setFilePath` / 会话生命周期幂等与事件落盘 / 信号→工作态映射（kind 表 + `payload` 显式覆盖）/ 轮询广播 / **显式信号覆盖推断且窗口过期回落** |
> | `test_process_plugin`（P7.4） | `tests/test_process_plugin.cpp`（子进程 `tests/mcp_test_server.cpp`） | 配置校验语义 / 拉起 + `initialize` 握手 + `tools/list` 发现（`ext.<pluginId>.<tool>`，`origin = Process`）/ `tools/call` 异步转发与结果回投 / 工具错误码透传 / 调用超时回投 / **子进程崩溃隔离**（pending 回投 `-32002` 且该来源能力标记不可用） |
> | `test_acp_event_mapper`（P7.6） | `tests/test_acp_event_mapper.cpp`（真实夹具 `tests/fixtures/acp-real-events.json`） | ACP `session/update` → `CoreSignal`（thought / message / tool_call / tool_call_update / plan / usage）/ 工具按 `title` 细分 / 未知变体与畸形输入忽略 / 事件 → 工作态映射。**夹具为真实 dsh（`dsh --profile acp`）原始报文**，故同时是「协议形状漂移」的回归守卫 |
> | `test_acp_client`（P7.6） | `tests/test_acp_client.cpp`（子进程 `tests/acp_test_agent.cpp`） | ACP 客户端端到端：启动 + `initialize` 握手 / `session/new` / `session/list` + `session/resume` / `session/prompt` 异步事件映射 / 权限自动应答 / **Agent 崩溃隔离**。含可选用例 `realDshSmokeOrSkip`——设置 `WHALEPET_ACP_REAL_DSH=<dsh>/lib/bin.js` 时用**真实 DeepSeek Harness** 跑一遍，否则跳过（CI 友好） |
> | `test_context_http_security`（安全加固） | `tests/test_context_http_security.cpp` | **SECURITY-REVIEW.md 极端边界 1/2**：跨站调用与认证（外部 `Origin` + `text/plain` / 外部 `Origin` + 合法 `Content-Type` / 缺失 / 错误 / 只差一字符的 token / 不可信 `Origin` 矩阵，逐例断言**有副作用假工具的调用计数保持 0**）/ `Content-Type` 允许与拒绝矩阵 / 响应从不带 CORS 头 / 缓冲上限（超长头 431、多连接并发、逐字节延迟）/ `Content-Length` 越界 413、非法与冲突 400、缺失 411、`chunked` 501 / 未收完正文仍等待且补齐后放行 / 慢速客户端超时被关闭且通道仍可用 / 反复启停回收套接字与缓冲 |
> | ~~`test_gamestate_boundaries`~~（**EX3 已归档至 `dump/tests/`**） | `tests/test_gamestate_boundaries.cpp` | **SECURITY-REVIEW.md 极端边界 3–6**：桥接文件输入（空 / 超限 / 仅空行 / 截断 / 被替换 / 超长 jsonl 末行 / **`ts` 新鲜度：陈旧 → 不可用、无 `ts` 向后兼容、非数值 `ts` 不崩**，P-090 回归守卫）与 socket 输入（空响应 / 空白 / 畸形 JSON / 端点格式 / 无换行超大流按字节上限快速失败 / 每 100ms 1 字节的长期流被**总时长**上限约束并断开 / 合法首行+尾随垃圾）；CDP 发现白名单矩阵 + 假 `/json` 服务的不可信目标过滤 / 畸形 JSON / 非数组根 / 超大响应；WebSocket 生命周期（错误 id 后再发正确 id、永久超时、超大消息中止并可重连、引擎 error 与 exceptionDetails、握手后被断开 + 反复 3 轮无残留）；profile 数值与文件边界（`maxJumps` / 偏移 / `maxBytesPerRound` 越界与**上限边界正例**、失败不留部分生效 profile）；内存读取（字节预算恰好用满/超一字节、地址溢出**零次读取**、NaN/Inf/超范围浮点、跳数边界、空指针、部分读取、进程退出、Win32 读取器 8 轮 attach/detach 句柄不增长、目标进程被杀后读取失败） |
> | `test_pose_assets`（立绘资源门禁） | `tests/test_pose_assets.cpp` | 立绘「磁盘 / 索引 / `kPoses` / qrc」四方一致性（A1~A9）、尺寸（256×256）与格式门禁、预载分档（`core` / `warm` / `none`，档位由 `poses.json` 驱动）、缓存与 LRU 行为、`PoseLibrary` 诊断埋点（`residentBytes` / M9 `fetchStats`），共 **36 例** |
> | `test_recyclebin`（2026-10-04） | `tests/test_recyclebin.cpp` | `RecycleBinService` 确定性行为：查询不崩且字段恒为非负、启停切换定时器、`start()` 立即检查一次（非 Windows / 不可用时 skip，不断言回收站必须非空） |
> | `test_code_easter_egg`（P10 迁移后） | `tests/test_code_easter_egg.cpp` | 「戳一戳彩蛋」迁移进工作台后**仍在用**的两件事：话池安全性（一行一条 / 不含块注释闭合符 / 不以反斜杠结尾 / 无裸引号 / 互不重复）与 `eggCommentLine()`（渲染成一行注释、行尾带 `whalepet-egg` 标记、空入参 → 空串）。**旧「改写用户源码工作区」的机制已整体退役**（行为侧见 `test_python_blocks`） |
> | `test_python_blocks`（**P10 工作台**） | `tests/test_python_blocks.cpp` | **内容层** `core::PythonBlocks`：唯一索引解析（注释 / 空行 / 缺字段 / 非法 id 跳过、依赖缺省）、入口名（`read-csv` → `run_read_csv`）与块契约、组装（头注释 + 逐块**原样落盘** + 末尾分发器 + 彩蛋注释；可选插入）。**资源守卫（磁盘）**：每个索引条目都必须有正文、正文定义 `run_<entry>()`、且已在 `assets.qrc` 登记（防「新增块漏登记」静默失效）。**会话** `viewmodel::WorkService`：产出目录不可用 / 未选块 / 未知 id 一律拒绝且 `failed(reason)`；产出为原子写、`.py` 头注释含块清单与生成时间、**绝不覆盖**（同名顺延）；「戳一戳」开关关闭不标记、开启后**每次会话至多一次**、产出脚本带 `whalepet-egg` 注释；取消不产出 |
> | ~~`test_game_memory`~~（**EX3 已归档**） | `tests/test_game_memory.cpp` | `gamestate` 只读读取底座（离线）：profile 解析 / 指针链各类型解引用 / `unsafe` 门控 / 魔数校验 / 连续失败后失效 |
> | ~~`test_game_memory_e2e`~~（**EX3 已归档**） | `tests/test_game_memory_e2e.cpp`（合成靶进程 `tests/game_target_sim.cpp`） | 端到端：`attach` / 真实读取 / 目标进程退出处理 / 未启用时零开销 |
> | ~~`test_unity_adapters`~~（**EX3 已归档**） | `tests/test_unity_adapters.cpp` | `dump.cs` 解析 / 字段名→指针链转换 / `UnityRuntime` 后端判定（Mono 名单 → `mono`，否则 `GameAssembly.dll` → `il2cpp`）/ 适配器端到端读取 / 模块缺失降级 / 连续失败失效 / 工厂路由 |
> | ~~`test_rpgmaker_adapters`~~（**EX3 已归档**） | `tests/test_rpgmaker_adapters.cpp` | 特殊场景判据与滞回 / **特殊场景图片名排除名单（`ignoreNames` / `ignorePrefixes`）与 profile 配置解析（CDP / 桥接共用，P-091 回归守卫）** / 桥接文件与 JSONL 快照 / CDP 对本地 `QWebSocketServer` 回放 / 连续失败失效与重连 / 工厂路由（MV·MZ 有 CDP 端点 → CDP，否则回退桥接；RGSS → 桥接） |
> | `test_game_companion`（陪玩管线） | `tests/test_game_companion.cpp` | 判定规则（血量→持续态 / 置信度与滞回 / `Unknown` 立即降级 / 里程碑边沿 / 立绘与 `game.*` 场景映射）、状态机游戏态通道（最低让位 / 不打断一次性 / 里程碑播报 / 静默陪伴 / `Unknown` 零回归）、`GameCompanionService`（启停 / 上报 / 危险与里程碑透传 / 数据源失效自动停用） |
> | `test_minigame_companion`（**EX4 小游戏陪玩**） | `tests/test_minigame_companion.cpp` | **中立契约与判定**（`core::GameSnapshot` → `mood`：未开局 / 已结束 → `Unknown`、`danger` → `Danger`；里程碑边沿 `levelUp` / `danger` / `recovered` / `clear`（通关边沿，不重复触发）/ `boss` 恒 false；置信度与最短驻留滞回；首轮与失联不产生里程碑；`gameSampleFromSnapshot` 折算）。**陪玩侧通用聚合**（`viewmodel::MiniGameCompanionSource`：候选取首个可用 / 跳过「自述不可用」与空 / 无候选取 false 不伪造 / 空访问器 `attach` 失败 / **任意「全新游戏」实现 `IMiniGameCompanionSource` 即被接入**）。**编排集成**（`GameCompanionService` 走中立快照通道 `readSnapshot` 而非旧 `read()`、里程碑透传、无小游戏时保持 running 且 `available=false`） |
> | `test_service_plugins`（P9-A / EX6） | `tests/test_service_plugins.cpp` | **6** 个宿主服务插件注册（P9-A 的 5 个 + EX6 随机闪现；参数非法拒绝）/ 能力 id 与 `builtinServiceCapabilityIds()` 一致且均为 Builtin + 只读 / 未启动时能力返回 `-32002` 且不伪造数据 / `startAll` 回填服务句柄且幂等（缺 `PetController` 时对话插件优雅降级，其余 5 个正常创建）/ `service.flicker` 快照字段来自真实服务（未启动调度 → `running=false`、`lastDelayMs=0`） |
> | `test_ui_plugin_host`（P9-C） | `tests/test_ui_plugin_host.cpp` | 贡献点收集（`order` 升序 / 同序保持注册顺序 / 重复 id 保留先注册者 / 空 id 跳过）/ `UiContributionHost` 实现 `IPluginUiHost`（父窗口 / 生命周期回调在关闭时执行 / `presentPanel` 展示）/ 按 `kind` 分发到右键、托盘与设置页（`createView` 延迟创建、`checkable` 写回）/ 试点 `StatusPanelUiPlugin`（右键 + 托盘两项、展示前刷新、签到回传），共 9 例 |
> | `test_drawing`（P11） | `tests/test_drawing.cpp` | 绘画模块：`core::DrawingPalette`（完全随机 RGB / 钳制 / 十六进制 / 感知亮度）/ `core::AbstractArt`（笔触范围与确定性）/ `core::LineArt`（拓扑固定与拼接关系、同种子可复现）/ `core::CanvasBoard`（笔触模型语义与边界）+ **工作台多页化的通用分发**（`WorkbenchPage` → 页签；`appendToTabs` 默认参数仍保持 `SettingsTab` 原行为）+ 绘画插件三贡献点与懒建幂等 + 取色覆盖层在注入替身下的确认 / 取消 / 降级（全程不触碰真实屏幕） |
> | `test_study`（**EX8 学习页**） | `tests/test_study.cpp` | **import 归位去重** `core::PythonImports`（只搬顶层单行完整语句 / 归位到注释头之后 / 按去注释折叠空白去重且保留首次出现 / 缩进与跨行语句原位 / 无 import 零改动 / 幂等）。**内容层只读入口** `WorkService::blockBody`（与产出同源、非法 id 不拼路径、缺失返回空）。**学习页编排** `viewmodel::StudyService`（未知 id 与重复导入跳过、元数据实时解析、外部条目与空正文拒绝、JSON 往返的三态容错「一致即不动 / 坏文本不清空 / 空文本清空」、拼接按导入顺序且外部条目不参与、失效源仍列出但不进拼接）。**页面与插件** `ui::StudyPanel` / `ui::StudyUiPlugin`（贡献点唯一且为 `WorkbenchPage`、经 `UiContributionHost` 分发成第 2 页、懒建幂等、宿主注入不回写 / 导入回写一次） |
> | `test_flicker`（**EX6 随机闪现**） | `tests/test_flicker.cpp` | **纯逻辑** `core::RandomFlickerRules`：安全矩形内缩（含边距 0 / 负数）/ 过小屏幕（内缩后容不下窗口）判不可行 / **落点恒完整落在安全矩形内**（固定种子 200 次抽样）/ 最小位移满足 / 12 次尝试全部太近时**退化为对角镜像**（含尝试数 0 的边界）/ 空随机源与非法窗口尺寸一律放弃（不猜坐标）/ 随机间隔落在闭区间内且固定序列可复现、区间反转与负数夹取、空随机源取下限（不退化为忙循环）。**调度服务** `viewmodel::FlickerService`：启停幂等（重复 start 不重建表）/ 非法区间被忽略 / **门槛为假时一轮接一轮被挡下但一次都不发射**（不打扰）且不停表 / 门槛放行后发射 / `flickerNow()` 未启动也能立即发射 |
> | `test_observability`（**P12**） | `tests/test_observability.cpp` | `StartupTrace`：分点只保留首次（重复 mark 不追加）/ 时间单调递增 / 未记录点返回 `-1` / `summary()` 可读。`PetController` tick 埋点：`start()` 归零、3s 内累计 ≥2 次、`maxUs >= lastUs`、单次 < 200 ms 异常下限、`tickMeasured` 信号次数与统计一致。**口径守卫**：tick 耗时用 `QElapsedTimer` 单调时钟（不是墙钟） |
> | `test_diary`（**鲸鱼娘的日记本**） | `tests/test_diary.cpp` | `core::DiaryScript` 剧本校验/最终正文/耗时/每日+空闲 100s 规则；`DiaryCorpusLoader` 解析容错与内置 10 条结构（含停顿与「（划掉）」）；`SettingsRepo` 设置键往返；`DiaryService` 工具缺失时报错且不消耗当日次数。真实记事本/键盘注入不纳入自动化，见 `DIARY-BOOK.md` §7 |
> | `test_corpus`（**P13 语料库**） | `tests/test_corpus.cpp` | JSON 文件头校验（format / version / entries）、line 与 dialogue 条目规则（缺字段 / 超长 / 非法 category / 空 answers 逐条跳过）、目录遍历（根 + 2 层、隐藏目录与第 3 层忽略、按相对路径排序、坏文件不连坐）、重复问答 id 保留首次、`appendEntry` 追加不覆盖坏文件、`importFile` 同名加序号且拒绝非法 JSON；内置包口径（766 条台词 / 126 题 / 390 答） |
> | `test_interaction`（**EX9 界面与交互**） | `tests/test_interaction.cpp` | 悬停微反应（抬起后 `hoverScaleFactor()>1`、离开回落）；双击状态机产出 `wink` + `click.double`；气泡 `skipToEnd()` 补全整句、非法打字速度 / TTL 被忽略；`ReminderCoordinator`（高优先级占用时低优先级让位、占用 6s 自动释放、回收站 10min 同类间隔、闪现不排队、pending 30min 过期）；象棋键盘（e2→e4 经 `moveRequested`，非交互态忽略输入）；设置页签顺序（9 个页签，`外观与互动` / `内容与服务` 在前）；操作提示单一真源非空且互不重复；统一结算标签 `MiniGameReward` 的文案回填 |
> | `test_external_companion`（**EX15 外部陪玩**） | `tests/test_external_companion.cpp` | 文件快照协议 v1（夹具帧 / BOM / schema / source / 256 KiB 上限 / 数值夹取）；新鲜度（陈旧与超前，反向验证过）；`reachable=false` 立即不可用且不补播通知；通知上限 8 条 / 过期 / 净化 / tone 白名单；轮询节拍缓存；服务去重（sessionId+seq）/ 10s 限流 / 开关；`ownText` 只切立绘；`PoseResult::lineText` 直出（真实 `SpeechBubble`）；复合源「可用优先」顺序。全部为临时文件 + 注入时钟，不依赖 Node / 不联网 |
> | `test_docs_consistency`（**P12 文档一致性门禁**） | `tests/test_docs_consistency.cpp` | 文档计数 ↔ 代码/资源真源：立绘 `kPoseCount`（README「合计 N 张」）/ 成就 `kAchievementCount`（GAMEPLAY「成就系统（N 项）」）/ 内置小游戏注册数（GAMEPLAY「N 款小游戏」）/ 预设问答题数与回答数（`dialogue.txt` 的 `q|`·`a|` 行数 vs README）/ 按题立绘池 `kDialoguePoseRuleCount` / 测试目标数（cmake `add_test(NAME …)` 计数 vs README「当前测试目标数」）/ `project(VERSION)` vs `release.md` 台账 / `project.qss` 必含 5 个焦点选择器且 `default.qss` 不得新增 / 版本号真源。路径经 `WHALEPET_DOCS_DIR` 等宏注入，未定义时 `QSKIP` |
>
>
> `test_line_table` / `test_chat` / `test_corpus` 通过编译宏 `WHALEPET_CORPUS_DIR` 直读
> `assets/corpus/*.json`（P13 起语料为 JSON，与运行时同一套 `CorpusLoader` 解析），
> 用于校验「代码引用的场景 key 在语料里真有候选」；`test_tokencatch` 同法校验
> `tokencatch.*` 覆盖视图用到的 6 个场景（并校验结束立绘 key 已在 `core::kPoses` 登记）；
> `test_kitten` 另加读 `WHALEPET_MAPS_DIR`（`assets/maps/`），用四方向 BFS 校验
> 「每个难度下起点都能走到出口 / 小猫」，同时确认物体表声明的每个台词场景 key
> 都在内置 JSON 语料中有候选。
> `test_database` / `test_growth` 都用 `QTEST_GUILESS_MAIN`（只需 `QCoreApplication`），
> 不创建任何 Widget，故 offscreen 与无显示环境都能跑。
> P7 的目标里 `test_work_state` / `test_platform_skeleton` / `test_context_dispatch` /
> `test_plugin_registry` 只用 `QCoreApplication`（`test_plugin_registry` 虽链接 `whalepet_view`，
> 但只构造非 Widget 类型），因此无显示环境可跑；P9 的 `test_service_plugins` 同理
> （`QTEST_GUILESS_MAIN`，只构造 `QObject` 宿主与内存数据库）；
> P9-C 的 `test_ui_plugin_host` 会构造 `QMenu` / `QWidget` 与 `StatusPanel` 视图，
> 故同样在 `main()` 里把 `QT_QPA_PLATFORM` 缺省设为 `offscreen`；
> EX6 的 `test_flicker` 只构造纯逻辑与 `QObject` 服务（`QTEST_GUILESS_MAIN`，链 `whalepet_view`
> 但**不构造任何 Widget**），因此无显示环境可跑，也不需要 offscreen 兜底；
> 其余 P7 目标（`test_acp` / `test_acp_client` / `test_acp_event_mapper` / `test_process_plugin` /
> `test_win32_observer` / `test_context_pipe` / `test_dll_plugin`）在 `main()` 里把
> `QT_QPA_PLATFORM` 缺省设为 `offscreen`，同样无需真实桌面。
> 其中 `test_context_pipe` 会拉起真实子进程 `whalepet-mcp.exe` 并建立本机命名管道，
> `test_dll_plugin` 需从构建目录加载 `ext_hello.dll` / `ext_badabi.dll`，二者都**依赖构建产物存在**
> （CMake 已加 `add_dependencies` 与产物路径宏，见 `cmake/Tests.cmake`）。

### 2.1 编写约定（P7 起）

- **断言宏内不放复杂表达式**：`QVERIFY` / `QCOMPARE` 参数里不要写花括号初始化列表或多层模板
  （如 `std::vector<std::pair<QString, X>>{...}`）——moc 会报 `missing ')' in macro usage`
  （见 `docs/pitfalls/` TRAP-P7-004）。复杂表达式先落到局部变量再断言。
- **异步能力必须取走回调**：`ICapability::invoke` 返回 `false` 表示「异步已受理」，
  必须 `ctx.takeResponder()`；同步失败必须返回 `true` 并填 `error`
  （见 `docs/pitfalls/` TRAP-P7-005）。测试应显式覆盖这两条路径。
- **真实网络仅限回环**：HTTP 通道测试绑定 `127.0.0.1` + 端口 `0`（系统分配），
  不得依赖外部网络或固定端口。

## 3. 测试组织

- 每个模块一个测试可执行目标（`qt_add_executable`），注册到 CTest。
- 逻辑测试（`core/`）**不链接 Widgets**，可 headless 运行。
- 冒烟测试（可选）：`offscreen` 下创建 `PetWindow`、切一次 pose、退出。
- 表现层去重（`test_smoke`，需要 Qt）：同一 `PoseResult` 重复 present → 特效只迸发一次、台词只播一次；
  特效 500ms 强制间隔内丢弃且**不补播**；新台词**打断**上一条流式输出并从第一个字重来。

## 4. CMake 约定

```cmake
enable_testing()
qt_add_executable(test_statemachine tests/test_statemachine.cpp)
target_link_libraries(test_statemachine PRIVATE Qt6::Test <core_lib>)
add_test(NAME test_statemachine COMMAND test_statemachine)
set_tests_properties(test_statemachine PROPERTIES TIMEOUT 60 SKIP_RETURN_CODE 77)
```

## 5. 运行

```powershell
$env:QT_QPA_PLATFORM = 'offscreen'
ctest --test-dir build -C Debug --output-on-failure --timeout 120
```

## 6. 覆盖目标（个人使用的务实标准）

- `core/` 逻辑：关键分支全覆盖（状态转移、边界夹取、幂等）。
- `model/`：读写与迁移路径可用。
- 不追求行覆盖数字，追求**关键行为**有断言。

## 7. 降级观测

- 任何跳过（如 offscreen 不可用、台词语料缺失）必须在 CTest/日志中写明原因，不得静默。

## 8. 构建 / 发布脚本回归（G4 发布门禁）

### 8.1 何时必须做

「全量回归」= **CTest（Debug + Release）** ＋ **本节的构建 / 发布脚本回归**。
下列任一改动后，必须**同轮**跑完两部分，不得只跑 CTest：

| 触发改动 | 为什么必须回归打包链 |
|---|---|
| `CMakeLists.txt` / `cmake/*`（尤其 `OutputLayout.cmake`、`Executables.cmake`、`Libraries.cmake`） | 产物落点、目标名、随包二进制会变；脚本的 exe 定位与 `-ExtraExe` 会失配 |
| `scripts/package-release.ps1` / `scripts/installer.nsi` | 直接就是发布链本体 |
| 新增 / 移除随包二进制（如桥接进程、引擎占位） | `-ExtraExe` / `-ShipFiles` / `-EmptyFolders` / `-PurgeFolders` 需同步 |
| 新增插件目录（`platforms/` 之外的部署目录）、新增 qrc / 资源 | windeployqt 的部署清单与卸载清单须同步（`packages.md` §四 对应表） |
| 版本号变更（`project(... VERSION ...)`） | 产物命名、`/DAPP_VERSION4`、`docs/release.md` 台账三处须一致 |

> 反例（本仓库真实发生过）：EX3 删除了 5 个测试目标与 `game_target_sim` 后，旧的 Release 目录
> 仍留着这些**陈旧产物**；若不重新 configure 就打包，产物就可能与新配置脱节（脚本只按名字暂存
> `WhalePet.exe` / `whalepet-mcp.exe`，但陈旧的 DLL / 测试 exe 会留在构建目录里混淆判断）。
> **回归时务必先在 `build` 上重新 configure + 构建，再打包。**

### 8.2 回归清单（逐条核验，任一不满足即视为发布门禁未通过）

前置：`build` 已配置并完成 Release 构建（**复用**，不新建）。2026-10-11 起构建目录**固定为 `build/`**，
`build-package/` 与 `deploy-release/` 已删除（见 `BUILD.md` §10、`P-105`）。

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64 -DCMAKE_PREFIX_PATH="D:/Qt-debug"
cmake --build build --config Release --parallel
powershell -ExecutionPolicy Bypass -File scripts/package-release.ps1 `
    -AppName WhalePet -Version <版本>
```

| # | 检查项 | 判据 |
|---|---|---|
| 1 | 脚本退出码 | `0`（**必须显式打印 `$LASTEXITCODE`**，不得用管道末端 cmdlet 判定，见 `P-096`） |
| 2 | 三产物齐备 | `dist/<App>-<版本>-portable/`、`dist/<App>-<版本>-portable.zip`、`dist/<App>-<版本>-setup.exe` 均存在且非空 |
| 3 | 命名合规 | 严格符合 `release.md` §1.1（带 `-<版本>-`；`build/Release/` 只是 exe 落点，**不算产物**） |
| 4 | 无调试符号 | 暂存目录内 `*.pdb / *.ilk / *.exp / *.lib` 计数为 **0** |
| 5 | 随包二进制齐全 | `WhalePet.exe` 与 `whalepet-mcp.exe` 均在暂存目录 |
| 6 | 运行库齐备 | `platforms/`、`imageformats/`、`sqldrivers/`、`styles/`、`tls/` 等插件目录存在 |
| 7 | 用户数据未随包 | `engine/` 为**空目录**；`plugins/` **不存在**；无 `data/`、`stomach/` |
| 8 | 许可随包 | `LICENSE` 与 `README.md` 在暂存目录内（MIT 要求） |
| 9 | 免安装版可启动 | **干净 PATH**（仅 `C:\Windows\System32;C:\Windows`）下**有界运行**：存活即视为运行库齐备；退出则退出码须为 0（见 §8.3） |
| 10 | 安装包静默往返 | 静默安装到临时目录 → 静默卸载 → 目录清空。**需提权（UIPI）**，自动化会话无法完成时**如实登记为待人工验收**，不得记作通过 |
| 11 | 台账登记 | 版本、三个产物路径与大小、协议一致性写入 `release.md` §三，并刷新 `README.md` 索引 |

### 8.3 发布级冒烟为什么不能 offscreen

发布产物由 `windeployqt` 生成，`platforms/` 里**只有 `qwindows.dll`，不含 `qoffscreen.dll`**
（offscreen 平台插件不是发布目标）。因此发布级冒烟**必须**走「干净 PATH + 真实平台 + 有界存活」：

```powershell
$exe = 'dist\WhalePet-<版本>-portable\WhalePet.exe'
$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName = $exe; $psi.WorkingDirectory = (Split-Path -Parent $exe); $psi.UseShellExecute = $false
$psi.EnvironmentVariables['PATH'] = 'C:\Windows\System32;C:\Windows'   # 干净 PATH：不得依赖开发机 Qt
$p = New-Object System.Diagnostics.Process; $p.StartInfo = $psi; $null = $p.Start()
if ($p.WaitForExit(12000)) { Write-Output ("EXITED " + $p.ExitCode) } else { $p.Kill(); Write-Output 'ALIVE' }
```

- 退出码 `0xC0000135`（缺 DLL）/ `0xC0000409` 等**一律不得自行调试**：按 `README.md` §六交回用户。
- `test_smoke` 等自动化用例仍用 `offscreen`（它们跑在 `build/` 上，那里可显式注入 `qoffscreen.dll`），
  **不要**把两者的冒烟口径混为一谈（同类陷阱见 `P-022` / `P-023`）。
