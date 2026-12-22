# WhalePet · 第二轮优化候选池（资源与生命周期治理）

> **来源**：对 `references/dsh-pet-indesktop`（2026-10-21 新增的同类桌宠参考项目）**代码逻辑**的只读研判。
> **性质声明**：本文件只做「候选池 + 排序建议」，**不是已批准的实施计划**；转实施需 owner 确认后
> 立 `ROADMAP-Pn.md`（主阶段）或记 `EXn`（扩展阶段），验收口径同 [`NEXT-DIRECTIONS.md`](NEXT-DIRECTIONS.md) §十一。
> **编号独立**：本文用 `O` 前缀（O1…O8），**不占用** `NEXT-DIRECTIONS.md` 的 A/B/C/D/E 系列，避免交叉误引。
> **未取证一律标「待取证」**，不得直接当结论。

---

## 一、裁决（本轮唯一前置结论）

### 1.1 美术资源：全部否决，零引入

| 对象 | 结论 | 授权证据 |
|---|---|---|
| 角色动作素材 `assets/characters/**`（106 段 webm + 已物化 12 段 / 2892 帧 webp） | **不引入、不派生、不做「可选下载」、不随包分发** | 单独声明「CC BY-NC-SA 类条款，仅限个人非商业使用」+ OC 形象权属画师：`references/dsh-pet-indesktop/THIRD_PARTY_NOTICES.md:50-56` |
| 衍生帧序列 `frameseq/**` | 同上（声明明确派生资源沿用限制） | 同文件 `:337-338` |
| 场景 / 道具 / 服装 / 表情图层 | **不存在**，无对象可引 | 目录清点：仅 `characters/`、`chat/`(2 png)、`sounds/`、`icon.ico` |

**实测规模（本机，2026-10-21）**：webm 106 个 / 51.9 MB；已物化帧序列 12 段 / 2892 帧 / 150.5 MB；
单帧 640×360 VP8L、alpha=1、52.2 KB，**解码后 0.88 MB/帧**。对照本项目 92 张 256×256 / 2.08 MB、0.25 MB/张。

→ 素材体量与授权双重冲突（本项目 `LICENSE` = MIT，可商用）。**本文所有条目不产生任何新增资源文件。**

### 1.2 代码：只借设计，不复制源码

`references/dsh-pet-indesktop/LICENSE:1-3` = MIT（Copyright 2026 Merzlin），与本项目 MIT 相容。
但 `references/README.md:11` 规定参考项目**只读、不纳入构建**，故本文条目一律按
「读设计 → 用 C++/Qt 独立重写」执行：**不复制其 Python 源码**，不引入 ffmpeg / imageio / PySide6
（`NEXT-DIRECTIONS.md:262` 不引第三方库）。

### 1.3 不触碰的既有边界

- `NEXT-DIRECTIONS.md:258`「**不做逐帧动画 / GIF**」→ 本文**不含**任何序列帧播放器方案；
  对方帧序列播放器、解码节流、`DecodeFanoutHub` 一律不借（理由见 §五）。
- `ARCHITECTURE.md:249` 不引第三方库 → 内存自报只允许系统 API（`psapi`）。
- 本文不动任何样式、美术与可见行为。

---

## 二、基线（现状取证）

| 机制 | 现状 | 证据 |
|---|---|---|
| 立绘缓存 | **条数**上限 40（非字节预算）；逐出 O(n) 扫最久未用 | `PoseLibrary.h:136-141`、`PoseLibrary.cpp:260-276` |
| 常驻内存估算 | 硬编码「条数 × 256KB 固定值」，与真实尺寸脱钩 | `PoseLibrary.cpp:185-189` |
| 解码闸门 | 三道（后缀白名单 / 解码前尺寸 / 解码后校验），**拒绝不缩放** | `PoseImageLoader.cpp:65`、`:82-93`、`:95-110` |
| 帧驱动 | 两档 16 ms（动效）/ 40 ms（空闲） | `PetVisuals.h:20-21`、`PoseView.cpp:764-778` |
| 隐藏即停 | PoseView / 房间 / 4 款小游戏同型实现 | `PoseView.cpp:785-802`、`WhaleRoomWindow.cpp:182-190` |
| **遮挡降档** | **无**（`src/` 检索 `isExposed\|occlusion\|isMinimized` = 0 命中） | — |
| **单实例** | **无**（检索 `QLockFile\|QSharedMemory\|SingleInstance\|CreateMutex` = 0 命中） | — |
| 大图释放 | 房间窗口 `WA_DeleteOnClose=false`，图集构造期一次 `load()` → **开过一次后 ~14 MiB 常驻** | `WhaleRoomWindow.cpp:34`、`:36`、`:45-59`、`RoomUiPlugin.cpp:49,58-65` |
| 埋点 | `residentBytes()` / `FrameStats` / `TickStats` / `StartupTrace` 齐备 | `PERFORMANCE.md:24-39` |
| M14 / M15 采集 | **外部 PowerShell 采样脚本**，非进程内自证 | `PERFORMANCE.md:36-37` |
| 预算概念 | 条数上限 + tick 时间预算 2000 µs；**无字节预算、无 TTL 回收** | `PetController.h:147` |

