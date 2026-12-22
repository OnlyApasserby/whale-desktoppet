# P-128 · 复合数据源「首个返回 true 即停」让不可用来源挡住后续来源

- **模块**：`src/viewmodel/CompositeCompanionSource.cpp`（EX15）
- **报错分层**：test（新代码自检用例失败，交付前修正）
- **严重度**：major（若漏检，会让「小游戏不可用」永久挡住外部陪玩）

## 现象（可复现步骤 / 报错原文）

`test_external_companion::compositePrefersFirstProvider` 首次实现后失败：

```
FAIL!  : ExternalCompanionTest::compositePrefersFirstProvider() 'out.available' returned FALSE. ()
```

测试构造两个来源：第一个返回 `available=false`（例如小游戏窗口存在但未开局），
第二个返回可用的外部快照；期望取第二个。

## 根因

`IGameCompanionSource::readSnapshot()` 的契约是「返回 true = 已按中立契约填充 out」，
并不保证 `out.available == true`。初版复合源把「首个返回 true」直接当成最终结果，
于是「提供了读数但不可用」的来源会短路后续来源。

## 解决或规避

- 改为**可用优先**：逐个询问；遇到 `available=true` 立即返回；遇到 `available=false`
  只记住首个作为兜底，继续询问后续来源；全部走完仍无可用者时返回兜底（或 false）。
- 回归守卫：`test_external_companion::compositePrefersFirstProvider`（反向验证：恢复旧的
  「首个 true 即停」实现 → 该用例 FAIL）。

## 影响与关联文档

- `src/viewmodel/CompositeCompanionSource.cpp`、`docs/ROADMAP-EX15.md` §13.4。
- Debug / Release CTest 47/47 通过。
