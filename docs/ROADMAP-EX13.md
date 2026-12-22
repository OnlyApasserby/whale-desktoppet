# EX13 · 资源生命周期治理（O1 / O3 / O4）

> 阶段性质：**扩展阶段**（主目标已交付、不涉及核心功能变动），编号 `EX13`。
> 依据：[`NEXT-DIRECTIONS2.md`](NEXT-DIRECTIONS2.md) §三 O1 / O3 / O4（2026-10-21 对
> `references/dsh-pet-indesktop` **代码逻辑**的只读研判；其美术资源已按授权裁决**全部否决、零引入**）。
> 目标：把资源占用从「靠常量算得对」升级为「**靠预算与生命周期管得住**」；
> **不改变任何可见行为、不改任何素材、不引任何第三方库**。

---

## 1. 范围

| # | 里程碑 | 条目 | 交付内容 | 落点 |
|---|---|---|---|---|
| M1 | **O1** | 立绘缓存「条数上限」→「**字节预算**」 | `CacheEntry` 记真实字节；`kCacheBudgetBytes = 10 MiB` 为**主约束**、`m_capacity = 40` 保留为**安全上限**（双闸）；`put()` 单条超预算→**拒收 + 告警**；逐出判据改「超条数 **或** 超预算」，并加**逐空守卫**（至少留 1 条）；`residentBytes()` 从「条数 × 256 KB」改为**真实累计** | `view/PoseLibrary.h:115-121`、`:141`、`PoseLibrary.cpp:185-189`、`:260-276`、`:201-210` |
| M2 | **O3** | **单实例门** | 新增 `SingleInstanceGuard`（`QLockFile`，stale 30 s，`tryLock(0)`）；重复启动记一行日志并**退出码 0**；`WHALEPET_ALLOW_MULTI=1` 为开发期逃生阀 | 新增 `common/SingleInstanceGuard.{h,cpp}`；`app/main.cpp:82-87` 之间插入 |
| M3 | **O4** | 房间图集**空闲释放** | 房间隐藏 → 单次 10 s 检查 → 累计不可见 ≥5 min 且仍不可见 → 经 `singleShot(0)` 释放 `m_sheet`（≈14 MiB，**保留背景**）；`showEvent` 检测 `m_sheet.isNull()` 重新加载；新增 `sheetLoaded()` / `approxResidentBytes()` 诊断 | `view/WhaleRoomWindow.h:64-65`、`:74`；`WhaleRoomWindow.cpp:34`、`:36`、`:45-59`、`:172-190`、`:102-104` |

三条**互不依赖**；按 M1 → M2 → M3 串行只为把回归面切成三份（每条独立可验收、独立可回滚）。

### 1.1 M1（O1）实现规格

| 项 | 取值 / 规则 |
|---|---|
| 预算常量 | `static constexpr qint64 kCacheBudgetBytes = 10LL * 1024 * 1024;`（沿用 M3 现值，**基线不变**） |
| 双闸语义 | `m_capacity = 40` 保留（`setCapacity()` 与其测试 `test_pose_assets.cpp:503` 不受影响）；预算为**主约束**，条数为**安全上限** |
| 条目开销 | `CacheEntry::bytes = pixmap.width() * pixmap.height() * 4`（ARGB32 假设，与 M3 口径一致） |
| 单条超预算 | `put()` 直接返回 `false` + 一行 `qWarning`，**不插入、不逐出既有条目**（对齐 O1 借鉴点「防大条目挤空」） |
| 逐出判据 | `while (m_cache.size() > m_capacity \|\| residentBytes() > kCacheBudgetBytes)` 取最久未用；**逐空守卫**：只剩 1 条时停止逐出 |
| 新增访问器 | `qint64 budgetBytes() const`、`void setBudgetBytes(qint64)`（后者仅供测试与将来设置项） |
| 不变项 | `PoseImageLoader` 三道闸门、256×256 严格口径、core/warm 分档与 120 ms 节奏**一律不动** |

**等价性证明（写进交付记录）**：当前 93 张全为 256×256，`40 × 256 KB = 10 MiB` 与预算同值，
故 M1 落地后**驻留张数与命中行为应与实施前完全一致**；`test_pose_assets` 的三处等式断言
（`:537`、`:638`）与容量断言（`:503`）**不改也应通过**——若不等，说明实现口径写错，不得改断言迁就。

### 1.2 M2（O3）实现规格

