# EX9 · 界面与交互优化

> 阶段性质：**扩展阶段**（主目标已交付、不涉及核心功能变动），编号 `EX9`。
> 依据：[`NEXT-DIRECTIONS.md`](NEXT-DIRECTIONS.md) §四「B · 界面与交互」。
> 目标：把「设计预留 / 有键无控件 / 提醒叠加」这三类历史欠账收口；**不改变任何核心玩法数值**。

---

## 1. 范围

| # | 条目 | 交付内容 | 落点 |
|---|---|---|---|
| ① | **B1 悬停** | 光标进入立绘**内容区**时轻微抬起（+1.5%，160ms 平滑），离开回落；透明留白不触发；过渡期临时升到 16ms 帧档 | `PoseView::setHovered/hoverScaleFactor`、`common/PetVisuals.h` |
| ② | **B1 双击** | 双击专属表现：`wink` 立绘 + `click.double` 台词（6 条），**不重复计养成**、清零三连击计数 | `EventType::DoubleClick`、`PetStateMachine`、`PetController::handleDoubleClick`、`PetWindow::mouseDoubleClickEvent`、`lines.txt` |
| ③ | **B2 气泡点击** | 左键：流式中 → 立即补全整句（TTL 从补全起算）；已打完 → 关闭气泡 | `SpeechBubble::skipToEnd/streaming/mouseReleaseEvent` |
| ④ | **B4 提醒仲裁** | 新增纯逻辑 `core::ReminderCoordinator`（优先级 / 同类最小间隔 / 占用窗口 / 排队过期）；回收站、主动提问、闪现统一经其放行；回收站被挡下时**不推进边沿状态**，下一轮重试 | `core/ReminderCoordinator.h`、`BuiltinServiceHooks::recycleBinAllowed`、`RecycleBinService::setCanNotify`、`PetWindow` |
| ⑤ | **B6 阈值设置化** | 三个新设置项：`edge_snap_px`（0 = 关闭贴边）、`bubble_stream_ms`（10–500）、`bubble_ttl_ms`（500–60000），设置页「交互手感」组 | `SettingsData`、`SettingsRepo`、`SettingsDialog`、`PetWindow::applySettings` |
| ⑥ | **B10 象棋键盘** | 棋盘可 Tab 聚焦；方向键移动虚线光标（按屏幕方向，随翻转自动换向）；Enter / 空格选中与落子；ESC 取消 | `ChessBoardWidget::keyPressEvent`、`project.qss` `[kbdCursor="true"]` |
| ⑦ | **B9 文案** | 已在 P12 完成（学习页「只供阅读」），本阶段不重复 | — |
| ⑧ | **B7 设置页信息架构** | 原「陪伴表现」页过载（8 开关 + 尺寸 + 手感 + 预设对话 + 工作台）→ 拆为「外观与互动」「内容与服务」两页；其余页签顺序不变；新增页签顺序守卫 | `SettingsDialog::buildAppearanceTab/buildContentTab` |
| ⑨ | **B8 小游戏界面一致性** | ① 结算标签与 `setRewardText` 上提到 `MiniGameView`（四份复制删除，`objectName = MiniGameReward`）；② 操作提示统一为 `minigame/MiniGameHints.h` 单一真源并挂到棋盘 tooltip（零布局改动）；③ 扫雷 / 找小猫 / 国际象棋补齐 `hideEvent` 暂停计时（对齐接 Token） | `MiniGamePlugin.h`、`MiniGameHints.h`、三款视图 `showEvent/hideEvent` |

### 1.1 提醒仲裁的默认策略

| 类型 | 优先级 | 同类最小间隔 | 排队有效期 | 占用窗口 |
|---|---|---|---|---|
| 回收站清理 | 300 | 10 min | 2 h | 6 s |
| 预设对话提问 | 200 | 0 | 30 min | 0 |
| 随机闪现 | 100 | 0 | **不排队** | 0 |
| 胃袋清空（预留） | 50 | 60 min | 30 min | 0 |

规则：高优先级占用期间低优先级让位；同级不抢占；被挡下的提醒登记 pending，超期作废。
UI 门槛（可见 / 无面板 / 气泡空闲 / 非工作 busy / 非深夜）保持不变，两者取 AND。

