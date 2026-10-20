# P-117 帧时长边界用例的期望值算错（EX11 房间）

| 字段 | 取值 |
|---|---|
| 阶段 | EX11 房间 |
| 模块 | `src/core/SpriteClip.h`（被测） / `tests/test_room.cpp`（用例） |
| 报错分层 | test |
| 严重度 | minor |
| 原始编号 | TRAP-EX11-001 |

## 1. 现象（可复现步骤）

1. 新增 `tests/test_room.cpp`，其中 `frameIndexRespectsDurationsAndLoops()` 用素材真实 idle 时序
   `{280, 110, 110, 140, 140, 320}` 断言 `spriteFrameAt(idle, 6, 500) == 2`；
2. `cmake --build build --config Debug --target test_room` 成功；
3. 运行 `test_room.exe -o <file>,txt` → **FAIL**：

```
FAIL!  : RoomTest::frameIndexRespectsDurationsAndLoops() Compared values are not the same
   Actual   (spriteFrameAt(idle, 6, 500)): 3
   Expected (2)                          : 2
F:\develop\desktoppet\tests\test_room.cpp(142) : failure location
Totals: 11 passed, 1 failed
```

同一用例里 `spriteFrameAt(idle, 6, 1100) == 5` 也是错的（周期总和恰为 1100ms，应循环回 0）。

## 2. 原因分析

- 实现语义是「`t < 该帧累计边界` 时归属当前帧」，即**正好落在边界时刻属于下一帧**；
- idle 的累计边界为 280 / 390 / **500** / 640 / 780 / 1100，因此 `t=500` 是第 4 帧（索引 3）的起点；
- 我在写期望值时按「帧耗时段」心算（280+110+110=500 就以为是第 3 帧的结束），把**边界归属**反了；
- 另外没有注意总时长 1100ms 恰好等于最后一次断言的时间点，导致「末帧停留」与「循环回首帧」混淆。

**不是产品代码缺陷**：`core::SpriteClip` 行为与文档（`docs/ROOM.md` §4）一致，用例期望值才是错的。
处置方式是**修正期望值并补齐边界用例**，不是放宽条件或删断言。

## 3. 解决方案

1. 在用例里把累计边界写成注释：`280 / 390 / 500 / 640 / 780 / 1100`；
2. 边界两侧都断言，避免再次「心算跨界」：
   - `t=279 → 0`、`t=280 → 1`
   - `t=499 → 2`、`t=500 → 3`（边界归下一帧）
   - `t=1099 → 5`（末帧停留）、`t=1100 → 0`（循环）
3. 重跑：`Totals: 12 passed, 0 failed`；全量 CTest 除文档门禁外零回归。

## 4. 预防措施

- **边界类用例必须先列出累计边界再写断言**：时间/区间类断言一律在用例注释里写出「各段边界值」，禁止只写一个中间时刻；
- 断言要覆盖「边界 − 1 / 边界 / 周期结束 / 周期结束 + 1」四类点，避免把「末帧停留」和「循环」混为一谈；
- 帧时长表来自素材 `manifest.json`，改素材需同步改用例（本文件已把真实时序写进用例，便于对照）；
- 与 `docs/ROOM.md` §4 的语义描述保持单一真源：语义改动必须先改文档再改用例。
