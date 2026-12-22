# P-123 新增测试目标未同轮更新「当前测试目标数」，`test_docs_consistency` 失败

| 字段 | 取值 |
|---|---|
| 阶段 | EX13 资源生命周期治理 |
| 模块 | `cmake/Tests.cmake` ↔ `docs/README.md` §二.6 |
| 报错分层 | test |
| 严重度 | minor |
| 原始编号 | TRAP-EX13-002 |

## 1. 现象（可复现步骤）

1. 在 `cmake/Tests.cmake` 注册两个新目标：`test_single_instance`、`test_room_residency`；
2. `cmake --build build --config Debug` 成功（目标总数 43 → 45，CTest 列表已包含新目标）；
3. `ctest --test-dir build -C Debug --output-on-failure --timeout 120` 结果：

```
42/45 Test #42: test_docs_consistency ............***Failed    0.27 sec
98% tests passed, 1 tests failed out of 45
The following tests FAILED:
	 42 - test_docs_consistency (Failed)
```

4. 失败点：`docs/README.md` 的「当前测试目标数：**43 个**」与 `cmake/Tests.cmake` + `cmake/PluginExamples.cmake`
   中 `add_test(NAME …)` 的实际计数（45）不一致。

## 2. 原因分析

- 「当前测试目标数」是 `test_docs_consistency` 的**硬断言源**（`docs/README.md` §二.6 原文已写明
  「该数字由 `test_docs_consistency` 断言；新增测试目标必须同轮更新本行」）；
- 本轮先改代码与 `Tests.cmake`、再全量跑 CTest，属于「先实现后补文档」的顺序，门禁因此先红；
- 该门禁的价值恰在于此：它把「文档计数」与「构建真源」绑死，避免发布说明里的目标数长期漂移。

## 3. 解决方案

把 `docs/README.md` §二.6 改为 45，并**注明变化来源**（便于下次追溯）：

```markdown
6. **当前测试目标数**：**45 个**（真源 = `cmake/Tests.cmake` 与 `cmake/PluginExamples.cmake` 的 `add_test(NAME …)` 计数…）
   - EX13（2026-10-21）新增 `test_single_instance`（单实例门）与 `test_room_residency`（房间图集空闲释放）：43 → **45**。
```

复跑：`ctest -C Debug -R "test_docs_consistency|test_single_instance|test_room_residency"` → 3/3 通过；
随后全量 Debug 45/45、Release 45/45。

## 4. 预防措施

- **新增 / 删除测试目标时，`docs/README.md` §二.6 与 `cmake/Tests.cmake` 必须在同一轮改动**，
  不要等 CTest 报红再补；
- 只跑 `ctest -R <新目标>` **不足以**发现这类问题（新目标本身往往是通过的），
  验收必须包含一次**全量** CTest（Debug + Release）；
- 同类硬断言还有：立绘数「合计 N 张」、问答「N 题 / M 条回答」、立绘池「按题立绘池（N 条）」，
  改动相关资源时同样视为「同一轮」。
