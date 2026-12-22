# ROADMAP-EX15 · 受限外部游戏陪玩（Vstock 文件快照 + 文本通道）

> **性质**：扩展阶段（EX）设计 + 实施路线。**G1 门禁产物：本文件经 owner 确认后方可写业务代码。**
> **前置**：可行性评估 [`GAME-BRIDGE-EVAL.md`](GAME-BRIDGE-EVAL.md)；裁决修订见
> [`ARCHITECTURE.md`](ARCHITECTURE.md) 附录 B.7（2026-11-16）。
> **范围红线**：仅**自研游戏**；仅**本地文件快照 + 只读文本**；不做内存读取 / 注入 / CDP / 反调试；
> 不做第三方游戏通用适配。

---

## 1. 用户已确认的四项（2026-11-16）

| # | 决策 | 落地口径 |
|---|---|---|
| 1 | **修订 EX3 裁决**，允许受限陪玩回归 | 仅限自研游戏；本次只接 Vstock 一个；不做通用适配器 |
| 2 | **桥接归属 Vstock**；WhalePet 接受状态反馈 + 对应文本 | 桥接代码 / 文本语料 / 游戏知识全在 Vstock 仓库；WhalePet 只做「读文件 → 校验 → 表现」 |
| 3 | **文件快照**，默认 **30s** 轮询，可调 **5s~300s** | 单文件原子写；桌宠侧独立节拍读取，与 200ms 陪玩采样解耦 |
| 4 | **扩展契约，增强表现**；文案走 Vstock 黑色幽默 + 鲸鱼娘口吻 | 中立契约新增「一次性文本通知」；持续态只切立绘，文本由通知提供 |

---

## 2. 交付物总览

| 编号 | 交付物 | 落位 |
|---|---|---|
| D1 | 文件协议 v1 + 示例夹具 | `docs/EXTERNAL-BRIDGE.md`（新建，两侧共用真源）+ `tests/fixtures/vstock-bridge-v1.json` |
| D2 | `core` 契约扩展：`GameNotice` / `GameSnapshot.notices` / `GameSnapshot.ownText` / `PoseResult.lineText` | `src/core/GameSnapshot.h`、`src/core/PetTypes.h` |
| D3 | 文件读取数据源 `ExternalGameCompanionSource`（节拍 / 校验 / 新鲜度 / 去重） | 新增 `src/viewmodel/ExternalGameCompanionSource.{h,cpp}` |
| D4 | 文本表现通道：`GameCompanionService::noticeReady` → `PetController::presentGameNotice()` → Presenter 直出文本 | `src/viewmodel/GameCompanionService.*`、`src/viewmodel/PetController.*`、`src/viewmodel/PosePresenter.cpp`、`src/core/PetStateMachine.*` |
| D5 | 设置项 + 设置页 + 装配启停 | `SettingsData` / `SettingsRepo` / `SettingsDialog` / `PetWindow::setupGameCompanion` + `syncGameCompanion` + `applySettings` |
| D6 | Vstock 侧桥接（Vstock 仓库） | `tools/pet-bridge/bridge.mjs` + `lines.zh.json` + vitest |
| D7 | 测试与文档 | `tests/test_external_companion.cpp`（新目标）、`CONTEXT-API.md` 口径、`SETTINGS.md`、`README.md` 索引 |

**先 WhalePet 后 Vstock**：D1→D2→D3→D4→D5 完成后，用**手工夹具文件**即可联调，再写 D6 真实桥接。

---

## 3. 文件协议 v1（唯一真源：`docs/EXTERNAL-BRIDGE.md`）

### 3.1 位置与写入方式

- 路径：设置项 `external_companion_path` 指定；默认建议 `<WhalePet 数据目录>/bridge/vstock.json`。
- 写入：桥接进程写 `vstock.json.tmp` → `fsync`（可选）→ `rename` 覆盖目标（同目录，原子替换）。
- 编码：UTF-8 **无 BOM**；读取端容忍并剥离 BOM（`P-101` 教训）。
- 上限：单文件 **256 KiB**；超出即判「不可用」，**不截断解析**。

### 3.2 结构

