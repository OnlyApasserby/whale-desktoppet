# 外部游戏陪玩可行性评估 · Vstock + TypeScript 桥接

> **性质声明**：本文是**可行性评估**，不是已批准的实施计划，也不构成立项。
> 任何条目转为实施，须先经项目 owner 确认，再按 `docs/README.md` §二 立 `ROADMAP-EXn.md`
> （主目标已全部交付，属非核心变动）并逐条过 A1~A6 验收。
>
> **取证口径**：标「已验证」的条目均带 `路径:行号`；估算一律标「估算」；无证据的判断标「待取证」。
> 评估范围仅限**自有项目**（WhalePet ↔ Vstock），不含第三方商业游戏的通用适配。
>
> **关联裁决**：`ARCHITECTURE.md:258-313`（附录 B，EX3：移除外部游戏陪玩 → 转向小游戏陪玩）。
> 本文的结论是「在该裁决的理由已部分失效的前提下，重新评估一个**只走游戏自有公开接口**的受限版本」，
> 若实施即构成对该裁决的**修订**，须显式确认。
>
> **2026-11-16 已裁决（owner 四项确认）**：允许受限回归（仅自研游戏）、桥接归属 Vstock、
> 文件快照 30s（5~300s 可调）、扩展契约并支持外部文本。裁决记录见 `ARCHITECTURE.md` 附录 B.7，
> 设计与验收见 [`ROADMAP-EX15.md`](ROADMAP-EX15.md)；本文保留为取证底稿。

---

## 一、结论先行

| 问题 | 结论 | 关键依据 |
|---|---|---|
| 外部游戏陪玩**技术上**还值不值得做？ | **值得，但只限「自有项目 + 公开接口」** | Vstock 是全量状态可读的自有 TS 项目（§四）；WhalePet 的中立陪玩管线已就位（§五） |
| 与 EX1 时代相比难度如何？ | **显著更低**：不需要内存读取 / 注入 / CDP / 反调试 | EX1 的全套底座已随 EX3 归档；本方案**零复用**它们（§四） |
| 用 TypeScript 写桥接是否可行？ | **可行，且是最合适的位置** | Vstock 本身要求 Node ≥ 22、已有 `ws`；WhalePet 无 WebSocket 客户端（`cmake/QtDependencies.cmake:12-17`） |
| 需要改游戏吗？ | **MVP 零改动** | `GET /api/state` 与 `WS /ws` 首帧即全量快照（`apps/server/src/index.ts:421`、`:861`） |
| 需要改 WhalePet 吗？ | **需要，且是主要成本**：新增 1 个数据源 + 复合聚合 + 4 处设置同步 | 现有工厂只会构造小游戏聚合源（`src/view/PetWindow.cpp:1525-1543`） |
| 最大风险是什么？ | **不是技术，而是「表达力上限」** | 现有中立管线只消费 4 个信号（§六），"逐笔吐槽"需改契约 |
| 建议 | **先做 1 天零改动验证（P0），再决定是否立 EX 阶段做 MVP（P1）** | §十 |

**一句话**：桥接本身是「低风险 + 可控成本」，真正要决策的是**你想要的陪玩表现力到哪一档**。

---

## 二、评估基线与历史约束

### 2.1 WhalePet 现状（与本议题相关）

| 维度 | 现状 | 证据 |
|---|---|---|
| 陪玩数据源抽象 | `IGameCompanionSource`（`attach/read/readSnapshot`），**契约已明确允许将来接外部进程** | `src/viewmodel/IGameCompanionSource.h:3-42` |
| 中立状态契约 | `core::GameSnapshot`（available / running / finished / won / level / progress / score / danger） | `src/core/GameSnapshot.h:23-42` |
| 判定与编排 | `GameCompanionService` 200ms 采样 → `miniGameEvaluate` → `gameStateChanged` → 状态机 | `src/viewmodel/GameCompanionService.cpp:94-106`、`:147-169` |
| 当前唯一数据源 | 陪玩侧「通用聚合」只遍历**可见小游戏视图**的 `IMiniGameCompanionSource` | `src/viewmodel/MiniGameCompanionSource.cpp:39-59` |
| 启停条件 | 仅「有小游戏窗口可见」时启动，关闭即停 | `src/view/PetWindow.cpp:1548-1570` |
| 进程通道能力 | `QProcess` 已用于 UCI 引擎与 MCP stdio 客户端（现有先例） | `MINIGAME-INTERFACE.md` §11.4、`PLUGIN-ARCHITECTURE.md` §4.2 |
| Qt 模块 | Core / Gui / Widgets / Sql / **Network** / Multimedia / Test；**无 WebSockets**（EX3 移除） | `cmake/QtDependencies.cmake:12-17` |
| 外部程序口径 | 「引擎用户自备、程序不分发」已有成熟先例与文档 | `README.md` §「国际象棋引擎」 |