**结论性判断**：本项目**不缺**「缓存 / 停表 / 闸门」这类基础机制，缺的是
**① 预算语义（条数 → 字节）② 大资源的生命周期回收 ③ 不可见状态的统一降档 ④ 进程内自证**。
这四项恰好是对方代码里做得最细的部分，因此本文只在这四条上取借鉴。

---

## 三、候选条目

每条固定：现状 → 借鉴点（对方参数，只读参考）→ 本项目落点 → 动作 / 收益 / 成本 / 风险 → 验收指标。

> **状态（2026-10-21）**：**O1 / O3 / O4 已落地**于 [`ROADMAP-EX13.md`](ROADMAP-EX13.md) 的 M1 / M2 / M3
> （Debug / Release CTest 各 45/45，A6 待目视确认）；O2、O5、O6 仍为候选，O8 仅备案，O7 不立项。

### O1 把「条数上限」升级为「字节预算 LRU」— **P0**

- **现状**：容量是条数 40，字节换算是**注释与估算里的硬编码**（`PoseLibrary.h:136-141`、`PoseLibrary.cpp:185-189`）。
  当前 92 张全为 256×256，40×256 KB = 10.0 MiB 恰好等价；一旦出现非 256×256 条目
  （房间图集 ≤14 MiB、贴边图、缩略图），M3 的估算与真实占用立刻脱钩。
- **借鉴点**：`references/dsh-pet-indesktop/pet/frame_cache.py:57-63` —— **硬上界** `total_bytes ≤ max_bytes`；
  **单条超预算不入缓存**（防单个大条目挤空）；`get` 刷新 LRU 序（`:36-42`）；逐空守卫（`:61-63`）。
- **落点**：`PoseLibrary.h:115-121`（`CacheEntry` 增 `qint64 bytes`）、`:141`、`PoseLibrary.cpp:260-276`、`:185-189`。
- **动作**：`kCacheCapacity=40` → `kByteBudgetBytes = 10 MiB`（沿用 M3 现值，**基线不变**）；
  逐出条件改累计字节；`put()` 时单条 > 预算则**拒收 + 告警**，不逐出现有条目；`residentBytes()` 改真实累计。
- **收益**：预算语义与 M3 对齐；抗「混合尺寸资源」退化；常驻内存从估算变实测。
- **成本**：低（单文件 + `test_pose_assets` 加 1 组断言）。**风险**：低 —— 当前 40 张 256×256 恰为 10 MiB，
  行为等价，可作为「零可见变更」的证明。
- **验收**：M3 ≤10 MiB 不变；断言「同预算下驻留仍为 40 张」+「插入 1 张超大图被拒收且不逐出既有条目」。

### O2 不可见状态的四档降频（含滞回）— **P1**

- **现状**：只有 16 / 40 ms 两档；`hideEvent` 停表。但 ① 状态机 tick 恒定 200 ms（`PetTypes.h:117`），
  托盘「隐藏」只隐藏窗口、**不停 tick**（`PetWindow.cpp:1746-1761`）；② 被其它窗口完全遮挡时无任何降档；
  ③ 锁屏 / 会话断开无处理。
- **借鉴点**：`pet/tick_governor.py:41-45` 四档 `T0 ACTIVE / T1 42ms / T2 250ms / T3 OCCLUDED 1000ms`；
  `:48-50` 降档需持续 `DOWNGRADE_HOLD_MS=800`、运动后 `ACTIVE_HOLD_MS=400` 保 T0；
  `:170-171` `visible=False → T3`；`pet/tick_driver.py:430,530` 锁屏 / 挂起强制 T3。
- **关键事实（防误立项）**：对方**也不是像素级遮挡检测** —— `T3` 的判据是「窗口不可见」，不是「被压住」。
  本项目同样**不实现像素级遮挡**（Qt 无零成本 API），只认可判定信号。