```json
{
  "schema": 1,
  "source": "vstock",
  "ts": 1791380411550,
  "heartbeat": true,
  "state": {
    "sessionId": "2026-11-16T09:30:00Z-ab12",
    "running": true,
    "finished": false,
    "won": false,
    "level": 2,
    "progressDone": 12,
    "progressTotal": 30,
    "score": 1032,
    "danger": false,
    "ownText": true,
    "detail": {
      "mode": "SHORT_30D", "speed": 6, "paused": false,
      "equityCents": 10423000, "marginLevelPpm": 2450000, "grade": "B"
    }
  },
  "notices": [
    {
      "seq": 41,
      "id": "fill-20261116-0007",
      "kind": "order.filled",
      "tone": "tease",
      "text": "成交了。手续费已经先行一步，替您把利润送走了。",
      "at": 1791380409000,
      "ttlMs": 120000
    }
  ]
}
```

### 3.3 字段与校验矩阵（桌宠侧）

| 字段 | 规则 | 违规处理 |
|---|---|---|
| `schema` | 必须 `== 1` | 整帧不可用（`available=false` + 日志一行，不刷屏） |
| `source` | 必须 `== "vstock"`（本阶段唯一合法值） | 整帧不可用 |
| `ts` | 桥接**写文件时刻**（墙钟 ms）；不得用游戏内 `at` | 缺失 / 非数值 → 不可用 |
| `state.running/finished/won/danger/ownText` | 布尔；缺失取 `false` | — |
| `state.level / progressDone / progressTotal / score` | 数值经 `isfinite` + 夹取到 `[-1e9, 1e9]` 后转 int | 非法 → 取 0（不崩溃，`P-058`） |
| `state.sessionId` | 字符串 ≤ 64；变化即视为**新局**（重置去重与边沿） | 缺失 → 保留旧值 |
| `notices[]` | 数组，最多 **8** 条；按 `seq` 升序 | 超限只取最大的 8 条 |
| `notices[].seq` | 非负整数，单局单调递增 | 非递增条目丢弃 |
| `notices[].text` | 去首尾空白、控制字符→空格、连续空白折叠、≤ **120** 字（超长截断加 `…`） | 空文本条目丢弃 |
| `notices[].ttlMs` | 夹取到 `[3000, 300000]`；缺失取 120000 | — |
| `notices[].tone` | 白名单，见 §5 | 未知 → `normal` |
| `notices[].at` | 墙钟 ms；`at + ttlMs < now` 视为过期 | 丢弃 |

### 3.4 新鲜度（`P-090` 的硬约束）

```
staleAfterMs = clamp(2 × pollSeconds × 1000, 15_000, 900_000)
now - ts > staleAfterMs  ⇒  available = false（原因含偏差毫秒数）
```

- **默认 30s → 判死 60s**；调到 5s → 判死 15s；调到 300s → 判死 600s。
- 游戏暂停时桥接**仍按 ≤5s 心跳刷新 `ts`**（文件可只在有变化时重写，但暂停超 60s 时必须补写一次心跳），
  否则「游戏在、只是暂停」会被判死。
- 反向验证必须有：把新鲜度校验去掉 → 对应用例必须 FAIL。

### 3.5 事件（notices）的语义

- **一次性**：桌宠按 `(sessionId, seq)` 去重，只显示一次；重启桌宠后允许重放**未过期**的通知（最多 1 条/轮询）。
- **限流**：两次显示间隔 ≥ **10s**；每次轮询最多显示 **1** 条（其余按 `seq` 丢弃，不排队堆积）。
- **静默场景**：`specialScene != 0`（静默陪伴）或面板打开（`setSuppressed(true)`）时**不显示**，直接丢弃。
- **夜间**：属「用户主动在玩」，允许显示（与 `presentGame` 同口径，不受深夜静默限制）。
- **桥接侧义务**：因 30s 轮询会跨过事件发生时刻，桥接必须维护**最近 8 条未过期通知的环形缓冲**，
  并在每次写文件时带上（而不是只写「本次新增」），否则两次轮询之间的成交/爆仓会被漏掉。

---

## 4. WhalePet 侧契约扩展（全部为**加法**）

### 4.1 `core::GameSnapshot`（`src/core/GameSnapshot.h`）

