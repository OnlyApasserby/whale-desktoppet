# WhalePet · 性能基线表（唯一口径）

> **本文件是性能口径的单一真源**。任何「变快了 / 变慢了」的结论必须引用本文件的指标编号与采集方法，
> 不接受「感觉更快」。历史文档中的旧口径（`PRESENTATION.md` §6、`ROADMAP-P6-Fin.md` 的内存/线程数）
> 若与本文件冲突，以本文件为准，旧值仅作为历史记录保留。

---

## 一、采样口径（先定规则，再看数字）

1. **多次采样取稳态**：进程内存单次读数会在 28 MB ↔ 76 MB 之间抖动（`docs/pitfalls/p1/P-005`），
   必须等窗口静置后再采，且至少 3 次取中位数。
2. **固定采样条件**：Release 产物、无调试器附加、无 Qt Creator 运行中、系统空闲（本机不做其它编译）、
   桌宠位于主屏可见区域、无小游戏窗口、无外部进程插件。
3. **静置时长**：冷启动完成后静置 **60 s** 再采 CPU / 内存（覆盖 core+warm 预载完成的时点）。
4. **时间基准**：所有耗时用 `QElapsedTimer` 进程内单调时钟；**禁止**用系统墙钟做差值
   （P4 曾因 elapsed 值泄漏到内容层产生 1970 时间戳，`docs/pitfalls/p4/P-026`）。
5. **采集环境**：Windows + Qt 6.8.4 + MSVC（`docs/BUILD.md` 基线）；产物路径 `build/Release/WhalePet.exe`。

---

## 二、指标表

| 编号 | 指标 | 目标 / 阈值 | 当前基线 | 采集方式 |
|---|---|---|---|---|
| **M1** | 立绘引用覆盖率 | ≥ 70% | **100%（93/93）**，口径 = 代码字面量引用（剔除 `PoseNames.h` / `PoseLibrary.cpp`、剥掉 `//` 注释） | `python tools/audit_poses.py` |
| **M2** | 预载冗余率 | 0% | **0%** | `test_pose_assets` 硬断言 + 审计脚本 |
| **M3** | 常驻立绘内存 | ≤ 10 MiB | **10.0 MiB**（EX13 起 = **字节预算** 10 MiB 主约束 + 条数安全上限 40 的**双闸**；256×256 资源下与旧「40 条」等价） | `PoseLibrary::residentBytes()`（真实累计）/ `budgetBytes()` |
| **M5** | 索引一致率 | 100% | **100%（93/93）**（`poses.json` 已落地，A1~A3 门禁） | `test_pose_assets` 第 6 组 + 审计脚本 |
| **M7** | 零引用存量 | 持续下降 | **0 张** | 审计脚本（`refs` 为空计数） |
| **M9** | 预载命中率 | ≥ 95% | **埋点已接入（2026-10-20）**，基线待回填 | `PoseLibrary::fetchStats()` / `hitRate()`（统计点 = `ensureLoaded`，预载不计入） |
| **M10** | 加载失败率 | 0% | **0%** | `qWarning` `[PoseImageLoader]` 计数 |
| **M11** | 资源门禁有效性 | 全绿 | **✅ 全绿**（尺寸/格式/损坏/分档/缓存 + 索引三方一致性 A1~A9） | `test_pose_assets` |
| **M12** | 冷启动分点耗时 | 首帧 < 500 ms | **517 ms（中位数，3 次采样 467 / 768 / 517）** —— **未达标**，瓶颈见 §3.1 | `StartupTrace` 的 `[Startup]` 日志 |
| **M13** | 状态机 tick 单次耗时 | P99 < 2 ms | **典型 6–10 µs**（`lastUs`）；前 50 次 `maxUs` 为 2968 / 176 / 151 µs，**启动初期有 1 次超预算尖峰** | `PetController::tickStats()` / `[PetController] tick 统计` |
| **M14** | 空闲内存（稳态） | < 30 MB | **29.27 MB**（WorkingSet，P1 实测） | 外部采样脚本（§三） |
| **M15** | 空闲 CPU | < 5% | **≈ 0%**（P1 实测） | 外部采样脚本（§三） |
| **M16** | 帧定时器唤醒次数 | 隐藏时 **0**；可见空闲 ≤ 25 次/秒 | 可见空闲 **≈25 次/秒**（40ms 档）；隐藏期间停止（`hideEvent` 停表，`showEvent` 恢复） | `PoseView::frameStats()`（frames / lastGapUs / maxGapUs） |
| **M17** | 拖动位移合并率 | `flushes / moves` ≤ 0.7 | 未实测（16ms 单次定时器合并；单测以 `dragFlushCount() < dragMoveEventCount()` 断言机制生效） | `PetWindow::dragMoveEventCount()` / `dragFlushCount()` |
| **M18** | 房间图集空闲释放 | 关闭且累计不可见 ≥5 min 后 WS ≤ 32 MB | **待实测**（EX13 新增；释放 1536×2288 图集 ≈14 MiB，保留背景 960×502 ≈1.9 MiB） | `WhaleRoomWindow::sheetLoaded()` / `approxResidentBytes()` + 外部采样（§三） |

