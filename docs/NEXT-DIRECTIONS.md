# WhalePet · 后续版本开发方向候选池

> **性质声明**：本文件只做「候选池 + 排序建议」，**不是已批准的实施计划**。
> 任何条目要转为实施，必须先经项目 owner 确认，并按 [`README.md`](README.md) §二 立为
> `ROADMAP-Pn.md`（主阶段，可交付里程碑）或记为 `EXn`（主目标交付后的非核心变动），
> 再走 A1~A6 验收（见 `docs/pitfalls/index.md` 阶段表与技能 `workspace-manage` §3.1）。
> 本文所有条目均标注现有证据位置；**未取证的一律标「待取证」，不得直接当结论**。

---

## 一、判断方向的基线（先看现状）

| 维度 | 现状 | 证据 |
|---|---|---|
| 形态 / 技术栈 | Qt 6.8.4 Widgets + CMake 4.4.2 + MSVC，仅 Windows，无 WebEngine | `ARCHITECTURE.md`、`BUILD.md` |
| 版本 | **0.4.0**（2026-10-20 三产物：portable 41.3 MB / zip 20.9 MB / setup 16.7 MB） | `release.md` §三 |
| 架构 | 分 10 个源码模块（`app` / `common` / `core` / `model` / `view` / `viewmodel` / `platform` / `plugin` / `contextapi` / `minigame`），能力总线三层（builtin / DLL / 外部进程）+ 4 类 UI 贡献点 | `PLUGIN-ARCHITECTURE.md`、`src/plugin/ui/PluginContribution.h:24-29` |
| 阶段 | P0~P11 已交付；EX1~EX8 已做。`P1` / `P4` 未改签 `-Fin`，`P10` / `P11` 的 A6 待目视验收 | `README.md:194-196`、`ROADMAP-P10.md:48`、`ROADMAP-P11.md:44` |
| 内容规模 | 立绘 92 张；成就 39 项；小游戏 4 款；梗聊天 368 条；预设问答 126 题 / 390 答；工作台 5 页（干活 / 学习 / 抽象画 / 线条画 / 画板） | `POSE-ASSETS.md`、`Achievements.h:68-121`、`CHAT.md:22-24`、`DIALOGUE-CORPUS.md:5-7` |
| 资源侧性能 | core 14 + warm 25 + LRU 40，常驻立绘 **10.0 MiB**（原 23.3 MiB），预载冗余率 **0%** | `POSE-ASSETS.md:19-27`、`PoseLibrary.h:118-121` |
| 运行期性能 | **唯一实测**：空闲 WS ≈ 29.27 MB、CPU ≈ 0%；**无启动耗时 / 定时器唤醒 / 回调耗时基线** | `pitfalls/index.md:280-281`；`ROADMAP-P6-Fin.md:55`（WS≈109MB，与前者冲突） |
| 质量 | **43 个测试目标**，Debug / Release 各 43/43；全仓无 `QThread`/`QtConcurrent`，周期性任务全在 GUI 线程 | `cmake/Tests.cmake`、`src/` 检索 |

**结论性判断**：项目已过「堆功能」阶段。当前短板不在功能数量，而在
**① 运行期可观测性缺失（无基线就无法证明优化有效）、② 交互细节与设置项收口不完整、③ 部分内容纵深不足**。
因此方向排序应按「先取证 → 再收口 → 后扩张」。

---

## 二、方向总览

| 域 | 一句话 | 建议形态 | 建议优先级 |
|---|---|---|---|
| **A 性能与资源** | 先补度量，再做少数确定有收益的改动 | EX（扩展阶段） | **高** |
| **B 界面与交互** | 补齐已设计未实现的交互与设置项，低风险高感知 | EX（扩展阶段） | **高** |
| **C 功能与内容** | 养成纵深、工作台联动、语料外置，是最大增量 | P（主阶段） | 中高 |
| **D 智能感知与集成** | ACP 权限 UI / 主动提问；Context API 能力扩展与文档收口 | P 或 EX | 中 |
| **E 工程化与质量** | 文档一致性门禁、性能基线表、测试耗时台账 | EX | **高（成本低）** |
| **F 数据与存档** | 导出 / 导入 / 备份 / 迁移，个人长期使用刚需 | EX 或 P | 中 |