> 结论：WhalePet 侧**不需要新建管线**，只需要新增一个 `IGameCompanionSource` 实现并改一处装配。

### 2.2 EX3 裁决对本次评估的约束

`ARCHITECTURE.md:258-313` 的决定是「移除 EX1 外部游戏陪玩运行期，把陪玩收敛为自研小游戏」。
当时的成立条件（据附录 B.2 删除清单反推）：

1. 目标是**第三方商业游戏**，只能靠内存读取 / 指针链 / Unity·RPG Maker 适配器 / CDP 等**脆弱手段**；
2. 适配器与 profile 每加一个游戏就要写一份，维护成本随游戏数线性增长；
3. 读取失败与版本更新导致的行为不可控，且存在合规风险。

本次目标（Vstock）**三条全部不成立**：自有项目、有公开只读 API、无版本漂移风险。
因此**不能直接引用 EX3 的结论否决本次方向**，但必须保留其两条精神：

- **不做**内存读取 / 注入 / CDP / 反调试；
- **不做**第三方游戏通用适配器（只做「一个游戏一个桥接」）。

---

## 三、Vstock 侧取证（目标游戏）

### 3.1 运行形态与依赖（已验证）

| 项 | 事实 | 证据 |
|---|---|---|
| 仓库形态 | pnpm monorepo：`apps/{web,server,desktop}` + 16 个 `packages/*`（含 `engine` / `protocol` / `agent-sdk`） | `apps/*`、`packages/*/package.json` |
| 运行时 | Node ≥ 22（实测 v24.x）、pnpm；`node_modules` 已安装；运行期无需联网 | `package.json:8`、`docs/environment.md:16-18` |
| 服务端可独立跑 | `node apps/server/src/index.ts` 即起 HTTP + WS，**不需要浏览器** | `apps/server/src/index.ts:31-35`、`docs/build.md:21` |
| 端口 | dev：server **5174**（`VSTOCK_PORT`）、web **5173**（Vite 代理 `/api`、`/ws`）；Electron 打包态后端 **5137** 并托管静态资源 | `apps/server/src/index.ts:31`、`apps/web/vite.config.ts:20-24`、`apps/desktop/main.js:10` |
| 监听地址 | 默认 `0.0.0.0`，**无鉴权**；注释明确建议本机使用时 `VSTOCK_HOST=127.0.0.1` | `apps/server/src/index.ts:32-34` |
| 时钟 | `GameClock` 纯整数分钟推进；真实节拍由 server `setInterval(250ms)` 驱动；倍速 `[0,1,6,60,300]`（含暂停 0） | `packages/engine/src/clock.ts:7`、`apps/server/src/index.ts:35`、`:903-913` |

### 3.2 读接口清单（桥接最小可用集）

| 接口 | 用途 | 证据 |
|---|---|---|
| `GET /api/state` | **全量快照**（时间 / 模式 / 权益 / 持仓 / 保证金 / 订单 / 行情五档） | `apps/server/src/index.ts:421` |
| `WS /ws` | 连接即推首帧全量，之后每 250ms 全量广播 `{type:'state',payload}` | `apps/server/src/index.ts:856-872` |
| `GET /api/settlement` | 评分报告（score / grade / verdict / 成就 / 回撤）+ 是否已结算；**未结算也可读（preview）** | `apps/server/src/index.ts:633-683` |
| `GET /api/health` | 轻量存活探测 | `apps/server/src/index.ts:419` |
| `GET /api/ledger?limit=` | 成交流水（若要「逐笔」表达，需此接口或 B 方案的事件通道） | `apps/server/src/index.ts:454` |

> **无鉴权、无 seq 游标**：`architecture.md` 里的「本地 token / Quote·Depth 事件 / seq 补差」目前**未实现**，
> WS 只有一种帧 `state`（`packages/protocol/src/index.ts:40-43`）。桥接不要假设有增量语义。