---

## 三、M12 / M13 的采集步骤（P12 新增）

### 3.1 M12 冷启动分点

`src/common/StartupTrace.*` 在**静态初始化期**启动秒表，`main()` 与 `PetWindow::showPet()`
埋入固定分点；`PoseView::paintEvent` 记录首帧。每个分点输出一行：

**本机实测（2026-10-19，Release，3 次中位数，取其中一次完整样本）**：

```
[Startup] app-created        59971 us   ← QApplication + 平台插件
[Startup] qss-loaded         62047 us   ← +2.1 ms（两份 qss 读取拼接）
[Startup] assets-ready       68354 us   ← +6.3 ms（assets.qrc 初始化 + 图标）
[Startup] window-built      439823 us   ← +371.5 ms（PetWindow 构造 = 22 个 setup*）
[Startup] preload-done      450940 us   ← +11.1 ms（core 14 张同步解码）
[Startup] window-shown      458713 us   ← +7.8 ms
[Startup] controller-started 463078 us  ← +4.4 ms
[Startup] services-ready    511651 us   ← +48.6 ms（插件 / 外部进程 / 设置应用）
[Startup] first-frame       517336 us   ← +5.7 ms（首帧绘制）
```

**结论**：**`PetWindow` 构造独占约 72% 的冷启动**（371 / 517 ms），其余各段均在 50 ms 以内。
3 次采样为 **467 / 768 / 517 ms**，中位数 **517 ms**，略超 500 ms 目标。
这与 `NEXT-DIRECTIONS.md` E5「组合根 22 个 `setup*` 全在构造函数里同步执行」的判断一致；
优化方向是把「首帧必需 / 可延迟」两段拆开，**不在 P12 实施**（属行为改动）。

采集方式（二选一）：

1. **Qt Creator（推荐）**：以 Release 配置运行 `WhalePet`，在「应用程序输出」面板过滤 `[Startup]`；
   取 `first-frame` 相对 `app-created` 的差值作为**冷启动到首帧**。
2. **命令行**：设置环境变量 `QT_FORCE_STDERR_LOGGING=1` 后启动 `build/Release/WhalePet.exe`，
   重定向 stderr 到文件；有界等待若干秒后结束进程，再读文件。

> 口径注意：`first-frame` 记录的是**第一次 `PoseView::paintEvent`**。构造函数里的
> `setPoseImmediate()` 只 schedule 重绘，因此该点通常在 `show()` 之后、`app.exec()` 首个事件循环内，
> 属于「可见首帧」的合理近似；若要严格区分「首帧绘制」与「首帧上屏」，需额外接
> `QWindow::frameSwapped`（未做，属后续项）。

### 3.2 M13 tick 耗时

`PetController` 每个 200ms tick 记录 `count / lastUs / maxUs / overBudget`，并广播 `tickMeasured(qint64)`；
单次超过 `kTickBudgetUs = 2000` 时打印一次告警（30 s 节流）：

```
[PetController] tick 超过预算: 3210 us / 2000 us，累计 3 次
```

单测 `test_observability` 断言：tick 在 3 s 内至少发生 2 次、`maxUs >= lastUs`、
单次耗时 < 200 ms（防止「卡到整秒」这类明显异常被写成通过）。

**本机实测（3 次，各 12 s）**：

| 采样 | 前 50 次 `maxUs` | `lastUs`（稳态） | 超预算次数 |
|---|---|---|---|
| 1 | 2968 µs | 7 µs | 1 |
| 2 | 176 µs | 10 µs | 0 |
| 3 | 151 µs | 6 µs | 0 |