### 2.1 已落地（P12，2026-10-19）

P0 清单中的 8 项已作为 **P12 主阶段**交付，下列条目**不再重复立项**：

| 原条目 | 落地物 | 证据 |
|---|---|---|
| A1 冷启动分点 | `src/common/StartupTrace.*` + 9 个分点 | M12，[`PERFORMANCE.md`](PERFORMANCE.md) §3.1 |
| A3 tick 耗时埋点 | `PetController::tickStats()` / `tickMeasured` / 30s 节流告警 | M13，同文件 §3.2 |
| B3 焦点态 qss | `project.qss` 新增 5 组 `:focus`（`default.qss` 零改动） | `test_docs_consistency` 断言 |
| B5 设置项控件 | Context API 端口 / 令牌、ACP 信号文件 / dsh 入口 / profile / 工作区 | [`SETTINGS.md`](SETTINGS.md) §6 |
| B9 文案 | 学习页「只供阅读」；GAMEPLAY 4 款小游戏 / Lv3 羁绊口径；PRESENTATION 预载分档 | `ROADMAP-P12.md` §1 ⑤ |
| E1 性能基线表 | [`PERFORMANCE.md`](PERFORMANCE.md)（M1~M15，含 109 MB 旧口径作废裁决） | 同文件 §四 |
| E2 文档一致性门禁 | `test_docs_consistency`（8 组断言） | `docs/TESTING.md` 目标表 |
| D5 能力表收口 | `CONTEXT-API.md` 补 `context.gameState` / `service.flicker` | 同文件 §3 |

### 2.2 已落地（EX9，2026-10-19）

| 原条目 | 落地物 | 证据 |
|---|---|---|
| B1 悬停 / 双击 | `PoseView::setHovered`（+1.5% 抬起）、`EventType::DoubleClick` → `wink` + `click.double` | [`ROADMAP-EX9.md`](ROADMAP-EX9.md) §1 ①② |
| B2 气泡点击 | `SpeechBubble::skipToEnd` / `mouseReleaseEvent`（补全 → 关闭） | 同文件 §1 ③ |
| B4 提醒合并 | `core::ReminderCoordinator`（优先级 / 同类间隔 / 占用窗口 / 排队过期）+ 回收站 `setCanNotify` | 同文件 §1 ④、§1.1 |
| B6 阈值设置化 | `edge_snap_px` / `bubble_stream_ms` / `bubble_ttl_ms` + 设置页「交互手感」 | 同文件 §1 ⑤ |
| B10 象棋键盘 | 方向键光标 + Enter 选中 / 落子 + ESC 取消（随翻转换向） | 同文件 §1 ⑥ |
| B7 设置页信息架构 | 「陪伴表现」拆为「外观与互动」「内容与服务」+ 页签顺序守卫 | 同文件 §1 ⑧ |
| B8 小游戏界面一致性 | 结算标签上提基类 + 操作提示单一真源 + 隐藏暂停计时 | 同文件 §1 ⑨ |

余下条目（A2 / A4 / A5 / C1~C8 / D1~D4 / E4~E7）仍未立项；
其中「立绘键盘语义」需先做产品语义决策，见 `ROADMAP-EX9.md` §2。

### 2.3 已落地（2026-10-20，poses 索引治理）

| 原条目 | 落地物 | 证据 |
|---|---|---|
| E3 `poses.json` 唯一索引 + 生成器 | `assets/poses/poses.json`（93 条）+ `tools/gen_pose_names.py`（生成/`--check`）+ `tools/audit_poses.py`（M1~M8、`--write-refs`） | [`POSE-ASSETS.md`](POSE-ASSETS.md) §「阶段 A/C 落地详情」 |
| E3 附带（原 A7 的 M5/M7 走查） | 预载档位改由索引 `preload` 驱动（代码白名单降为兜底）；命名归族后 NC = 100% | `test_pose_assets` 第 6 组（8 例）+ 全量 CTest 43/43 |
| E5 组合根瘦身（M12 修法） | ❌ **关闭**：M12 已裁决为「接受的已知缺陷」，见根 `README.md`「已知缺陷」§1 | [`PERFORMANCE.md`](PERFORMANCE.md) §四 |