- **落点**：`PoseView.cpp:764-778`（第三档）、`PetTypes.h:117`（tick 间隔）、`PetWindow.cpp:1746-1761`、`src/view/GlobalHotkey.cpp`。
- **动作**：① `PoseView` 增「沉浸档 250 ms」（无动效且连续无交互）；② `PetController` tick 在
  「托盘隐藏 / 最小化 / `Qt::ApplicationSuspended` / 会话锁屏」下 200 ms → 1000 ms；
  ③ 滞回：动效结束后保持 400 ms 再降档。
- **收益**：不可见期唤醒 25 次/秒 → 1 次/秒；M16 口径可扩展。**诚实标注**：M15 当前已 ≈0%，
  这属于「余量加固 + 为新增定时器立规矩」，不是修可见浪费，故不列 P0。
- **成本**：中（3 处改动 + 状态判定）；**风险**：中 —— 降 tick 会牵动待机小剧场 / 分时问候的时间轴，
  实施前必须确认这些逻辑是**时间驱动（dt）而非帧计数驱动**（**待取证**）。
- **验收**：M16 扩展为「隐藏/锁屏 ≤1 次/秒」；可见行为零变化（截图对比 + 小剧场节奏回归）。

### O3 单实例门 — **P0**

- **现状**：无任何单实例保护。
- **借鉴点**：`pet/overlay_instance_gate.py:44-54` —— `QLockFile`，`STALE_LOCK_MS=30_000`，
  重复启动 `DUPLICATE_EXIT_CODE=0` 静默退出，并留痕 `.log`。
- **落点**：`src/app/main.cpp`（QApplication 之后、`PetWindow` 构造之前）。
- **动作**：`QLockFile(QStandardPaths::AppDataLocation + "/whalepet.lock")`，`setStaleLockTime(30000)`；
  拿不到锁则拉起已有实例的托盘提示（或直接退出码 0）并记一行日志。
- **收益（可证，不只是省内存）**：多开当前会同时出现 ① 双份 ~29 MB WS ② 双托盘图标
  ③ `GlobalHotkey` 同一热键**第二个注册必失败**（`src/view/GlobalHotkey.cpp`）④ SQLite 并发写
  （是否 WAL：**待取证**）。成本极低。
- **成本**：低（约 20 行 + 1 个测试）。**风险**：低 —— 需确认「调试期双开」是否被开发流程依赖。
- **验收**：`test_single_instance`（起两个进程，第二个退出码 0 且首个不受影响）；日志留痕一次。

### O4 大图 / 图集的空闲释放（双触发 + 严格判据）— **P0（本文唯一有明确 MB 收益的条目）**

- **现状**：房间窗口 `WA_DeleteOnClose=false`（由插件持有生命周期），`loadResources()` 在构造期
  一次加载 1536×2288 图集（RGBA ≈ **14 MiB**）与背景；关闭只是隐藏 → **开过一次就永久常驻**，
  是 M14「29.27 MB 空载」最容易被打破的场景。
- **借鉴点**：`pet/library.py:120` 兜底定时器 `IDLE_FRAME_TRIM_INTERVAL_MS=10_000`；
  `:1427-1431` 回收判据 =「**停播 且 线程已退出**」；`:1433-1436` 软驻留者不清显示槽；
  `:1751-1768` 事件驱动触发点（新建对象时顺带清扫）；`pet/webm_clip.py:565-576`
  「预算只改值，**不在 GUI 线程同步清扫**」。
- **落点**：`WhaleRoomWindow.cpp:34`、`:36`、`:45-59`、`:182-190`、`RoomUiPlugin.cpp:49,58-65`。
- **动作**：房间隐藏后启动**单次** 10 s 定时器（不常驻）；到期若「仍不可见且累计不可见 ≥5 分钟」
  → `m_sheet = QPixmap()`（背景仅 960×502，可保留）；`showEvent` 检测到 `m_sheet.isNull()` 重新 `load()`；
  清扫动作经 `QTimer::singleShot(0, ...)` 延后，不在 `hideEvent` 内同步做。
- **收益**：M14 在「开过房间」场景下从 ~43 MB 回到 ~29 MB。
- **成本**：低。**风险**：重开房间有一次 load + 解码延迟（**待取证**，先测再定「是否可接受」）。
- **验收**：新增 **M18「开过房间并关闭 10 分钟后 WS ≤32 MB」**；单测断言「关闭后 `sheet` 为空 / 重开可恢复」。

### O5 进程内内存自报（零开销开关 + 退出落盘）— **P1**