| 项 | 取值 / 规则 |
|---|---|
| 类接口 | `class SingleInstanceGuard { bool tryAcquire(); void release(); qint64 holderPid() const; QString lockPath() const; }` |
| 锁路径 | `QStandardPaths::writableLocation(AppDataLocation) + "/whalepet.instance.lock"`；**先 `QDir().mkpath()`** |
| stale | `setStaleLockTime(30_000)`、`tryLock(0)`（不阻塞启动） |
| 插入点 | `main.cpp` 的 `applog::install()`（`:82`）**之后**、`setQuitOnLastWindowClosed`（`:87`）**之前**——保证留痕可落盘 |
| 重复启动 | `qInfo("[SingleInstance] already running pid=%1")` → `return 0` |
| 逃生阀 | `WHALEPET_ALLOW_MULTI=1` 时跳过（开发期双开 / 排障） |
| **不放** `DataPaths::resolve().directory` 的理由 | 便携版该目录是安装目录，可能落在只读介质；`AppDataLocation` 语义为「每用户一份」 |

### 1.3 M3（O4）实现规格

| 项 | 取值 / 规则 |
|---|---|
| 新常量 | `kIdleCheckMs = 10_000`、`kIdleReleaseAfterMs = 5 * 60 * 1000` |
| 新成员 | `QTimer *m_idleReleaseTimer`（`setSingleShot(true)`）、`qint64 m_hiddenAtMs = -1` |
| `hideEvent` | 停表（既有 `:185-187`）→ 记 `m_hiddenAtMs` → 启动检查定时器 |
| 检查逻辑 | 可见 → 放弃；不可见但不足 5 min → **按剩余时间续排**（仍是单次定时器，无常驻）；满足 → `QTimer::singleShot(0, this, …)` 延后执行释放 |
| 释放动作 | 仅 `m_sheet = QPixmap()` + `qInfo("[WhaleRoomWindow] released spritesheet")`；**`m_background` 保留**（960×502 ≈1.9 MiB，重载需重采样） |
| 重载 | `showEvent`：`if (m_sheet.isNull()) loadSpritesheet();`（把现有 `loadResources()` 拆出 `loadSpritesheet()`，`loadResources()` 保持原语义供构造期调用） |
| 新增诊断 | `bool sheetLoaded() const`、`qint64 approxResidentBytes() const`（供 M18 与单测读取） |
| 不动项 | `WA_DeleteOnClose=false`（插件持有生命周期）、插件创建/复用路径（`RoomUiPlugin.cpp:58-90`）、40 ms 帧定时器的启停 |

---

## 2. 明确不做

- **不做 O2**（四档降频 / 遮挡降档）：需先取证「待机小剧场等行为是否时间驱动」，另轮立项。
- **不做 O5**（进程内内存自报）：本轮 M18 仍用现有外部采样口径；不新增 `psapi` 依赖。
- **不做 O6**（预测预热）：依赖 M1 预算先落地，且需先测「单张同步解码耗时」。
- **不做像素级遮挡检测**：Qt 无零成本判据，参考项目也未实现。
- **不改 `WA_DeleteOnClose`**：会把窗口生命周期从插件夺走，属插件契约变更。
- **不释放 `m_background`**：收益仅 ≈1.9 MiB，且重载要重采样，性价比不足。
- **不改 `PoseImageLoader` 三道闸门 / 256×256 口径 / 分档预载参数**：M1 只换预算语义，不动加载路径。
- **不做进程工作集 trim**（`SetProcessWorkingSetSize` 之类）：会干扰 M14 的稳态口径。
- **不引入任何素材、不复制参考项目源码、不引第三方库、不动 qss**。

---

## 3. 验收标准（A1~A6）

| 项 | 条件 | 判定方式 |
|---|---|---|
| A1 构建 | Debug / Release 退出码 0 | `cmake --build build --config Debug/Release` |
| A2 测试 | CTest **45 个目标**全绿（新增 `test_single_instance`、`test_room_residency`，须同轮注册进 `cmake/Tests.cmake`） | `ctest -C Debug/Release` |
| A3 产物 | **无新增资源**：`assets.qrc` 清单不变，便携版 / 安装包体积与文件清单不变 | 打包清单核对 |
| A4 文档 | 本文件 + `NEXT-DIRECTIONS2.md`（O1/O3/O4 标「已落地 EX13」）+ `PERFORMANCE.md`（M3 口径说明 + 新增 **M18**）+ `README.md`（索引 / 测试目标数 45）+ `pitfalls/index.md`（EX13 行） | 文档对照 + `test_docs_consistency` |
| A5 行为 | **零可见变更**：M3 ≤10 MiB、M14 空载 <30 MB、M15 ≈0%、M16 可见空闲 ≈25 次/秒均不回退；`test_pose_assets` 既有断言**不改**仍全绿 | CTest + 采样 |
| A6 用户确认 | ① 双开第二个进程静默退出、首个不受影响；`WHALEPET_ALLOW_MULTI=1` 可双开<br>② 开房间 → 关闭 → 挂 10 min → WS 回落至 ≤32 MB；重开房间无异常<br>③ 立绘切换手感与命中率无变化 | 人工 |