### 2.4 已落地（2026-10-20，第二批：可观测性与确定性浪费）

| 原条目 | 落地物 | 证据 |
|---|---|---|
| A2 帧定时器缺少「真静默」档 | ✅ **部分**：新增 `PoseView::FrameStats`（M16 唤醒计数）并实现**隐藏即停表**（`hideEvent` / `showEvent`）；「可见但完全静止」的第三档仍需先决定是否关掉呼吸动效（属可见行为变更，未做） | [`PERFORMANCE.md`](PERFORMANCE.md) M16 |
| A4 拖动路径事件合并 | ✅：拖动位移改为 16ms 单次定时器合并落地，松手前同步 flush；并去掉 `mouseMoveEvent` 与 `moveEvent` 的**重复** `bubble->reposition()`。新增 `dragMoveEventCount()` / `dragFlushCount()`（M17） | [`PERFORMANCE.md`](PERFORMANCE.md) M17 |
| A5 数据层两处确定性浪费 | ✅：`Schema::migrate` 不再每次启动跑 9 条建表 DDL（改为「版本落后 **或** 表不全」才建）；新增 `idx_bond_diary_kind_detail_ts`（schema v2） | [`DATA-MODEL.md`](DATA-MODEL.md) §2 / §3.10、`test_database::bondDiaryIndexCreated` |
| A7 M9「预载命中率」未埋点 | ✅：`PoseLibrary::fetchStats()`（requests/hits/negativeHits/misses/decodeFails）+ `hitRate()`，每 200 次请求打一行汇总 | [`PERFORMANCE.md`](PERFORMANCE.md) M9 |
| （新增）日志落盘 / 级别开关 | ✅：`src/common/AppLog.*`，按天分文件、保留 7 天、`log_level` 设置项即时生效 | [`SETTINGS.md`](SETTINGS.md) §2 |

> **补充（P13，2026-10-20）**：C3「语料外置」已作为主阶段 P13 提前落地——台词与预设问答迁移为
> JSON、外部目录可追加并在设置页图形化接入，见 [`CORPUS.md`](CORPUS.md) 与
> [`ROADMAP-P13.md`](ROADMAP-P13.md)。C3 中「用户自定义问答」已可用，剩余部分（更多语料内容）仍待立项。

---

## 三、A · 性能与资源

### A1 冷启动分点耗时基线（建议第一个做）
- 现状：`main()` → QApplication → 读两份 qss → `PetWindow` 构造（22 个 `setup*`）→ `showPet()`（core 14 张**同步解码**），全链路**无任何计时**。`test_smoke 0.18s` 是测试耗时，不是启动耗时（`pitfalls/index.md:278`）。
- 动作：在 `src/app/main.cpp`、`PetWindow::showPet()` 打 `QElapsedTimer` 分点（QApplication / QSS / 构造 / show / 首帧），形成指标 **M12「冷启动到首帧」**。
- 收益：一切启动优化的前置；成本：低；风险：低。

### A2 常驻帧定时器缺少「真静默」档
- 现状：`PoseView` 构造即启动定时器，**idle 40ms / active 16ms 永续 `update()`**，即使完全静止。
- ✅ **2026-10-20 已落地一半**：新增 M16 唤醒统计（`PoseView::frameStats()`），并实现**窗口隐藏即停表**
  （`hideEvent` 停 / `showEvent` 恢复 + 重置帧基准），把「不可见期间的重绘」这一确定性浪费清零。
- ❌ **剩余部分：不做（2026-10-20 用户裁决）**。「可见但完全静止」再降一档必须关掉/降频呼吸动效，
  属可见观感变更；用户明确决定**不做**，该条关闭。A2 以「隐藏即停表 + M16 唤醒统计」为最终形态。