```cpp
struct GameNotice {
    int seq = 0;
    std::string id;        // 诊断用，可空
    std::string kind;      // 桥接自定义（order.filled / liquidation …），桌宠不解释
    std::string tone;      // 表现语气，白名单见 §5
    std::string text;      // 已净化的展示文本（≤120 字）
    std::int64_t atMs = 0;
    std::int64_t ttlMs = 0;
};

struct GameSnapshot {
    // …既有字段保持不变…
    bool ownText = false;                  // true = 持续态只切立绘，文本由 notices 提供
    std::vector<GameNotice> notices;        // 默认空；小游戏不填 → 既有路径零变化
};
```

- `available=false` 时 `notices` 一律忽略（不伪造）。
- `ownText` 只对**外部源**为 true；四个小游戏不设置，行为与 EX4 完全一致。

### 4.2 `core::PoseResult` + 状态机（文本直出）

```cpp
struct PoseResult {
    // …既有字段…
    std::string lineText; // 非空 ⇒ Presenter 直接用该文本，跳过 LineTable::pick
};
```

- `PetStateMachine::speak()` 增加可选参数 `const std::string &lineText = {}`（默认空，既有调用零改动）；
  另提供 `speakText()` 便捷入口供 `PetController` 使用。
- `PetStateMachine` 的 `GameStateChanged` 分支：新增 `Event.gameOwnText`（默认 false）；
  为 true 时**只切立绘、不取 `game.normal` / `game.danger` 台词**（避免与通知文本重复）。
- `PosePresenter::present()`：`result.lineText` 非空时直接用它；语音仍按 `SHA1(text)` 查扩展包，
  **查不到就静默**（`VOICE.md` 既有降级口径，不联网合成）。

### 4.3 服务与控制器

```cpp
// GameCompanionService：新增信号（每条最多一次）
void companionNotice(const core::GameNotice &notice, qint64 nowMs);

// PetController：新增入口
void presentGameNotice(const QString &tone, const QString &text, int ttlMs);
```

- `GameCompanionService::onSnapshot()` 在完成 mood/里程碑上报后，按 §3.5 的限流规则发出未处理通知。
- `PetController::presentGameNotice()` 内部：`tone → pose` 查表 → `m_sm.speakText(pose, text, ttl, ...)`
  → `m_presenter->present()`；`ttl` 取 `GameNotice.ttlMs`（夹取后）。
- 去重状态（`sessionId` + `lastSeq` + `lastNoticeAtMs`）由 **Service** 持有，`stop()` 时复位。

---

## 5. 语气 → 立绘映射（`core` 纯函数，白名单）

新增 `core/GameNoticeRules.{h,cpp}`（零 Qt）：`const char *gameNoticePose(const std::string &tone)`。

| tone | 语义 | 立绘（既有资产） | 典型 kind |
|---|---|---|---|
| `normal` | 平常 | `game-happy` | `session.start` / `day.settled` |
| `tease` | 调侃 | `meme-smug` | `order.filled` |
| `mock` | 风凉话 | `meme-sike` | `overtrade` / `loss.streak` |
| `danger` | 警示 | `meme-shock` | `margin.warn` |
| `broke` | 爆仓 / 归零 | `meme-broke` | `liquidation` |
| `console` | 苦笑安慰 | `meme-smile-pain` | `order.rejected` |
| `cry` | 大哭 | `meme-cry` | `settle.lose` |
| `celebrate` | 庆祝 | `work-celebrate` | `settle.win` |

- **不做**允许桥接直传立绘名（防止非法 pose / 绕过资产门禁）；`tone` 白名单之外一律回落 `normal`。

---

## 6. 文本规范（Vstock 侧编写；WhalePet 只做净化与显示）

**口吻**：鲸鱼娘第一人称，称玩家「主人」；黑色幽默 = 对亏损/手续费/追高/踏空自嘲与冷吐槽，
**不嘲讽玩家本人**，不做人身评价。

**硬约束**（与 Vstock 合规口径一致）：

- 不出现「稳赚 / 必涨 / 荐股 / 抄底必涨 / 保本」等承诺性词；
- 不出现真实标的名（用「它 / 这只票 / 那位老师」）；
- 不给操作指令（不说「快卖 / 加仓」），只描述与吐槽；
- 单条 **≤ 120 字**，一句为主，最多两句；不用换行；
- 每条 `kind` 至少 3 个变体，避免同一局重复同一句（随机在桥接侧完成）。

**示例（首批 12 类，建议 3~5 变体/类）**：