### 3.3 状态字段与陪玩映射的可用性（已验证）

`SessionSnapshot`（`packages/engine/src/session.ts:173-205`）已包含陪玩所需的全部语义：

| 陪玩需要 | Vstock 字段 | 证据 |
|---|---|---|
| 是否在局中 | `sessionId` + `finished` | `session.ts:174`、`:187` |
| 进度 | `elapsedDays` / `tradingDays`（另有 `tradingDay` / `daysRemaining`） | `session.ts:181-186` |
| 危险 | `margin.levelPpm`（权益/保证金，ppm；无持仓 = `MAX_SAFE_INTEGER`） | `session.ts:168-169`、`:837-841`、`rules-futures/src/index.ts:67-71` |
| 危险阈值（**游戏自己的口径，可直接复用**） | 预警 `levelPpm < 1_000_000`；强平 `< 500_000` | `rules-futures/src/index.ts:29-30`、`:73-79` |
| 胜负 | `finished` + `report.score` / `report.grade`（S≥1400 / A≥1200 / B≥1000 / C≥800 / D≥600） | `apps/server/src/index.ts:669-681`、`packages/game/src/index.ts:193-200` |
| 阶段 | 无现成「关卡」，需按 `elapsedDays / tradingDays` 自行分 3 段 | 派生 |
| 计数 | 无「连击」，可用 `score` 或成交笔数替代（现管线不使用） | 派生 |

> 结论：**数据侧零缺口**。唯一需要产品决策的是「怎样折算成陪玩情绪」，见 §六。

---

## 四、桥接方案对比

| 方案 | 形态 | WhalePet 侧 | 游戏侧 | 优点 | 缺点 / 风险 |
|---|---|---|---|---|---|
| **A 文件快照** | bridge 写 `vstock-state.json`（原子 rename）+ `ts` 心跳；桌宠轮询读 | 读文件 + 新鲜度校验（~150 行） | 0 | 最简单、无端口、可手工查看 | 陈数据风险（`P-090`）；需原子写；进程孤儿无人管 |
| **B 子进程 stdio（推荐）** | 桌宠 `QProcess` 启动 `node bridge.mjs`；bridge 连 Vstock WS，stdout 一行一快照 | QProcess + NDJSON 解析（~250 行） | 0 | 生命周期随桌宠（进程死即失联）；无端口；已有两处先例 | 需要 Node 与脚本路径配置；stdout 读取必须有行/字节上限（`P-054`） |
| **C 本地 socket / HTTP** | bridge 常驻监听 `127.0.0.1:port`，桌宠 `QTcpSocket` 读 | 连接 + 读循环 + 上限（~200 行） | 0 | 桥接独立于桌宠生命周期 | 新增回环端口 + 认证问题（`CONTEXT-API.md` §5.1 威胁模型）；慢速流必须双上限 |
| **D 复用 MCP 外部进程插件** | `plugins.json` 拉起 bridge，能力 `ext.vstock.*` | 需把「异步能力回调」桥成同步快照源 | 0 | 崩溃隔离与配置管理白拿 | 陪玩采样是 200ms 同步读，与异步能力模型错配；复杂度最高 |
| **E 零 C++ 改动（P0 验证）** | bridge 追加 ACP 信号 JSONL：`{"kind":"game.start","payload":{"holdMs":120000}}` | **0** | 0（外部写文件） | 半天可验证「桌宠知道你开了一局」 | 只到「工作状态 = 游戏中」（`daily-gaming` / `work.game`），**不是陪玩情绪** |

**推荐路径**：`E（验证）→ B（MVP）`；A 作为 B 的降级备选；C 仅在「桥接要独立常驻」时考虑；D 不建议。

- E 的依据：`acp_enabled` 开启后，1s 级轮询信号文件（`CONTEXT-API.md` §6.1），`game.start` → `WorkState::Game`
  （`src/contextapi/acp/AcpSignalRules.cpp:31`），立绘 `daily-gaming`、台词 `work.game`
  （`src/core/WorkState.cpp:294-295`、`:321-322`）。
- B 的依据：`QProcess` + 逐行解析已是既有模式（UCI 引擎、MCP stdio 客户端），且桌宠退出时能回收子进程。

---

## 五、建议的桥接分工（仓库归属）