### A3 定时器与回调耗时埋点
- 现状：状态机 tick **200ms** 且每次都 `presentCurrent()` + `sm.handle(tick)`（`PetController.cpp:212-216`），无耗时数据。周期任务还包括：时钟 2s、成长 60s、胃袋 5min、回收站 5–10min、对话提醒 15–30min、感知采样 1s、ACP 轮询 1s、工作立绘 60s。
- 动作：给 tick 与主要回调加 P99 直方图（超 2ms 告警）。这是「性能调优」从口号变可验收的唯一路径。

### A4 拖动路径事件合并
- 现状（旧）：每个 `mouseMove` 都 `move()` + `dragMove()` + `bubble->reposition()`，且 `move()` 触发的
  `moveEvent` 里**又** reposition 一次 → 一次拖动产生双倍顶层窗口移动；无节流。
- ✅ **2026-10-20 已落地**：位移记录最新值后由 16ms 单次定时器合并落地（`scheduleDragFlush` / `flushDrag`），
  松手前同步 flush 保证吸附/夹回用最终位置；删除重复的 `reposition()`；速度估计仍逐事件采样（惯性手感不变）。
  可核验证据：`PetWindow::dragMoveEventCount()` / `dragFlushCount()`（M17）。

### A5 数据层两处确定性浪费
- ✅ **2026-10-20 已落地**：
  - 建表 DDL（meta + 8 张表 = **9 条**，原文档写 8 条是漏了 meta）不再每次启动执行：
    `Schema::migrate` 仅在「版本落后 **或** 9 张表不全」时建表（后者用 `sqlite_master` 一次 COUNT 判定，
    避免手工删表后运行期才炸）；
  - 补索引 `idx_bond_diary_kind_detail_ts`（schema **v2**）——针对 `DiaryRepo::appendDaily` 的
    `COUNT(*) WHERE kind/detail/ts_ms` 去重查询（原为全表扫描且位于交互路径）。
    其余表经评估**明确不加**（单行 / 3–39 行规模）。

### A6 不建议做（已评估过，避免重复立项）
- **异步解码**：`Qt6::Concurrent` 未在组件列表中，`QPixmap` 必须 GUI 线程使用，净收益可能为负（`POSE-ASSETS.md:52-54`、`cmake/QtDependencies.cmake:15`）。
- **LRU 逐出改 O(1)**：容量仅 40，O(n) 扫描成本可忽略（`PoseLibrary.cpp:188-204`）。
- **包体压缩**：portable 38.1 MB 的主体是 Qt 运行时，立绘资源仅约 1.96 MiB（`POSE-ASSETS.md:69`），资产侧无空间。

### A7 感知质量类（非性能，但同域）
- **DPR 未修正**：qrc 源图 `devicePixelRatio()` 恒 1.0 ⇒ 高分屏立绘实际偏模糊（`POSE-ASSETS.md:54`）。
- ✅ **M9「预载命中率」已埋点（2026-10-20）**：`PoseLibrary::fetchStats()` / `hitRate()`，
  统计点 = `ensureLoaded()`（预载不经过它），每 200 次请求打一行汇总；基线待真实使用后回填。

---

## 四、B · 界面与交互（含「界面美化」的可行边界）

> 外观取值受 `qt-ui` 技能约束：**黑底白字全局样式，禁止自行设计**；有美化需求须照搬 `references/` 参考样式，
> 且不得改 `default.qss`（项目口径见 `ROADMAP-P11.md:54`）。因此「美化」在本项目里应理解为
> **一致性、层次、焦点态、反馈节奏**，而非换配色或加皮肤。