- **现状**：M14 / M15 的采集方式是**外部 PowerShell 脚本**（`PERFORMANCE.md:36-37`）→ 依赖人工、
  无法进 CI 门禁；`PERFORMANCE.md:11` 还记录了单次采样 28 MB ↔ 76 MB 的抖动。
- **借鉴点**：`pet/perfstats.py:36-42,59` 默认 `ENABLED=False`、打点处 `if perfstats.ENABLED:` **零分配短路**；
  `:169-173` `atexit` 自动 dump；`pet/mem_debug.py:33,64-74` 环境变量开启、**60 s 一行**、
  weakref 登记不延长寿命。
- **落点**：`src/common/AppLog.*`、`src/common/StartupTrace.h:23-60`（既有范式）、
  `PoseLibrary::residentBytes()`、`PoseView::frameStats()`、`PetController::tickStats()`。
- **动作**：新增 `src/common/MemTrace.*`：`GetProcessMemoryInfo`（psapi，系统库，不引第三方）取
  WorkingSetSize / PrivateUsage；`qEnvironmentVariableIsSet("WHALEPET_MEM_TRACE")` 开关；
  60 s 一行日志；退出时 dump 一行 JSON（含 M3 / M14 / M16 三口径）。
- **收益**：M14 / M15 从「人工外部采样」变「进程内自证」，可与 `test_docs_consistency` / 发布回归组成门禁。
- **成本**：中低（1 新文件 + 1 测试）。**风险**：低（默认关，关闭时零唤醒、零日志）。
- **验收**：关闭时无额外日志且唤醒次数不变；开启时 60 s 一行、退出 dump 一次。

### O6 预测预热（提前量 + 单槽 + 代次校验）— **P1（前置：先做 O1）**

- **现状**：分档预载 core 14 同步 + warm 25 @120 ms（`PoseLibrary.h:136-144`），补完即停；
  **没有「下一个姿态」预测**，`ensureLoaded` miss 时在 GUI 线程同步解码（`PoseLibrary.cpp:212-241`）。
- **借鉴点**：`pet/predictive_prewarm.py:151-153` 用「帧驱动 + 墙钟剩余 ≤ lead」判定；
  `lead_sec=0.35`（200~600 ms 可配，`pet/config.py:1346,2106`）；`:89` 单槽 `{name, context, gen}`；
  `:103-198` 消费唯一规则（context 一致且 gen 未变）；`:135-138` **关键坑**：掷骰产物必须照存，
  否则稳态分布从 30/10/40/20 漂到 ≈1/0/67/31。
- **迁移形态不同**：本项目没有「动画切换到点」，但有**确定性前兆** —— 时段切换（`DaySlotRules`）、
  节日换装（`FestivalRules`）、分区 hover（`PoseView::zoneAt` 三分区）、小游戏打开（`syncGameCompanion`）。
- **动作**：`PoseLibrary` 增 `prefetch(QStringList keys)`（只 warm，不改显示）；在上述四处提前 350 ms 调用。
- **收益**：消除首次切换的同步解码卡顿（单张解码耗时**待取证**）。**风险**：预取错 = 白占预算 →
  **必须走 O1 的同一字节预算**，否则会按 LRU 挤掉 core（`PoseLibrary.h:137-139` 已明文此风险）。
- **验收**：M9 命中率（现「待回填」）≥95% 可测；新增「预取浪费率」= 预取后未被使用 / 预取总数。

### O7 异步加载的看门狗纪律 — **不立项（前置未满足）**

- **现状**：全仓无 `QThread` / `QtConcurrent`（`NEXT-DIRECTIONS.md:22`），加载全在 GUI 线程同步。
- **借鉴点**：`pet/frameseq_clip.py:75-77`（`PREFETCH_STALL_MS=500` × `LIMIT=3` 后降级同步）、
  `:90` 共享预取线程 3 条、`:805-806` 丢弃过期交付；`pet/webm_clip.py:124-127`
  （`_MAX_RETIRED_READERS=1`、`_RECLAIM_JOIN_TIMEOUT=0.5s`、`_SWEEP_JOIN_TIMEOUT=0.05s`）。
- **结论**：**当前无输入，不立项**。仅把纪律写进 §六 边界：将来引入异步加载时，
  「每次 `wait()` 必须有显式超时」「降级必须可观测」「不在 GUI 线程 `wait()`」三条必须满足。

### O8 素材供给的发布纪律 — **P2（仅备案，不立项）**

否决外部素材后本项目无「素材生成」输入。仅备 4 个参数，供将来「语料包 / 主题包」参考：
延迟 5 s 起手（`pet/frameseq_provision.py:234`）、每轮起手上限 120 s（`:2268-2271`）、
失败指数退避 300 s×2^(n-1) 封顶 6 h（`:263-265`）、磁盘余量门 `< max(1 GiB, 源×20)` 不起手（`:2275`）、
互斥 `QLockFile` stale 30 s（`:2287-2291`）。