| 位置 | 理由 |
|---|---|
| **桥接放在 Vstock 仓库**（建议 `tools/pet-bridge/bridge.mjs`，纯 Node 脚本，不进 pnpm workspace） | 它依赖 Vstock 的 API 语义、`ws` 依赖与 Node 版本；放这里不污染 WhalePet 的「C++ 零第三方依赖」口径，也不需要给 C++ 仓库加 Node 工具链 |
| WhalePet 只保存「脚本路径 + node 路径 + 开关」 | 与「象棋引擎用户自备」同构：**程序不分发、只做进程通道与容错** |
| 协议 schema 归本文档（或 Vstock `docs/`）单一真源 | 两侧都要引用；变更须同步（参照管道名约定的做法，`CONTEXT-API.md` §4.1） |

**NDJSON 行草案（schema v1，供讨论）**：

```json
{"schema":1,"ts":1791380411550,"reachable":true,
 "sessionId":"...","running":true,"finished":false,"won":false,
 "level":2,"progressDone":12,"progressTotal":30,"score":1032,"danger":false,
 "detail":{"mode":"SHORT_30D","speed":6,"paused":false,"equityCents":10423000,
           "marginLevelPpm":2450000,"grade":"B"}}
```

- `ts` **必须是桥接自己的心跳时刻**，不能填游戏内 `at`——否则暂停时会被误判为「陈旧」（`P-090` 的教训）。
- `level` / `danger` / `won` 的口径全部由桥接侧折算，桌宠不做业务判断；`detail` 仅供诊断，桌宠不解析。

---

## 六、关键发现：表达力上限由「中立契约」决定

现有中立通道**只消费 4 个字段**，这一点必须成为预期管理的基础：

| 输入 | 是否影响陪伴 | 证据 |
|---|---|---|
| `running` / `finished` / `won` | 决定是否占用陪玩态；`won` 产生 `clear` 里程碑 | `src/core/MiniGameCompanion.cpp:18-32`、`:78` |
| `danger` | `Normal ↔ Danger`（`danger` / `recovered` 边沿） | 同上 `:28-30`、`:76-77` |
| `level` | 增大 → `levelUp` 里程碑 | 同上 `:75` |
| `progressDone/Total` / `score` | **当前管线不读取**（只随快照携带） | `MiniGameCompanion.cpp` 全文、`gameSampleFromSnapshot` `:83-92` |

对应的表现也只有 5 种（立绘 + 台词）：`game-happy` / `meme-shock` / `game-win` / `levelup` / `work-boss`
（`src/core/GameState.cpp:79-145`）。

因此 Vstock 桥接在 MVP 档能给出的真实体验是：

1. 开一局 → 桌宠进入「游戏中」的正常陪伴；
2. 保证金风险度跌破 100%（游戏自己的预警线）→ 切换到「危险」表情 + 台词；
3. 风险解除 → 恢复；
4. 每完成约 1/3 的交易日 → 一次「进阶」播报；
5. 结算且评级达标 → 一次「通关」庆祝（然后退出陪玩态）。

**若想要「每笔成交吐槽 / 追涨提醒 / 亏损安慰 / 连亏三笔劝你停手」**，那不是桥接问题，而是
**中立契约与状态机需要扩展**（新增字段或事件通道 + 新语料 + 新立绘映射），属架构变更，成本另算。
这是本次评估最重要的决策点，建议先明确要哪一档。

---

## 七、WhalePet 侧改动清单（估算）