| # | 候选 | 现状证据 | 成本 / 风险 |
|---|---|---|---|
| B1 | **悬停 / 双击交互补齐** | 文档标注「设计预留，未实现」；`PetWindow` 全仓无 `enterEvent`/`setMouseTracking`（`PRESENTATION.md:181-182`） | 低 / 低 |
| B2 | **气泡点击跳过打字** | 现明确不支持（`PRESENTATION.md:169`、`UX-HANDBOOK.md:146`）；需先定义与「点击算新操作」的冲突 | 中 / 中 |
| B3 | **焦点态 qss 补全 + Tab 顺序断言** | `default.qss` 仅输入类控件有 `:focus`（`:90-96`、`:119-121`），按钮 / 复选 / 页签 / 列表全无 | 低 / 极低（关键盘可达性前置） |
| B4 | **反馈合并与优先级** | 闪现 / 回收站 / 主动提问 / 胃袋各自独立触发，密集时可能叠加（`UX-HANDBOOK.md:148`） | 中高 / 中 |
| B5 | **未落地设置项补控件** | 若干键有存储无控件（如 `context_api_port`、`acp_*`、`study_imported`），须走「4 处同步」扩展流程（`UX-HANDBOOK.md:185-189`、`SETTINGS.md:30-43`） | 中 / 低 |
| B6 | **硬编码阈值设置化** | 贴边 20px、气泡节奏、打字速度、TTL 等仍是常量（`UX-HANDBOOK.md:83`、`:330-335`） | 中 / 低 |
| B7 | **设置页信息架构重排** | 现 5 个 tab + 内嵌内容面板；小游戏难度只显示摘要、需进游戏内改（`SETTINGS.md:97-101`） | 中 / 中 |
| B8 | **小游戏界面一致性** | 4 款各有独立 qss 段与结算表现（`project.qss:48-213`），缺少统一结算版式 / 统一快捷键说明 | 中 / 中 |
| B9 | **文案与提示统一** | 例：`StudyPanel.cpp:94` placeholder「只有读阅读用」应为「只供阅读」；各面板 hint 语气不统一 | 极低 / 极低 |
| B10 | **键盘可达性（立绘与象棋）** | 主窗口 `WindowDoesNotAcceptFocus`，立绘无键盘语义；象棋无键盘走子（`PRESENTATION.md:86`、`ChessView.cpp:140-148`） | 高 / 中（需先定语义） |

---

## 五、C · 功能与内容

### C1 养成纵深（最大空位）
- **羁绊 7 以上无驱动**：解锁节点只到 7，7 以上只剩一个布尔（`GrowthRules.h:174`）。
- **工作会话与养成完全未联动**：P10 明确未纳入奖励 / 成就 / 每日次数（`ROADMAP-P10.md:55`）——这是现成的玩法闭环缺口。
- **任务 / 成就池偏薄**：39 项成就、3 个每日任务槽；可加「周任务 / 成就分档」。
- **文档与实现口径不一致**（顺手修）：`GAMEPLAY.md:33` 写「Lv3 → 新待机动作」，代码门槛是**好感度 5000**（`IdleRules.h:30-47`）；`GAMEPLAY.md:47` 仍写「三个小游戏」，实际 4 款。

### C2 小游戏扩展
- 新增一款成本极低：4 步 + 1 步可选（纯逻辑 / 视图 / 插件 / 注册 / `companionSnapshot()`），菜单、设置、结算、成就**自动生效**（`MINIGAME-INTERFACE.md:51-68`）。
- **非动作类陪玩（EX3）已归档待立项**：`GameSnapshot` 弱信号族已留设计（`README.md:35`、`MINIGAME-INTERFACE.md:124-134`）。

### C3 对话与语料
- 语料已 126 题 / 390 答，可按 `q|` / `a|` 格式继续扩（`DIALOGUE-CORPUS.md:23-31`）。
- **语料外置 / 用户自定义问答**：`assets/lines/*.txt` 已支持缺失降级，但用户侧仍只能随包替换（`CHAT.md:114`）。
- 明确不进：LLM、联网对话、自由输入提问（`DIALOGUE.md:181-186`）。

### C4 工作台
- **块库不可由用户增删**，只能随包编译进 qrc（`ROADMAP-P10.md:54`）——外置块库是自然下一跳。
- 产出历史 / 会话记录 / 失败重试尚无面板入口。
- 学习页现「不做保存 / 导出」（`STUDY.md:167-172`），可作为内容型增强单独立项。

### C5 绘画增强
- 可做：redo、图层、导出格式、画板尺寸与缩放。
- 明确不做：GIF 导出、滤镜、选区填充、文字工具、压感、第三方绘图库（`ROADMAP-P11.md:48-54`）。