| kind | 示例 |
|---|---|
| `session.start` | 「开盘了。主人今天打算把工资交给哪位老师？」 |
| `day.settled` | 「又收盘了。今天唯一稳定上涨的，是您的持仓焦虑。」 |
| `order.filled` | 「成交了。手续费已经先行一步，替您把利润送走了。」 |
| `order.rejected` | 「单子被拒了。它可能也觉得这个价格不太礼貌。」 |
| `margin.warn` | 「风险度掉到 98% 了。救生圈我放在桌边了，您自便。」 |
| `margin.recover` | 「风险度回来了。刚才那口气，我们一起咽下去。」 |
| `liquidation` | 「爆仓了。鲸鱼娘帮您把眼泪折算成手续费了，一分没少。」 |
| `overtrade` | 「今天第 12 笔了。券商没送锦旗，手续费在鼓掌。」 |
| `loss.streak` | 「连亏三笔。要不先喝口水，让账户和心情都冷静一下？」 |
| `settle.win` | 「S 级！不过这是模拟盘，发朋友圈记得打码。」 |
| `settle.lose` | 「这一局，市场给您上了一课，我负责递纸巾。」 |
| `idle` | 「十分钟没动了。是行情太无聊，还是您在等它道歉？」 |

> 文本语料放 Vstock 仓库（建议 `tools/pet-bridge/lines.zh.json`），**不进 WhalePet 语料库**：
> 它属于「外部源自带文本」，与 `CORPUS.md` 的自有语料是两条链路，避免两处维护同一句话。

---

## 7. 设置项（4 处同步，`SETTINGS.md` 口径）

| 键 | 类型 / 默认 | 说明 |
|---|---|---|
| `external_companion_enabled` | bool / **false** | 总开关；关闭时不读文件、不建源、零开销 |
| `external_companion_path` | string / 空 | 快照文件绝对路径；空 → 视为未配置（不报错） |
| `external_companion_poll_seconds` | int / **30** | 夹取 `[5, 300]`；越界按边界值 |
| `external_companion_show_notices` | bool / **true** | 文本通知开关（只显示立绘 / 完全静音两档需求） |

设置页（「内容与服务」页新增「外部游戏陪玩」组）：

- 开关、路径选择（`QFileDialog`）、轮询秒数（`QSpinBox` 5~300）、通知开关；
- **只读状态行**：最近读取时间 / 是否新鲜 / `sessionId` / 已收通知数 / 最近一次失败原因
  （不伪造；未启用显示「未启用」）。

装配：
- `setupGameCompanion()` 工厂改为**复合优先级**：可见小游戏（EX4）→ 外部源（启用且路径非空）→ `false`。
- `syncGameCompanion()` 启停条件追加「`external_companion_enabled` 且路径非空」；
  关闭时 `stop()` 并断开文件读取（零开销）。
- `applySettings()` 即时生效：开关 / 路径 / 间隔变化 → `stop()` → `start()`（幂等，`P-089` 教训）。

---

## 8. 测试计划（`tests/test_external_companion.cpp`，新 CTest 目标）

> 纯函数 + 夹具文件驱动，**CI 不依赖 Node、不依赖 Vstock**。

| 组 | 用例（≥ 12） |
|---|---|
| 解析 | 合法帧全字段；缺 `detail`；未知字段忽略；`schema` 非 1 → 不可用；`source` 非 vstock → 不可用；BOM 容忍 |
| 数值 | `NaN` / `±Inf` / `1e30` / 负数 → 夹取不崩溃（`P-058`）；`level/progress` 语义映射 |
| 新鲜度 | `ts` 在窗口内可用；超窗口不可用且原因含偏差；**去掉校验必须 FAIL**（反向验证） |
| 事件 | `seq` 去重（两轮只出一次）；`sessionId` 变化后重放；过期丢弃；`ttlMs` 夹取；文本净化（控制字符 / 超长 / 空白折叠）；`tone` 未知回落 `normal` |
| 限流 | 间隔 < 10s 的第二条不显示；单轮超过 1 条只显示首条；静默场景不显示 |
| 表现 | `ownText=true` 时 mood 变化**不产生** `game.*` 台词（断言 `lineKey` 为空）；通知经 `PoseResult.lineText` 直出；小游戏路径 `lineText` 恒空（零回归） |
| 失效 | 文件不存在 / 被删除 / 被替换为目录 → `available=false` + 不崩；恢复后自动可用 |