| 交付项 | 位置 | 规模（估算） | 说明 |
|---|---|---|---|
| 外部数据源 | 新增 `src/viewmodel/ExternalGameCompanionSource.{h,cpp}` | ~250 行 | `QProcess` 启动/回收；异步 `readyRead` 行缓冲（单行 ≤ 64 KiB）；JSON→`GameSnapshot`；新鲜度 ±5s；数值夹取（NaN/溢出） |
| 复合聚合 | 新增 `src/viewmodel/CompositeCompanionSource.{h,cpp}`（或改造小游戏聚合） | ~60 行 | 优先「可见小游戏」，否则回落外部源；两者都无 → `false`（不伪造） |
| 装配与启停 | `src/view/PetWindow.cpp` 的 `setupGameCompanion` / `syncGameCompanion` | ~30 行 | 启停条件由「有可见小游戏」扩为「有可见小游戏 **或** 外部陪玩已启用」 |
| 设置项 | `SettingsData` / `SettingsRepo` / `SettingsDialog` / `applySettings`（**4 处同步**） | ~80 行 | 建议 3 键：`external_companion_enabled`、`external_companion_node`、`external_companion_bridge`；设置页给「测试启动 / 状态」只读反馈 |
| 上下文投影（可选） | `PetContextProvider::snapshot()` | ~5 行 | 目前 `gameEngine.clear()`（`PetContextProvider.cpp:90-91`）；可改为回填 `vstock` |
| 测试 | 新增 `tests/test_external_companion.cpp` | ~250 行 | **解析/新鲜度/夹取/失效**用纯函数测；进程启动用替身脚本或可注入行源，CI 不依赖 Node |
| 文档 | `ROADMAP-EXn.md` + `MINIGAME-INTERFACE.md` §2.6 补「非小游戏源」段 + `CONTEXT-API.md` 口径 | — | 收尾三件事按 §十一 |

**回归面**：不动 `GameSnapshot` / `MiniGameCompanion` / `GameCompanionRules` / 状态机 / 小游戏路径；
外部源默认关闭 → 未启用时零开销、零行为变化（与 EX4 口径一致）。

---

## 八、TypeScript 桥接侧改动清单（估算）

| 交付项 | 位置（Vstock 仓库） | 规模（估算） |
|---|---|---|
| 订阅与重连 | `tools/pet-bridge/bridge.mjs` | ~120 行（WS 连接 / 指数退避 / 30s 无帧判失联） |
| 折算与节流 | 同上（纯函数 `toSnapshot(state, report)` 单独导出） | ~80 行（2Hz 输出、`level/danger/won` 派生） |
| 心跳 | 同上 | ~20 行（游戏暂停时仍按 1s 刷新 `ts`） |
| 单测 | `tools/pet-bridge/*.test.mjs`（vitest 已在仓库） | ~100 行（用固定帧夹具，不启动服务） |
| **游戏侧改动** | — | **0 行（MVP）** |
| 可选：增量事件通道 | `apps/server/src/index.ts` 的 `broadcast()` 旁挂 `/ws-bridge` + `seq` | 40~70 行（仅在需要「逐笔事件」时做） |

**为什么不是 C++ 直连 WS**：WhalePet 现无 `Qt6::WebSockets`（`QtDependencies.cmake:13` 明确已随 EX3 移除）。
手写 RFC 6455 帧解析属于「为省一个 Node 进程引入高复杂度」，不建议。

**流量**：服务端本来就每 250ms 序列化一次全量快照并广播（`index.ts:866-872`），桥接以 1~2Hz 消费并**只提取需要的字段**，
额外开销可忽略（估算：几十个标的 × 5 档盘口的全量帧，量级为每帧数十 KB、4Hz 数百 KB/s；桥接输出仅数百字节/秒）。

---

## 九、风险登记（按严重度）

| # | 风险 | 严重度 | 证据 / 教训 | 缓解 |
|---|---|---|---|---|
| R-1 | **陈旧数据**：游戏退出/暂停后桌宠仍报「在玩」 | 高 | `docs/pitfalls/ex1/P-090`（EX1 真机踩过） | 桥接 1s 心跳 `ts`；桌宠 ±5s 校验；B 方案再加进程存活联动 |
| R-2 | **暂停语义**：`speed=0` 时游戏仍在，但桌面无变化 | 中 | `index.ts:499-528` | `running` 只由 `finished` 决定；夜间由状态机睡眠/离开优先让位 |
| R-3 | **结算边沿与新局复位**：`won` 永久为 true 会导致不再触发 `clear` | 中 | `MiniGameCompanion.cpp:78` 依赖边沿 | 用 `sessionId` 变化复位 `finished/won`；桥接负责 |
| R-4 | **端口/形态漂移**：5174 / 5137 / `VSTOCK_PORT` | 中 | `apps/desktop/main.js:10`、`index.ts:31` | 桥接 `--base-url` 或环境变量；连接失败退避重试并报 `reachable=false` |
| R-5 | **读循环无界**：慢速流/超长行卡住 GUI | 中 | `docs/pitfalls/p7/P-054`（单次超时 ≠ 总量上限） | 异步 `readyRead` + 单行 64 KiB + 单次解析上限；超限丢弃并计数 |
| R-6 | **孤儿进程**：桌宠退出后 bridge 残留 | 中 | — | 桌宠析构时 `terminate` → `waitForFinished`；bridge 监听 stdin EOF 自退 |
| R-7 | **数值健壮性**：NaN / ±Inf / 超 int64 | 中 | `P-058`（float→int 是 UB） | 全部经 `std::isfinite` + 范围夹取后再转 int |
| R-8 | **安全暴露**：Vstock 默认 `0.0.0.0` 且无鉴权 | 中 | `index.ts:32-34` | 桥接只连 `127.0.0.1`；建议 `VSTOCK_HOST=127.0.0.1`；B 方案不新增监听端口 |
| R-9 | **Node 缺失 / 版本不符** | 低-中 | Vstock 要求 Node ≥ 22 | 按「外部程序自备」口径：启动失败降级为不可用 + 设置页提示，不崩不静默 |
| R-10 | **表达力不足导致「做了没用」** | **高（预期层面）** | §六 | 先定档位：MVP（只映射现有契约）还是扩展契约（另立阶段） |
| R-11 | 崩溃（任何 0xC0000409 / 0xC0000005） | — | `README.md` §六.1 / `docs/README.md` §六 | **立即停止构建与复现，交回用户用 Qt Creator / WinDbg 定位**，AI 不自行调试 |
| R-12 | 回归面 | 低 | 外部源默认关闭 | 不触碰 EX4 路径；CTest Debug + Release 全量回归 |