### C6 桌面感知深化
- 现状：前台窗口标题 + 进程名、空闲、键鼠计数、会话锁定；`WorkStateRules` 已回归调参（`README.md:100-106`）。
- 可做：应用分类（IDE / 浏览器 / 游戏）、专注时长统计、日报卡片（数据已有，展示缺失）。

### C7 数据与存档
- **无导出 / 导入 / 备份**入口；SQLite 单库、`data/whalepet.db`，打不开时降级内存库（`PetWindow.cpp:350-358`）。
- 可做：一键导出存档（zip）、导入校验、版本迁移提示、日记全文检索。
- 需注意：不做参考项目历史数据迁移（`README.md` §三 决策 9）。

### C8 立绘资源补全
- **12 张**上游有映射未接线（`celebrate` / `failure` / `greet` / `night` / `work-pat` / `work-ram` 等）、**5 张**死资源待退役、**6 张**天气 reserved（`POSE-ASSETS.md:168-171`、`:297-299`）。
- 零新增美术、纯接线，属于「低成本内容扩充」。

---

## 六、D · 智能感知与集成

| # | 候选 | 现状 | 备注 |
|---|---|---|---|
| D1 | **ACP 权限交互 UI** | `AcpClient` 现自动应答权限请求（`ACP-EVAL.md:310`） | 影响可信度，优先级中 |
| D2 | **桌宠主动发起 `session/prompt`** | 未做 | 与「主动提问」功能天然契合 |
| D3 | **ACP v2（Draft）协商** | 未做 | 上游未定稿，跟进即可 |
| D4 | **Context API 能力扩展** | 已有 `context.*` / `pet.status` / `session.stats` / `service.*` / `minigame.*` / `ext.*` | 新增方法走 `ContextCapabilities.cpp` 注册，三通道自动共用 |
| D5 | **能力表文档收口** | `CONTEXT-API.md:61-72` 缺 `service.flicker` 与 `context.gameState`（代码已存在） | 属文档缺陷，非功能缺口 |
| D6 | **插件生命周期 G3** | 契约缺「定时器 / 失败重启」抽象（`ARCHITECTURE.md:178-183`） | 与 A3 的轮询统一契约可合并做 |
| D7 | **DLL 稳定 ABI（G4）** | 明确出范围（`ARCHITECTURE.md:249`） | 不建议近期做，继续用外部进程插件规避 |

---

## 七、E · 工程化与质量

| # | 候选 | 现状 / 证据 | 价值 |
|---|---|---|---|
| E1 | **统一《性能基线表》** | `pitfalls/index.md:280`（WS 29.27MB）与 `ROADMAP-P6-Fin.md:55`（Threads=16 / WS≈109MB）**互相冲突**；`P-005` 要求多次采样取稳态 | 消除「优化前后无法比较」 |
| E2 | **文档一致性门禁** | 已多次出现文档滞后（成就数、小游戏数、能力表、预载口径）；`POSE-ASSETS.md` M11 仅 🟡 | 让口径漂移在 CI 前暴露 |
| E3 | ~~**`poses.json` 唯一索引 + 生成器**~~ ✅ **2026-10-20 已落地** | 索引 93 条 + 生成器 + 审计脚本 + A1~A9 门禁；M5 = 100% | 三方一致性已从人肉变门禁 |
| E4 | **测试耗时台账** | 38 个目标只有 60s / 120s 超时上限，无 per-test 耗时 | 防回归变慢 |
| E5 | ~~**组合根瘦身**~~ ❌ **关闭（2026-10-20）** | `PetWindow` 构造内同步跑 22 个 `setup*` 是冷启动 517 ms 的瓶颈，但 M12 已裁决「接受为已知缺陷、不修复」（根 `README.md`「已知缺陷」） | 延迟装配属行为改动，风险 > 收益 |
| E6 | **发布自动化收口** | `TESTING.md` §8.2 第 10 项「安装包静默往返」长期待人工验收（需 UAC） | 减少每次发版人工步骤 |
| E7 | **历史阶段收口** | `P1` / `P4` 未改签 `-Fin`；`P10` / `P11` A6 待目视 | 纯流程性，一次做完 |

---

## 八、优先级矩阵（建议）

