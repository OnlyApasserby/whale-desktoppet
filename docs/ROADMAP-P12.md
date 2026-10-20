# P12 · 可观测性与口径收口

> 阶段性质：**主阶段（可交付里程碑）**，编号 `P12`。
> 依据：[`NEXT-DIRECTIONS.md`](NEXT-DIRECTIONS.md) 的 P0 清单（A1 / A3 / B3 / B5 / B9 / E1 / E2 / D5）。
> 目标：让「性能」与「文档」从**口号**变成**可测量、可失败**；本阶段**不改任何业务行为**。

---

## 1. 范围

| # | 交付物 | 落点 | 验收点 |
|---|---|---|---|
| ① | 冷启动分点计时（M12） | `src/common/StartupTrace.{h,cpp}`、`src/app/main.cpp`、`PetWindow::showPet()`、`PoseView::paintEvent` | 9 个分点按时间单调输出；`app-created` 含 Qt 初始化；首帧可复现采集 |
| ② | 状态机 tick 埋点（M13） | `PetController::tickStats()` / `tickMeasured` 信号；超预算 30s 节流告警 | 统计随 `start()` 归零；单测断言累计与上限 |
| ③ | 焦点态 qss | `resources/qt-ui/project.qss`（**只新增**，`default.qss` 禁改） | 按钮 / 勾选 / 页签 / 列表 / 对话按钮均有 `:focus`；取值只用调色板 |
| ④ | 补设置项控件 | `SettingsDialog`（智能感知页新增两组）、`PetWindow::applyWorkStateSettings` | 6 个「有键无控件」的接入参数可改可落库；ACP 参数变更自动重启子进程 |
| ⑤ | 文案与口径修正 | `StudyPanel` 文案、`GAMEPLAY.md`、`PRESENTATION.md` | 「三个小游戏」→ 4 款；预载 5 张 → core14/warm25；Lv3 羁绊口径标注待收口 |
| ⑥ | 统一性能基线表 | [`PERFORMANCE.md`](PERFORMANCE.md) | M1~M15 一张表；旧 109 MB 口径作废并写明裁决理由 |
| ⑦ | 文档一致性门禁 | `tests/test_docs_consistency.cpp` + CMake 路径宏 | 立绘 / 成就 / 小游戏 / 语料 / 立绘池 / 测试目标数 / 版本号 / qss 焦点态全部可失败断言 |

**附带修正（同根因）**：`main.cpp` 的 `setApplicationVersion` 由硬编码 `0.2.0` 改为编译期
`WHALEPET_APP_VERSION`（真源 = `project(VERSION)`），避免版本号第三次漂移。

---

## 2. 明确不做

- **`minigame_*` / `chess_*` / `study_imported` 补控件**：这三组已被小游戏窗口 / 学习页作为权威编辑点，
  补控件会形成双写源与「面板陈旧值回写」风险（`SettingsDialog::persist()` 会整组回写）。
  维持现状，仅在 `SETTINGS.md` / `UX-HANDBOOK.md` 写明「控件在游戏窗口 / 学习页」。
- **Tab 顺序断言**：需先定义关键路径的焦点顺序，属交互设计决策，不在本阶段。
- **日志落盘 / 级别开关**：`qInstallMessageHandler` 属独立项（`NEXT-DIRECTIONS.md` B4 邻域），本轮不做。
- **立绘键盘语义、象棋键盘走子**：改动鼠标语义与交互模型，需单独立项。
- **修改 `default.qss` 任何字节**、引入渐变 / 彩色、调整现有控件取值。
- **为凑阈值放宽断言**：M13 的 2 ms 预算只用于告警与统计，不在测试里断言「必须小于 2 ms」
  （CI 机器抖动会造成假红），只断言「< 200 ms」这一异常下限。

---

## 3. 验收标准（A1~A6）

| 项 | 条件 | 判定方式 |
|---|---|---|
| **A1 构建** | Debug / Release 均退出码 0 | `cmake --build build --config Debug/Release` |
| **A2 测试** | CTest **40 个目标**全绿（新增 `test_observability`、`test_docs_consistency`） | `ctest -C Debug/Release` |
| **A3 产物** | 本轮**不发布**（未改动 `scripts/*`、版本号、随包二进制）；若后续发版需重跑发布回归 | 人工判定 |
| **A4 文档与踩坑** | `PERFORMANCE.md`、`ROADMAP-P12.md`、`README.md` 索引、`SETTINGS.md`、`UX-HANDBOOK.md`、`GAMEPLAY.md`、`PRESENTATION.md`、`TESTING.md`、`pitfalls/index.md` 阶段表全部更新；本轮踩坑按实际发生登记 | 文档对照 |
| **A5 可观测性** | 分点日志可在 Release 下复现；`test_observability` / `test_docs_consistency` 在 Debug 与 Release 均通过 | 日志 + CTest |
| **A6 用户确认** | 项目 owner 目视确认设置页新增控件与焦点态表现 | 人工 |

---

## 4. 风险与回滚

| 风险 | 影响 | 处置 |
|---|---|---|
| `StartupTrace` 静态对象在 qrc / Qt 初始化前被调用 | 无（只依赖 `QElapsedTimer`） | 已用 `isValid()` 兜底启动秒表 |
| 首帧分点被构造期重绘提前触发 | M12 偏乐观 | 文档已写明口径；严格口径用 `frameSwapped`（未做） |
| 焦点态改变控件内边距 | 面板轻微位移 | 只用 `border` 取代原边框位置，不新增 padding；A6 目视确认 |
| ACP 参数变更触发重启 | 子进程短暂中断 | 仅在「原本运行中 + 参数确实变化」时重启，并打 `qInfo` |
| 文档门禁因措辞改动误报 | 红灯噪音 | 失败信息回显实测值；只匹配固定句式（`合计 N 张` / `成就系统（N 项）` / `N 款小游戏` 等） |

---

## 5. 交付记录

| 日期 | 内容 | 结论 |
|---|---|---|
| 2026-10-19 | ①~⑦ 全部落地；Debug / Release CTest 各 40/40 | 待 A6 目视确认 |
| 2026-10-19 | 首轮实测（Release，3 次有界运行）：M12 首帧 **467 / 768 / 517 ms → 中位数 517 ms（超 500 ms 目标）**，其中 `PetWindow` 构造占 **371 ms（72%）**；M13 稳态 tick **6–10 µs**，前 50 次 `maxUs` ≤ 2.97 ms（仅 1 次超预算尖峰） | M12 未达标，根因已定位为「组合根同步装配」，优化登记 `NEXT-DIRECTIONS.md` E5，不在本阶段实施 |