---

## 十、分阶段建议与验收

### P0 · 零改动验证（0.5 天，先做这个）

- 内容：TS 写 ACP 信号（`game.start` + `holdMs`）→ 开 Vstock 时桌宠进入 `daily-gaming`；关游戏后窗口过期自动回落。
- 验收：`context.workState` = `game`；关进程后 ≤ 一个 hold 窗口回落；**不改任何 C++**。
- 价值：用最小成本验证「感知链路 + 数据新鲜度」这两个最容易翻车的点。

### P1 · MVP 外部陪玩（估算 1.5~2 天，需立 EX 阶段）

- 内容：§七 + §八 的 B 方案；只映射 Normal / Danger / levelUp / clear。
- 验收（建议）：
  1. 开一局 → `context.gameState` 的 `available=true`、`mood=normal`；
  2. 期货满仓使 `levelPpm` 跌破 1e6 → `mood=danger` + 危险台词；回升 → 恢复；
  3. 结算且 grade ≥ B → 一次 `clear`；**再开新局不重复触发**；
  4. 关闭游戏进程 → 5s 内 `available=false`（**反向验证**：去掉新鲜度校验必须 FAIL）；
  5. 未启用外部陪玩时，全量 CTest 零回归、无子进程、无端口。

### P2 · 表达力扩展（另立阶段，视需要）

- 选项：扩展 `GameSnapshot`（新增一次性事件通道）或在状态机加「游戏事件」通道；
- 或在 Vstock 侧加 `/ws-bridge` 增量事件（`fill` / `daySettled`）；
- 两者都会动契约或热路径，必须单独评估，不与 P1 混做。

---

## 十一、明确不做（越线即返工）

- 不做内存读取、指针链、注入、反调试、CDP / DOM 抓取；
- 不做第三方商业游戏的通用适配器；
- 不恢复 `Qt6::WebSockets`、不在 C++ 侧手写 WebSocket；
- 不把桥接编译进 WhalePet 产物、不随包分发 Node 或游戏；
- 不让桌宠承担业务判断（游戏规则、评分口径留在游戏侧）；
- 不做 LLM / 联网对话（既有边界不变，`DIALOGUE.md:181-186`）。

---

## 十二、待 owner 裁决

1. **是否修订 EX3 裁决**：允许「自有项目 + 公开接口」的受限外部陪玩回归？范围是否**只限 Vstock**？
2. **桥接归属**：放 Vstock 仓库（推荐）还是 WhalePet `tools/`？
3. **传输**：子进程 stdio（推荐，生命周期可控）还是文件快照（更简单、可手工查看）？
4. **表达力档位**：P1 只做「现有中立契约能表达的 5 种表现」，还是**同步扩展契约**（会动 core 契约 + 状态机 + 语料，成本另计）？

> 上述 4 项确认后，才可按 `docs/README.md` §二 立 `ROADMAP-EXn.md`；未确认前**不写业务代码**。