| 优先级 | 条目 | 理由 |
|---|---|---|
| **P0（下一轮就地可做）** | A1、A3、B3、B5、B9、E1、E2、D5 | 成本低、无架构风险、直接提升可维护性与观感 |
| **P1（0.4.x 主线候选）** | B1、B2、B4、E4 | 需要一次取证或小幅设计，收益明确 |
| **P2（0.5.x 主线候选）** | C1、C3、C6、C8、B7 | 内容纵深与联动，用户可感知增量最大 |
| **P3（1.0 前收口）** | C2、C4、C5、D1~D4、F/D 混合项、E6 | 生态与长期可用性 |
| **不建议（已论证）** | A6 全部、D7、B10 中的「立绘键盘语义」需先重定产品语义、无障碍 / 主题跟随 | 见 `README.md` §五、`POSE-ASSETS.md:52-54`、`ARCHITECTURE.md:249` |
| **已改签** | ~~TTS~~ → **语音播报（EX14）**，2026-11-14 owner 决策 | [`VOICE.md`](VOICE.md)、[`ROADMAP-EX14.md`](ROADMAP-EX14.md) |

---

## 九、候选版本节奏（**待确认，不是承诺**）

| 版本 | 主题 | 内容 |
|---|---|---|
| 0.3.x | 收口 | E7 阶段改签、D5 文档纠偏、B9 文案、E1 基线表 |
| 0.4.0 | **可观测 + 交互收口** | A1 / A3 / A5 + B1 / B2 / B3 / B5 + E4 |
| 0.5.0 | **内容纵深** | C1（含工作-养成联动）/ C3 / C6 / C8 + B4 / B7 |
| 0.6.0 | **工作台与创作** | C4 块库外置 / C5 绘画增强 / B8 小游戏一致性 |
| 1.0.0 | **稳定与生态** | D1~D4、E3、E5、E6，文档与测试基线冻结 |

---

## 十、边界（越线即返工）

- 不做宿主（DSH）DOM 契约 / 设置 slot 注入 / localStorage；不做余额代理、无障碍、主题跟随（`README.md` §五）。
- ~~不做 TTS~~ → **2026-11-14 改签为「不做在线 TTS」**：离线语音播报已立项（EX14），见
  [`VOICE.md`](VOICE.md) 与 [`ROADMAP-EX14.md`](ROADMAP-EX14.md)；运行期联网合成仍不做。
- 不做逐帧动画 / GIF；不做跨平台（`README.md:375-376`）。
- 天气仅「对话天气题」，不做卡片 / 待机插播 / 多城市（`README.md:372-374`）。
- 不做 LLM / 联网对话 / 自由输入提问（`DIALOGUE.md:181-186`）。
- 不引 Python 解释器、不执行产出脚本；不改 `context.workState` 语义；不改小游戏插件族与结算红线（`ARCHITECTURE.md:490-492`）。
- 不做 DLL 稳定 ABI；不引第三方 JSON / 绘图 / 取色库（`ARCHITECTURE.md:249`、`README.md:381-385`）。
- 不自行设计界面样式、不改 `default.qss` / `project.qss` 取值口径（`qt-ui` 技能 + `ROADMAP-P11.md:54`）。

---

## 十一、立项规则（从候选到实施）

1. **先取证后优化**：性能类条目（A2 / A4）必须先拿到基线数据，否则不做；不得用「感觉更快」当验收。
2. **一个候选一个阶段**：可独立验收的进 `ROADMAP-Pn.md`；纯打磨 / 重构 / 兼容性改进记 `EXn`。
3. **改模块边界要先确认架构**：新增贡献点 `kind`、改插件契约、改 `workState` 语义均属架构变更。
4. **收尾三件事**：本轮文档同步 + `README.md` 索引刷新 + 踩坑登记（无踩坑须写明原因）。
5. **回归口径**：触碰 `CMakeLists.txt` / `cmake/*` / `scripts/*` / 资源清单 / 版本号时，CTest（Debug + Release）+ 发布脚本回归必须同轮完成（`README.md` §六.5）。
6. **崩溃一律交回用户**（`README.md` §六.1）：本文件所有候选的实现过程同样受此约束。