---

## 2. 明确不做

- **B7 深水区（设置页搜索 / 按频率重排 / 恢复默认）**：本轮只做「按功能拆页」这一步；
  搜索过滤、按频率排序、每页「恢复默认」需要先定产品语义，且会改动全部页签与文档截图。
- **B8 深水区（统一状态栏版式 / 字段顺序）**：四款状态栏结构不同（1 行 vs 2 行、字段序各异），
  统一需要重写 4 个 `buildStatusBar` 与 4 个 `updateStatus` 并改截图类断言，回归面大；
  本轮只做「结算标签 / 操作提示 / 隐藏暂停计时」三项零布局改动。
- **立绘键盘语义**：主窗口刻意 `WindowDoesNotAcceptFocus`（不抢焦点是产品决策），
  为其加速记焦点会与「桌宠不打扰」冲突，需重定产品语义后另立项。
- **Tab 顺序断言**：同上，需先定义关键路径焦点顺序。
- **修改任何核心玩法数值 / 小游戏结算 / 文本语料以外的资源**。
- **改 `default.qss`**：所有新增样式（含 `kbdCursor`）只写 `project.qss`。

---

## 3. 验收标准（A1~A6）

| 项 | 条件 | 判定方式 |
|---|---|---|
| A1 构建 | Debug / Release 退出码 0 | `cmake --build build --config …` |
| A2 测试 | CTest **41 个目标**全绿（新增 `test_interaction`） | `ctest -C Debug/Release` |
| A3 产物 | 本轮不发布（未改 `scripts/*`、版本号、随包二进制） | 人工判定 |
| A4 文档 | `ROADMAP-EX9.md`、`PERFORMANCE.md`（无变化）、`SETTINGS.md`、`PRESENTATION.md`、`UX-HANDBOOK.md`、`NEXT-DIRECTIONS.md`、`MINIGAME-INTERFACE.md`、`TESTING.md`、`README.md`、`pitfalls/index.md` 更新 | 文档对照 |
| A5 行为 | 交互改动不影响既有 40 项测试；`test_interaction` 11 个用例覆盖悬停 / 双击 / 气泡 / 仲裁 / 象棋键盘 / 设置页签序 / 操作提示 / 统一结算标签 | CTest |
| A6 用户确认 | owner 目视：悬停与双击手感、气泡点击、设置页「交互手感」、象棋键盘、夜间不再被回收站打断 | 人工 |

---

## 4. 风险与取舍

| 风险 | 处置 |
|---|---|
| 双击 = 「先一次单击 + 一次双击」，会看到两段表现 | 有意的取舍：不延迟单击判定（否则单击手感变钝）；双击只覆盖表现、不重复计养成 |
| 悬停抬起在透明留白触发 | `enterEvent` 用 `containsContent()` 过滤；透明区进入后移到内容区不再补触发（可接受） |
| 回收站提醒被门槛挡下后延迟最多一轮（5–10min） | 明确「不推进边沿状态」，下一轮重试；不会永久丢失 |
| 贴边阈值设为 0 | 视为关闭贴边：不吸附、不换探头立绘；随机闪现的安全边距仍按常量 41px（互不影响） |
| 键盘光标与选中 / 将军提示叠加 | 虚线框与实线框叠加显示，颜色均取自调色板；`kbdCursor` 规则置于 `moveHint` 之后保证覆盖 |

---

## 5. 交付记录

| 日期 | 内容 | 结论 |
|---|---|---|
| 2026-10-19 | ①~⑥ 落地；新增 `test_interaction`（8 例）；Debug / Release CTest 各 41/41 | 待 A6 目视确认 |
| 2026-10-20 | ⑧ B7 设置页拆页 + 页签顺序守卫；⑨ B8 统一结算标签 / 操作提示 / 隐藏暂停计时 | 待 A6 目视确认 |
| 2026-10-20 | 同款 `LNK1236` 第二次复现（同一 `whalepet_view.lib` 成员，波及 16 个目标）；按「单目标重建库 → 全量构建」修复并更新 [`P-115`](pitfalls/ex9/P-115-lnk1236-transient-corrupt-coff.md) | 静态库归档损坏，非代码缺陷 |