---

## 四、优先级矩阵

| 优先级 | 条目 | 理由 |
|---|---|---|
| **P0** | **O1、O3、O4** | O1 是其余条目的预算前置（零可见变更）；O3 修可证缺陷（热键/DB/托盘冲突）；O4 有明确 ~14 MB 收益。**已立项 `EX13`**（M1 / M2 / M3） |
| **P1** | O2、O5、O6 | 需要一个前置取证或一次小幅设计；O6 依赖 O1 |
| **P2 / 备案** | O8 | 当前无输入，只留参数备忘 |
| **不立项（已论证）** | O7、§五 全部 | 前置条件不满足或与既有边界冲突 |

**建议落地节奏**：`EX`（一轮）→ O1 + O4（同为资源生命周期，一起改 `PoseLibrary` / `WhaleRoomWindow` 更省回归成本）；
下一轮 → O3 + O5（可与发布回归合并）；O2 / O6 待取证后再排。

---

## 五、明确不借鉴（避免重复立项）

| 机制 | 对方做法（证据） | 不借的理由 |
|---|---|---|
| 帧表不物化 | 路径按编号现推 + `meta.json` 为权威（`pet/frameseq_clip.py:137-178`，省 ≈110 MB） | 省 110 MB 的前提是**有序列帧**；本项目边界禁止逐帧动画，无输入 |
| 解码节流 `decode_throttle` | 消费端 `interval×divisor` + 入队背压（`pet/webm_clip.py:1734-1744`） | 绑定 ffmpeg 子进程消费链，无子进程即无输入 |
| `DecodeFanoutHub` 共享解码 | 环形缓冲 4、速度不等即不共享（`pet/decode_fanout.py:58-65`） | 服务于**多实例**；本项目要做单实例（O3），方向相反 |
| ffmpeg 进程回收族 | `_MAX_RETIRED_READERS=1`、有界 join、re-arm 握手 | 本项目无解码子进程（O7 只留纪律条款） |
| 素材按需生成 / 下载 | `pet/frameseq_provision.py` 全流程 | 素材全否决（1.1），无输入 |
| 首帧预算 + pin 软上限 | 默认 8 MB（4~64）、pin 可把预算转软上限（`pet/webm_clip.py:533-555`） | pin 是为「多库共享 + weakref 双阶段逐出」服务的；单库单实例用 O1 的硬预算即可 |
| 序列帧播放器本体 | `FrameSeqClip` + 24 fps 帧推进 | 直接违反 `NEXT-DIRECTIONS.md:258` |

---

## 六、边界（越线即返工）

- **不引入 `references/dsh-pet-indesktop` 任何素材**，不做「可选下载」，不派生；不复制其源码；
  不引 ffmpeg / imageio / PIL / PySide6。
- 不做逐帧动画 / GIF；**不做像素级遮挡检测**（无低成本判据，对方也未做）。
- 新增预算 / 降档 / 回收机制**不得改变可见行为**（姿态、节奏、观感）；否则属行为变更，需先立 P 阶段。
- 任何「清扫内存」动作**不得在 GUI 线程同步执行**（借 `pet/webm_clip.py:565-576` 口径：预算只改值，清扫延后）。
- 将来引入异步加载时，必须满足：每次 `wait()` 有显式超时数字、降级可观测、不在 GUI 线程 `wait()`。

---

## 七、立项规则

1. **先取证后优化**（沿用 `NEXT-DIRECTIONS.md:269`）：O6 的「单张同步解码耗时」与 O4 的「重开房间重载耗时」
   必须先实测；未测不准写「更快」。
2. **一个候选一个阶段**：O1 + O4 可合并为一个 `EXn`；O3 + O5 可合并为下一个 `EXn`。
3. **回归口径**：触碰 `PoseLibrary` / `PoseImageLoader` / `WhaleRoomWindow` / `cmake/*` / 资源清单时，
   `test_pose_assets` + `test_observability` + CTest（Debug + Release）**同轮完成**（`README.md` §六.5）。
4. **收尾三件事**：`PERFORMANCE.md` 指标表同步（M3 口径变更、新增 M18 / M19）+
   `docs/README.md` 索引刷新 + 踩坑登记（无踩坑须写明原因）。
5. **崩溃一律交回用户**（`README.md` §六.1），本文所有候选的实现过程同样受此约束。
