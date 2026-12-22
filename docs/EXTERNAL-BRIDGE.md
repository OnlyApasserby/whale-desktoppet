# 外部游戏桥接 · 文件快照协议 v1

> **唯一真源**：WhalePet 与游戏侧桥接共同遵守本文件的字段与校验规则。
> 设计背景见 [`ROADMAP-EX15.md`](ROADMAP-EX15.md)，取证见 [`GAME-BRIDGE-EVAL.md`](GAME-BRIDGE-EVAL.md)。
>
> 范围：**仅自研游戏**（当前唯一合法 `source` 为 `vstock`）。不做内存读取 / 注入 / CDP / 网络传输。

---

## 1. 文件

| 项 | 约定 |
|---|---|
| 路径 | WhalePet 设置项 `external_companion_path`；留空时默认 `<数据目录>/bridge/vstock.json` |
| 写入 | 桥接进程写 `*.tmp` → `fs.rename` 覆盖（同目录原子替换） |
| 编码 | UTF-8 **无 BOM**；读取端容忍并剥离 BOM |
| 上限 | **256 KiB**；超出判「不可用」，**不截断解析** |
| 读取节拍 | WhalePet 侧 `external_companion_poll_seconds`（默认 **30**，范围 **5–300**） |
| 桥接写盘 | 建议 ≤5s 一次（有变化或心跳），保证 `ts` 新鲜 |

## 2. 结构

```json
{
  "schema": 1,
  "source": "vstock",
  "ts": 1791380411550,
  "heartbeat": true,
  "reachable": true,
  "state": {
    "sessionId": "2026-11-16T09:30:00Z-ab12",
    "running": true,
    "finished": false,
    "won": false,
    "ownText": true,
    "level": 2,
    "progressDone": 12,
    "progressTotal": 30,
    "score": 1032,
    "danger": false,
    "detail": { "mode": "SHORT_30D", "speed": 6, "paused": false }
  },
  "notices": [
    {
      "seq": 41,
      "id": "trade-41",
      "kind": "trade.filled",
      "tone": "tease",
      "text": "成交了。手续费已经先行一步，替您把利润送走了。",
      "at": 1791380409000,
      "ttlMs": 120000
    }
  ]
}
```

- `ts` **必须是桥接写文件的墙钟毫秒**，不得使用游戏内时间（否则游戏暂停会被判成「已退出」）。
- `detail` 仅供诊断，WhalePet **不解析**（未知字段一律忽略）。
- `notices` 是**一次性文本**；持续态（mood）只切立绘，不播本地 `game.*` 台词（`ownText=true`）。

## 3. 校验矩阵（WhalePet 侧）

| 字段 | 规则 | 违规处理 |
|---|---|---|
| `schema` | 必须 `== 1` | 整帧不可用 |
| `source` | 必须 `== "vstock"` | 整帧不可用 |
| `ts` | 数值；`now - ts ≤ staleAfterMs` 且 `ts ≤ now + 5000` | 整帧不可用（原因含偏差毫秒） |
| `reachable` | 可选布尔，默认 `true`；`false` 表示桥接活着但**连不上游戏** | 整帧不可用（立即退出陪玩态），`notices` 一并忽略 |
| `state.running/finished/won/danger/ownText` | 布尔，缺失取 `false` | — |
| `state.level/progressDone/progressTotal/score` | 有限数值；夹取到 `[-1e9, 1e9]` 取整 | 非法取 0 |
| `state.sessionId` | 字符串 ≤64；变化即「新局」 | 缺失保留旧值 |
| `notices` | 数组，最多 **8** 条 | 只取 `seq` 最大的 8 条 |
| `notices[].seq` | 非负整数，单局单调递增 | 非递增丢弃 |
| `notices[].text` | 去首尾空白 / 控制字符→空格 / 折叠空白 / ≤ **120** 字（超长截断加 `…`） | 空文本丢弃 |
| `notices[].ttlMs` | 夹取 `[3000, 300000]`；缺失 120000 | — |
| `notices[].tone` | 白名单：`normal` / `tease` / `mock` / `danger` / `broke` / `console` / `cry` / `celebrate` | 未知回落 `normal` |
| `notices[].at` | 墙钟 ms；`at + ttlMs < now` 过期 | 丢弃 |

**新鲜度窗口**：

```
staleAfterMs = clamp(2 × pollSeconds × 1000, 15_000, 900_000)
```

即默认 30s → 60s 判死；5s → 15s；300s → 600s。

## 4. 通知（notices）语义

- **一次性**：按 `(sessionId, seq)` 去重；同一 `seq` 只显示一次。
- **限流**：两次显示间隔 ≥ **10s**；每次轮询最多显示 **1** 条；超出的按 `seq` 丢弃，不排队。
- **静默**：`specialScene != 0`（静默陪伴）或设置面板打开时不显示。
- **桥接义务**：因轮询可能跨过事件发生时刻，桥接必须保留**最近 8 条未过期通知**的环形缓冲，
  每次写盘都带上，而不是只写「本次新增」。

## 5. 立绘映射（WhalePet 侧白名单）

| tone | 立绘 | 用途 |
|---|---|---|
| `normal` | `game-happy` | 开盘 / 收盘 / 日常 |
| `tease` | `meme-smug` | 成交 / 小赚 |
| `mock` | `meme-sike` | 过度交易 / 连亏吐槽 |
| `danger` | `meme-shock` | 保证金预警 |
| `broke` | `meme-broke` | 爆仓 / 强平 |
| `console` | `meme-smile-pain` | 拒单 / 苦笑安慰 |
| `cry` | `meme-cry` | 结算亏损 |
| `celebrate` | `work-celebrate` | 结算盈利 |

桥接**不得**直传立绘名；未知 `tone` 一律按 `normal`。

## 6. 文本规范（游戏侧编写）

- 鲸鱼娘第一人称，称玩家「主人」；黑色幽默针对**行情与手续费**，不针对玩家本人。
- 禁用承诺性词：稳赚 / 必涨 / 荐股 / 抄底必涨 / 保本；不出现真实标的名；不给操作指令。
- 单条 ≤120 字，一句为主，最多两句；不用换行；每类 ≥3 个变体，桥接侧随机且避免连续重复。

## 7. 兼容与演进

- 新增字段一律**可选**，读取端忽略未知字段；删除 / 改义字段必须提升 `schema`。
- WhalePet 只认 `schema == 1`；桥接升级时先写 `schema: 1` 兼容帧，再考虑 v2。
