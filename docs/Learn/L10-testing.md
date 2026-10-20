# L10 · 自动化测试：Qt Test / 替身 / 端到端

> 阶段定位：本项目有 **38 个测试目标、Debug/Release 各 38/38 全绿**，而且红线明确——
> 禁止用删除断言、注释用例、放宽比较让测试「变绿」。本阶段读透 `tests/`，
> 学会本项目自研测试体系的全套打法。

## 阶段目标

- 掌握 `Qt Test`（`QObject` + `private slots` + `QCOMPARE`/`QVERIFY`）的写法；
- 理解 offscreen 无头测试（`QT_QPA_PLATFORM=offscreen`）；
- 会用测试替身（假随机源、假数据源、假 Agent 子进程）隔离依赖；
- 理解「守卫测试 + 反向验证」（mutation 下必须红灯）的项目纪律；
- 能为自己的改动补上「结构正确的测试」。

## 先修

- L2（纯逻辑层是被测主力）；
- L1（会跑 CTest）。

## 对应源码（本阶段教材）

| 文件 | 学什么 |
|---|---|
| `cmake/Tests.cmake` | 38 个目标的注册方式、`TIMEOUT` 设置、Windows 条件目标（`test_win32_observer`）、辅助进程目标（`mcp_test_server` / `acp_test_agent`） |
| `tests/test_state_machine.cpp`、`tests/test_minesweeper.cpp`、`tests/test_chess.cpp` | 纯逻辑测试范例：注入 `IRandom` 替身让随机可控、边界穷举 |
| `tests/test_smoke.cpp` | 冒烟 / 集成：offscreen 下创建真实 `PetWindow`、模拟鼠标与拖拽事件、菜单结构守卫（EX7 的 `contextMenuKeepsActionsOnly` 含反向验证） |
| `tests/test_database.cpp`、`tests/test_settings.cpp` | 数据库测试：`:memory:` 注入、不碰真实文件 |
| `tests/test_dll_plugin.cpp` | DLL 装载：合法插件 / `apiVersion=99` 负例 / 缺失目录不报错 |
| `tests/test_process_plugin.cpp` | **端到端**：真实子进程 `mcp_test_server` 握手 / 发现 / 调用 / 崩溃隔离 |
| `tests/test_context_pipe.cpp` | 端到端：真实 `whalepet-mcp.exe` 桥接进程 8 用例 |
| `tests/test_acp_client.cpp` | 端到端：假 Agent 子进程（`acp_test_agent.cpp`）验证会话与权限自动应答 |
| `tests/test_context_http_security.cpp` | 安全测试 11 例：fail-closed / Origin / Content-Type / 边界上限 |
| `tests/test_gamestate_boundaries.cpp`（历史）/ `tests/test_tokencatch.cpp` | 极端边界：越界 / NaN / Inf / 负数（防止整数转换 UB 的回归） |
| `tests/test_minigame_companion.cpp` | EX4 通用聚合：14 例覆盖「新增小游戏零改动」 |
| [`../TESTING.md`](../TESTING.md) | 测试策略权威文档：覆盖口径、CTest 运行、发布脚本回归 §8.2 清单 |

## 知识点清单

| 知识点 | 项目中的实例 | 掌握标准 |
|---|---|---|
| `Qt Test` 骨架 | `class XxxTest : public QObject { Q_OBJECT private slots: void init()/cleanup()/用例(); };` + `QTEST_APPLESS_MAIN` / `QTEST_MAIN` | 能新建一个测试目标并注册 CTest |
| 断言宏 | `QCOMPARE` / `QVERIFY` / `QVERIFY2` / `QFETCH` 数据驱动 | 知道失败时输出什么、如何定位 |
| 无头运行 | `QT_QPA_PLATFORM=offscreen`（发布产物**不含** `qoffscreen.dll`，发布冒烟走真实平台） | 能解释两种冒烟的适用场景 |
| 替身 / 假对象 | `IRandom` 假随机、`IGameCompanionSource` 假数据源、假 Agent 子进程 | 理解「隔离不可控依赖」的三种粒度（对象 / 进程 / 网络） |
| 事件模拟 | `QTest::mousePress/mouseMove/mouseRelease`、键盘事件 | 能模拟一次完整拖拽 |
| 端到端进程测试 | `mcp_test_server` / `acp_test_agent` / `whalepet-mcp.exe` 作为被测协作方 | 理解「测试桩进程」与「假服务不能与被测同线程互相饿死」（`TRAP-P7-018`） |
| 守卫测试 + 反向验证 | `contextMenuKeepsActionsOnly`、贴边判定、网格尺寸守卫 | 能演示「把被测逻辑改错，测试必须红灯」 |
| 零回归红线 | 既有用例不许删 / 注释 / 放宽；`TESTING.md` 明确口径 | 背下三条禁止动作 |
| 覆盖口径登记 | 每阶段在 `TESTING.md` §2 权威表登记目标与覆盖 | 理解「测试台账」与代码同源维护 |

## 实践任务

### 任务 1 · 读：拆一个测试目标

选 `test_tokencatch`（13 例，纯逻辑），列出每个用例在守护哪条规则；
再选 `test_smoke` 的两个新守卫，说明它们如何「反向验证」。

**验收**：能回答「为什么尺寸守卫要用 mutation 验证？」（答不上来回看 L4 的 mapinit 铁律）。

### 任务 2 · 写：给自己的改动补测试

延续 L4 任务 3（新设置开关）或 L7 任务 3（新 builtin 能力），
在对应测试文件里补用例：正常路径 + 失败路径（null / 越界 / 空值）。

**验收**：`ctest -C Debug` 全绿；把被测逻辑临时改错一次，确认新用例红灯，再改回。

### 任务 3 · 跑：全量回归体验

按 [`../TESTING.md`](../TESTING.md) §8.2 的口径，在 `build/` 上跑 Debug + Release 两轮 CTest，
记录每个目标的结果（不需要打包，除非你改过 `cmake/`）。

**验收**：两轮全绿；能解释「改动 `cmake/*` 为什么还要触发发布脚本回归」（`README.md` §六.5）。

## 自检问题

1. `offscreen` 平台插件让测试发生了什么变化？为什么发布产物不带它？
2. 纯逻辑层测试为什么能「脱 UI」？这得益于哪两个阶段的设计（L2 + L6）？
3. 什么是「反向验证」？举一个本项目的实例。
4. 测试里为什么禁止 `#if 0` 掉失败用例或放宽比较？宽松一次会发生什么？
5. 端到端测试为什么用**真实子进程**而不是同线程假服务？（`TRAP-P7-018` 互相饿死）

## 延伸阅读

- [`../TESTING.md`](../TESTING.md)（策略与 §8.2 回归清单）
- [`../README.md`](../README.md) §六（协作约定：全量回归与崩溃处理）
- `docs/pitfalls/` 中测试相关条目（`P-084` 测试替身字段不一致、`P-099`/`P-100` 用例侧口径问题）