**结论**：稳态 tick 开销在**微秒级**（远低于 2 ms 预算）；唯一一次 2.97 ms 尖峰出现在启动后
前 10 s 内（与数据库首写 / 首帧同窗口），**此后无持续超预算**。该尖峰不构成拆线程的理由；
若后续出现「每分钟多次超预算」，才按 §四 的决策路径处理。

> 说明：200ms 周期下 2 ms 预算意味着 **1% 的 UI 线程占用**；本项目全部周期性任务都在 GUI 线程
> （零 `QThread` / `QtConcurrent`），该阈值是判断「是否需要拆线程」的唯一量化门槛。

### 3.3 M14 / M15 外部采样

```powershell
# 冷启动后静置 60s，连续采 3 次取中位数（口径见 §一）
$p = Get-Process WhalePet
1..3 | ForEach-Object {
    Start-Sleep -Seconds 2
    [pscustomobject]@{
        WorkingSetMB = [math]::Round($p.WorkingSet64 / 1MB, 2)
        PrivateMB    = [math]::Round($p.PrivateMemorySize64 / 1MB, 2)
        Threads      = $p.Threads.Count
    }
}
```

CPU 用任务管理器「空闲 60 s 平均」或 `typeperf`；不得用单点瞬时值。

---

## 四、已知缺口与冲突裁决

| 项 | 状态 | 说明 |
|---|---|---|
| M9 预载命中率 | **埋点已接入，基线待回填** | 计数器落在 `ensureLoaded()`（显示期唯一闸口）：`requests` / `hits` / `negativeHits` / `misses` / `decodeFails`，每 200 次请求打一行 `[PoseLibrary] M9 命中率`。需要在真实使用一段时间后回填基线 |
| M16/M17 新指标 | 已埋点，基线待实测 | 帧唤醒与拖动合并率均为 EX12 新增；`PoseView::frameStats()` 与 `PetWindow::drag*Count()` 提供读数 |
| 内存基线冲突 | **已裁决** | `docs/pitfalls/index.md` 记 WS ≈ 29.27 MB，`ROADMAP-P6-Fin.md:55` 记 Threads=16 / WS ≈ 109 MB。两次测量都**没有记录采样条件**，无法互相校验；本文件以「§一 采样口径 + 多次取中位数」为唯一有效口径，旧 109 MB 值作废、不再引用 |
| CPU 剖析 / 火焰图 | 未做 | `ROADMAP-P6-Fin.md:58` 自认未做；M12 已定位到「构造期占 72%」这一粒度，火焰图优先级下降 |
| 冷启动超标（517 ms > 500 ms） | **已裁决：不修复，作为已知缺陷登记** | 瓶颈是 `PetWindow` 构造（22 个 `setup*` 同步执行）。2026-10-20 owner 决策：**维持现状**，不实施延迟装配（`NEXT-DIRECTIONS.md` E5 随之关闭）；缺陷说明见根目录 `README.md`「已知缺陷」。**0.4.0 发布冒烟另录得单次 492 ms**（`[Startup] first-frame`，样本数 1、未按 §一 口径 3 次取中位数），仅作趋势观察，**不作为达标依据** |
| `test_smoke 0.18s` | 不是启动耗时 | 那是 offscreen 测试进程耗时，不可引用为启动性能 |

---

## 五、与本文件相关的门禁

| 门禁 | 位置 | 作用 |
|---|---|---|
| `test_observability` | `cmake/Tests.cmake` | M12 分点单调性、M13 统计累计与归零 |
| `test_pose_assets` | `cmake/Tests.cmake` | M2 / M3 / M10 硬断言（EX13 起含**字节预算**：按字节逐出 / 单条超预算拒收 / 非正预算视为不变） |
| `test_room_residency` | `cmake/Tests.cmake` | M18 机制：不可见达阈值才释放 / **可见时不释放** / 重开自动重载 / 背景保留 |
| `test_docs_consistency` | `cmake/Tests.cmake` | 文档计数与实际资源 / 代码真源一致（含测试目标数、版本号、qss） |
| 发布回归 | `docs/TESTING.md` §8 | 发布级冒烟（干净 PATH 存活），不含性能阈值 |

> 变更本文件任何阈值时，必须同轮更新对应测试或在该行标注「待接入」，不得只改文档。