---

## 4. 风险与取舍

| 风险 | 影响 | 处置 |
|---|---|---|
| `residentBytes()` 等式断言（`test_pose_assets.cpp:537`、`:638`）依赖「256×256×4」口径 | 中：若设备像素比 / 位深不为 32 bpp，等式会偏 | 实现固定按 `width*height*4` 记账（与 M3 口径一致并在头文件注明假设）；落地后**先跑该测试**再继续 |
| `put()` 拒收超预算条目改变既有行为 | 低：当前无任何 >10 MiB 的单张图进入缓存，`loadOne` 路径不受影响 | 拒收路径只对「单条 > 预算」生效，并在日志中显式记 key 与字节数 |
| 开发期双开被单实例门挡住 | 中：影响调试习惯 | `WHALEPET_ALLOW_MULTI=1` 逃生阀；文档写明 |
| 便携版数据目录在安装目录（可能只读） | 中：锁文件建不出来会导致启动失败 | 锁文件固定放 `AppDataLocation`；创建失败时**降级为「不启用单实例」**并记一条 warning（不得因锁失败而拒绝启动） |
| `QLockFile` 同进程第二次 `tryLock` 的行为在测试里是否稳定 | 中：`test_single_instance` 可能无法用双 guard 同进程断言 | 先按同进程双 guard 实现；若实测不稳，改用 `QProcess` 起自身子进程断言退出码（备选方案写入测试注释） |
| 释放图集后重开房间有一次重载 | 低（**待取证**）：需实测 `load()` + 首次绘制耗时 | 若实测 >100 ms，回退方案为「保留缩放副本（960×502 已裁格）」而不是原图集，成本另评估 |
| 释放与绘制竞态 | 低 | `paintEvent` 已有 `m_sheet.isNull()` 提前返回（`WhaleRoomWindow.cpp:102-104`），且窗口隐藏时不绘制；释放经 `singleShot(0)` 延后到事件循环 |
| 5 min 阈值过短导致频繁重载 | 低：频繁开关房间的用户会看到重复加载 | 阈值取 5 min（隐藏后才开始计时），并保留常量便于后续设置化 |

---

## 5. 交付记录

| 日期 | 内容 | 结论 |
|---|---|---|
| 2026-10-21 | 阶段规划建立（范围 / 规格 / 明确不做 / A1~A6 / 风险） | owner 确认，进入实施 |
| 2026-10-21 | **M1 / O1 落地**：`CacheEntry.bytes` + `kCacheBudgetBytes = 10 MiB` 主约束 + `capacity=40` 安全上限（双闸）+ 单条超预算拒收 + 逐空守卫；`residentBytes()` 改真实累计；`test_pose_assets` 新增 2 例（`byteBudgetEvictsByBytes` / `putRejectsOversizedPixmap`），**既有 3 处等式断言未改即通过** | 待 A6 |
| 2026-10-21 | **M2 / O3 落地**：新增 `common/SingleInstanceGuard`（`QLockFile`，stale 30 s，锁不可用/目录不可建时**降级放行**）+ `main.cpp` 接线 + `WHALEPET_ALLOW_MULTI` 逃生阀；新增 `test_single_instance`（4 例） | 待 A6 |
| 2026-10-21 | **M3 / O4 落地**：隐藏后单次 10 s 检查、累计不可见 ≥5 min 释放图集（≈14 MiB，背景保留）、`showEvent` 自动重载；新增 `test_room_residency`（5 例） | 待 A6 |
| 2026-10-21 | **Debug 45/45、Release 45/45**（CTest，`--timeout 120`）；测试目标 43 → 45 并同轮更新 `docs/README.md` §二.6；踩坑登记 P-122 / P-123 | A1 / A2 通过 |
