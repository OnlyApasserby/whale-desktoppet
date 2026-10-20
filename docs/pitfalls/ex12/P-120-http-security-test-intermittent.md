# P-120 `test_context_http_security` 偶发失败（未复现，登记观察）

| 字段 | 取值 |
|---|---|
| 阶段 | EX12 优化收口 |
| 模块 | `tests/test_context_http_security.cpp` / `contextapi/transport/LocalHttpTransport` |
| 报错分层 | test |
| 严重度 | minor（**未定位**，非本轮改动面） |
| 原始编号 | TRAP-EX12-003 |

## 1. 现象（可复现步骤）

1. 本轮改动（日志模块 / M9 埋点 / schema v2 / A2·A4）完成后，`cmake --build build --config Debug --parallel` 成功；
2. 跑全量回归 `ctest --test-dir build -C Debug --output-on-failure --timeout 120`：

```
98% tests passed, 1 tests failed out of 43
The following tests FAILED:
    29 - test_context_http_security (Failed)
```

3. `build/Testing/Temporary/LastTest.log` 只有：

```
Command: "F:/develop/desktoppet/build/Debug/test_context_http_security.exe" "-o" "-,txt"
Test Failed.
"test_context_http_security" time elapsed: 00:00:09
```

**无断言明细**（`-o -,txt` 的输出未被 CTest 收进日志，与 `P-072` 同源），也**没有**进程崩溃痕迹。

## 2. 原因分析

- 该用例 4 项独立复跑全部通过：`11 passed, 0 failed`，耗时 3.7–4.0 s；随后全量复跑 43/43 通过；
- 失败那次耗时 **9 s**（≈ 正常值的 2.4 倍），符合「等待某次 socket 连接/读取超时」的特征
  （用例里 `connectTo(port, 3000)` 超时为 3 s，累计两次超时即接近 9 s）；
- 端口不是固定值：`transport.start(0)` 取临时端口，因此**不是端口冲突**；
- 本轮改动全部与 contextapi / 网络无关（`AppLog` / `PoseLibrary` 计数 / `Schema` DDL / `PoseView` 定时器 / 拖动合并），
  时间上只是「碰上了」。

**结论**：**未定位的时序/环境敏感用例**（疑似本机瞬时 IO 或安全软件干扰），不是本轮改动引入。
按 `debug` 纪律**不做**「加大超时 / 加 QSKIP / 删断言」的掩盖处理，如实登记为观察项。

## 3. 解决方案

本轮**不修复**（无根因）。处置：

1. 复跑确认非回归：全量 43/43 通过、该用例单独 4 连通过（3.7 / 3.8 / 3.9 / 4.0 s）；
2. 登记本条目，并在 `docs/pitfalls/index.md` 的 EX12 导航中标注「观察」；
3. 若后续再次复现（尤其耗时显著 > 4 s 且能拿到断言明细），按 `debug` 闭环：先让 CTest 输出落到文件
   （直接跑 exe `-o <file>,txt`）再定位，不在无证据时改代码。

## 4. 预防措施

- **UI/网络类用例失败时，先看耗时**：耗时接近「超时阈值 × 次数」通常意味着等待而非逻辑错误；
- **失败必须拿到断言原文**才算进入定位阶段：CTest 吞输出（`P-072`）时直接跑测试二进制并 `-o <file>,txt`；
- 偶发性用例的处置只有两种合法结局：**定位后修**，或**登记为观察项并保留证据**；
  不允许用调大超时或跳过让报表变绿。