**反向验证（必须做，逐条还原）**：

1. 注释新鲜度比较 → 陈旧用例 FAIL；
2. 去掉 `seq` 去重 → 重复显示用例 FAIL；
3. `ownText` 传 false → 「不重复播报」用例 FAIL；
4. 允许直传 pose → 白名单用例 FAIL。

---

## 9. A1~A6 验收

| # | 验收项 | 通过条件 |
|---|---|---|
| A1 | 构建 | Debug / Release 退出码 **0**，无新增警告（本阶段新增源文件全部进 `cmake/Libraries.cmake`） |
| A2 | 测试 | Debug / Release CTest **全绿**（新增 `test_external_companion`；既有 46 项零回归、断言未删未放宽） |
| A3 | 功能 | 手工夹具 + 真实 Vstock 两轮联调：正常态 / 危险态 / 爆仓通知 / 结算庆祝 / 关游戏 60s 内降级 |
| A4 | 零回归 | 未启用时无文件读取、无新定时器；小游戏陪玩、上下文投影、语音、语料链路行为不变 |
| A5 | 文档 | 协议 v1 文档、`CONTEXT-API.md`（`context.gameState` 语义）、`SETTINGS.md`、`README.md` 索引、`pitfalls/`（无踩坑须写明原因）同轮更新 |
| A6 | 目视 | owner 复验：文本语气 / 立绘匹配 / 通知节奏（不刷屏） / 30s 轮询的可接受延迟 |

---

## 10. 风险与既定缓解

| # | 风险 | 缓解 |
|---|---|---|
| R-1 | 30s 轮询导致通知延迟（最坏 ~30s） | 桥接用 `at` 保留事件时间；默认 30s 但设置页提示「追求即时反馈可调 5~10s」；接受「延迟吐槽」的观感 |
| R-2 | 陈旧数据（游戏退出仍显示在玩） | §3.4 双倍窗口 + 心跳 + 反向验证 |
| R-3 | 文件写到一半被读到 | 原子 rename；读取端「解析失败即本轮不可用」，不缓存半帧 |
| R-4 | 重复/刷屏 | `(sessionId, seq)` 去重 + 10s 间隔 + 单轮 1 条 + `suppress` / 静默场景丢弃 |
| R-5 | 文本越界（超长 / 控制字符 / 空） | §3.3 净化规则，全部在解析层完成，Presenter 不再二次处理 |
| R-6 | 语音缺条目 | `SHA1(text)` 查不到即静默（既有口径），不联网、不报错 |
| R-7 | 契约扩展影响小游戏 | 全部加法 + 默认值；`test_minigame_companion` 全量回归 + `lineText` 恒空断言 |
| R-8 | 崩溃 | 任何 0xC0000409 / 0xC0000005 立即停止构建与复现，按 `README.md` §六交回 owner（AI 不自行调试） |

---

## 11. 明确不做

- 不做第三方游戏适配、不做内存读取 / 指针链 / 注入 / CDP / 反调试；
- 不做网络传输（桥接与桌宠只经本地文件）、不恢复 `Qt6::WebSockets`；
- 不让桥接直传 pose / 直接改养成数值 / 直接写数据库；
- 不做 LLM 生成文本、不做在线 TTS；通知文本不自动进语音扩展包；
- 不做「实时逐笔」（<5s）承诺；需要时可另立阶段调低轮询或改传输。

---

## 12. 实施顺序（确认后执行）

| 里程碑 | 内容 | 验收 |
|---|---|---|
| M1 | `docs/EXTERNAL-BRIDGE.md` 协议 v1 + 夹具 JSON | 文档自洽、字段与 §3.3 一致 |
| M2 | D2 契约扩展 + `GameNoticeRules` + 单测 | core 单测绿；小游戏零回归 |
| M3 | D3 文件源（解析 / 新鲜度 / 去重） | `test_external_companion` 前 4 组绿 |
| M4 | D4 文本通道 + 限流 + 静默门控 | 表现组与限流组绿 |
| M5 | D5 设置与装配 + 手工夹具联调 | A3 夹具轮通过 |
| M6 | D6 Vstock 桥接 + 真实联调 | A3 真实轮 + A6 目视 |

> **三个默认值（2026-11-16 随四项裁决一并确认）**：① 默认路径 `<数据目录>/bridge/vstock.json`；
> ② 通知限流「≥10s、单轮 1 条、文本 ≤120 字」；③ 持续态只切立绘（`ownText=true`，不再播 `game.*` 台词）。

---

## 13. 实施记录（2026-11-16，M1~M6 完成）

### 13.1 交付对照

| 里程碑 | 状态 | 落位 |
|---|---|---|
| M1 协议 + 夹具 | ✅ | `docs/EXTERNAL-BRIDGE.md`、`tests/fixtures/vstock-bridge-v1.json` |
| M2 契约扩展 + 语气规则 | ✅ | `core/GameSnapshot.{h}`（`GameNotice` / `sessionId` / `ownText` / `notices`）、`core/PetTypes.h`（`PoseResult.lineText`、`Event.gameOwnText`）、`core/GameNoticeRules.{h,cpp}`、`core/GameState.h`（`GameSample.ownText`） |
| M3 文件源 + 复合源 | ✅ | `viewmodel/ExternalGameCompanionSource.{h,cpp}`、`viewmodel/CompositeCompanionSource.{h,cpp}` |
| M4 文本通道 | ✅ | `GameCompanionService::companionNotice`（去重 / 限流 / 开关）、`PetController::presentGameNotice`、`PetStateMachine::speak(..., lineText)`、`PosePresenter` 直出 |
| M5 设置与装配 | ✅ | 4 个 `json_ext` 键 + 设置页「内容与服务」页新增「外部游戏陪玩」组 + `PetWindow::applyExternalCompanionSettings` / 状态行 |
| M6 Vstock 桥接 | ✅ | Vstock 仓库 `tools/pet-bridge/bridge.mjs` + `lines.zh.json` + README + 根脚本 `pet-bridge` |

### 13.2 验证结果

- **A1 构建**：Debug / Release 退出码各 **0**（VS 2026 生成器，复用既有 `build/`；`build.ps1` 未另建目录）。
- **A2 测试**：Debug / Release CTest 各 **47/47 通过**（新增 `test_external_companion` 20 例；既有 46 项零回归）。
- **A3 功能**：夹具帧与 `--once` 桥接（无游戏 → `reachable=false`）已验证；**真实 Vstock 联调待 A6 目视**。
- **A4 零回归**：未启用外部陪玩时不读文件、不建源；小游戏陪玩 / 上下文投影 / 语音 / 语料链路未改动判定口径。
- **A5 文档**：协议、`SETTINGS.md`、`CONTEXT-API.md`、`TESTING.md`、`README.md`（根与 docs 索引）、本文件同轮更新；
  踩坑见 `docs/pitfalls/ex15/`（2 条，均为用例侧 / 新代码自检问题，非产品缺陷）。
- **A6 目视**：**待 owner 复验**（文本语气 / 立绘匹配 / 通知节奏 / 30s 轮询延迟可接受度）。

### 13.3 反向验证（逐条临时破坏 → FAIL → 还原 → PASS）

| # | 破坏点 | 失败用例 | 结论 |
|---|---|---|---|
| 1 | 新鲜度比较放宽 1000 倍 | `rejectsStaleAndFuture` | ✅ 断言非永真 |
| 2 | 关闭 `(sessionId, seq)` 去重 | `serviceRateLimitsAndHonorsDisabled` | ✅ |
| 3 | 忽略 `ownText`（里程碑仍取 `game.*`） | `ownTextSuppressesMilestoneScene` | ✅ |
| 4 | 语气映射绕过立绘白名单 | `toneWhitelistUsesExistingPoses` | ✅ |

### 13.4 实施中的两处修正（记录备查）

1. **复合源语义**：初版「首个返回 true 即停」会让「首个来源提供了 `available=false`」挡住后续外部源；
   改为**可用优先**（记住首个不可用读数作兜底，继续询问后续来源）。由 `compositePrefersFirstProvider` 守住。
2. **测试字符串转义**：C++ `\x` 转义贪婪（`"a\x01\x02b"` 中 `\x02b` 被解析成 `+`），
   用例改为分段字面量；属用例侧问题，产品代码未改。见 `docs/pitfalls/ex15/P-127`。
