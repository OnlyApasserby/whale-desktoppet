# 表现层与立绘设计（PRESENTATION）

## 1. 立绘资产

- 来源：`references/dsh-whale-musume/assets/generated/`（92 张）+ 本项目新增的贴边立绘
  `dsh-whale-peek-bottom.webp`，共 **93 张 webp** 静态立绘。
- 命名：`dsh-whale-state-<key>.webp`，与本项目**保持同名**，作为 pose 名映射（见 `STATE-MACHINE.md`）；
  另有 4 张**贴边立绘**独立成族 `dsh-whale-peek-<scene>.webp`（`home` / `bottom` / `settings` /
  `workbench`，见 §3.1），其中 `peek-bottom`（底边）为本项目新增（参考项目只有 3 张 peek）。
- 落位：立绘的**唯一真源是 `assets/poses/poses.json`**——新增 / 重命名 / 改档位都改索引，
  再跑 `python tools/gen_pose_names.py` 重生成 `src/core/PoseNames.h` 与 `assets/assets.qrc` 的 poses 段；
  手工改这两处会被 `test_pose_assets` 的 A1~A9 门禁拦下（见 `docs/POSE-ASSETS.md` §S1.3）。
- 分类概览：

| 类别 | 示例 | 数量级 |
|---|---|---|
| 基础状态 | idle-cute / waiting / thinking / afk / sleep / night / wink | ~10 |
| 情绪 | blush / angry / curious / teasing / bold / abstract | ~8 |
| 结果 | success / failure / celebrate / levelup / achievement / star | ~8 |
| 互动分区 | react-head / react-belly / react-tail / pick-up / tail-swing | ~6 |
| 日常小剧场 | daily-coffee / stretch / eat / gaming / painting / picnic … | ~12 |
| 表情梗 | meme-kyun / omg / doge / sike / worship / peace / doubt … | 18（其中 **10 项**接入关键词映射） |
| 节日 | festival-christmas / halloween / mid-autumn / spring / festival-valentine | 5 |
| 其他 peeks | home-peek / home-bottom / settings-peek / workbench-peek | 4 |

> **立绘的实际接入路径以代码为准**：2026-10-04 起，一批此前闲置的立绘已激活——日间待机小剧场池、
> 长时间待机睡眠循环（`sleep` ↔ `daily-stretch`）、满值摇尾巴（`tail-swing`）、每日任务 / 全成就 /
> 每日 3 局的一次性表现（`daily-done` / `meme-smug` / `celebrate`）、分时问候（`greet`）、工作报错
> （`failure`）、热词（`balance-low` / `tool`）、盛夏晴天（`daily-melt`）以及**回收站清理提醒**
> （`sweep`）。逐项对照见 `docs/POSE-ASSETS.md` 附录 A「2026-10-04 增量修订」；回收站提醒的功能说明与
> 使用方式见根目录 `README.md`。

### 1.1 节日换装（静息态，新增）

5 张节日立绘**本就已随 93 张清单打包**（`assets/poses/` + `PoseNames.h` + `assets.qrc`），
此前没有任何代码路径会输出它们；本次让它们成为**静息态立绘**：

| 节日 | 日期 | pose key |
|---|---|---|
| 春节 | 农历新年（表驱动，2026-02-17 / 2027-02-06） | `festival-spring` |
| 中秋 | 农历八月十五（表驱动，2026-09-25 / 2027-09-15） | `festival-mid-autumn` |
| 万圣节 | 公历 10-31 | `festival-halloween` |
| 圣诞节 | 公历 12-25 | `festival-christmas` |
| 情人节 | 公历 02-14 | `festival-valentine` |

- 判定：纯函数 `core::festivalPoseOf()`（`src/core/FestivalRules.h`），按本地自然日查表，
  非节日返回 `nullptr` → 回落原默认待机立绘（零回归）。
- 生效范围：**仅静息态**（详见 `STATE-MACHINE.md` §5.1）；忙（`workStateIsBusy()`）、
  深夜（`daily-pajama`）、挂机 `afk` / `thinking`、浏览 / 游戏 / 离开、以及一次性互动姿态均不换装。
- 视觉手段与其它立绘**完全一致**：静态 webp + 程序化动效（呼吸 / 拖拽 / 点击回弹 / 特效），
  不新增渲染分支、不加滤镜。
- 贴边期间由探头立绘接管（§3.1），离开边框后自动恢复「此刻应有的姿态」（含节日立绘）。

## 2. 渲染方案（静态立绘 + 程序化动效）

**不做逐帧动画。** 所有「动」由 Qt 动画在静态 webp 上程序化生成：

| 效果 | 实现手段 | 用途 |
|---|---|---|
| 呼吸/待机微动 | **`QTimer` 帧驱动**（16ms / 40ms 两档），逐帧对缩放做周期性微幅变化（**未用 `QPropertyAnimation`**） | 让待机不呆板 |
| 拖拽摇摆 | 按光标位移方向对旋转角做插值 | 被拎起时自然摆 |
| 拖拽惯性 | 松手后按瞬时速度滑行 + 旋转回正 | 参考 whale 惯性参数 |
| 状态过渡遮断 | 「下压 → 换图 → 弹起」三段动画 | 避免叠影/闪黑 |
| 点击反馈 | 快速缩放回弹 + 位移 | 即时反馈 |
| 随机闪现（EX6） | 帧驱动的「缩到最小 + 完全透明 → 位移 → 弹回」（260ms），出现端一次 `star` 粒子 | 瞬时更换屏幕位置时的观感，见 §3.2 |
| 特效 | `heart` / `star` / `particle`（自绘 QWidget 或 pixmap 粒子） | 摸头/三连击 |

- 立绘容器用**透明背景**的 `QLabel`/自绘 `QWidget`，按 pose 换 `QPixmap`。
- 立绘**不加滤镜**（沿用 whale 约定），仅做几何变换与透明度。

### 2.1 特效触发规则（P2 增补）

| 规则 | 说明 |
|---|---|
| 一次操作一次迸发 | 由 `PoseResult.fxSerial` 去重（状态机每 tick 重推缓存结果，序号不变 → 不重放） |
| 强制最小间隔 | `kFxMinGapMs` = **500ms**，**所有特效类型共用**；间隔内的新触发**直接丢弃**（不排队、不补播） |
| 同类清理 | 迸发前先清掉同类残留粒子，避免新旧两批叠加被看成「持续迸发」 |
| 不受限 | 点击反馈（下压/上顶的缩放回弹）**不**计入该间隔，保留连点手感 |

> 根因与踩坑：`docs/pitfalls/` `TRAP-P2-009`。相关常量集中在 `src/common/PetVisuals.h`。

## 3. 窗口行为

| 项 | 设计 |
|---|---|
| 窗口标志 | `Qt::FramelessWindowHint \| Qt::WindowStaysOnTopHint \| Qt::Tool \| Qt::WindowDoesNotAcceptFocus`（另加 `WA_ShowWithoutActivating`；**不抢焦点**，避免压住右键菜单，见 `docs/pitfalls/` `TRAP-P2-011`） |
| 背景 | `setAttribute(Qt::WA_TranslucentBackground)` |
| 尺寸 | 默认约 200px（可配置），随立绘等比 |
| 拖拽 | 移动超过 4px 才进入拖拽（避免误触） |
| 启动位置 | **每次启动都把桌宠放到当前主屏可用区域的几何中心**；不恢复上次坐标，分辨率调整 / 显示器增删后仍精确居中 |
| 多显示器 | 越界时夹回可见区域；运行期屏幕几何 / 可用区域变化、显示器增删同样夹回可见区域 |
| 退出 | 右键菜单退出 / 系统托盘退出 |
| 找回 | 隐藏后托盘或唤回入口可恢复（避免「找不到」） |
| 菜单层级 | 右键菜单、托盘菜单及其「小游戏…」子菜单均置顶（`Qt::WindowStaysOnTopHint`，统一经 `PetWindow::configurePopupMenu` 装配），并靠「桌宠窗口不参与激活」保证菜单不被立绘遮挡（`TRAP-P2-010` → `TRAP-P2-011`） |
| 桌面贴边 | 拖到屏幕某条边框附近（≤ 20px）时**判定贴合**并吸附对齐，立绘立即换成该方向的探头立绘，见 §3.1 |
| 随机闪现（EX6） | **默认关**；开启后每 2–8 分钟瞬时换一次屏幕位置（落点四边内缩 41px、硬性避开 20px 贴边带），见 §3.2 |

### 3.1 桌面四边框贴边（P6+ 追加）

桌宠被拖到**屏幕可用区域**（已扣除任务栏）的四条边框之一附近时，判定为「贴合该边框」，
立绘换成对应方向的**探头立绘**，并把立绘的**可见内容**贴齐这条边框——看起来像是从桌面边缘探出头来。

| 方向 | pose | 资源 | 贴合方式 |
|---|---|---|---|
| 上边框 | `home-bottom` | `dsh-whale-peek-bottom.webp` | 倒向探头，内容上边贴齐窗口上边 |
| 下边框 | `home-peek` | `dsh-whale-peek-home.webp` | 横向探头，内容下边贴齐窗口下边 |
| 左边框 | `settings-peek` | `dsh-whale-peek-settings.webp` | 竖向探头，内容左边贴齐窗口左边 |
| 右边框 | `workbench-peek` | `dsh-whale-peek-workbench.webp` | 竖向探头，内容右边贴齐窗口右边 |

| 项 | 规则 |
|---|---|
| 判定 | 窗口某条边到桌面同侧边框的距离 ≤ 贴边阈值（设置项 `edge_snap_px`，**默认 20px**；`0` = 关闭贴边）即视为贴合；多条同时满足取**最近**的一条，距离相同按「上 → 下 → 左 → 右」取先者 |
| 切换 | 判定为贴合即**立即换图**（不走「下压 → 换图 → 弹起」过渡遮断），保证探头立绘不延迟出现 |
| 拖动 | 贴边期间**拖动立绘不生效**：鼠标拖到边框附近（含已在边框上继续拖动）不会切到拖动立绘 `pick-up`，探头立绘保持显示；拖离边框后恢复拖动表现 |
| 判定实现 | 纯整型几何 `core::detectDesktopEdge()`（`src/core/DesktopEdge.h`，零 Qt，可脱界面单测）；方向 → pose 的映射同在该文件 `core::edgePoseKey()` |
| 吸附 | 拖拽**松手时**按同一阈值吸附为**完全贴合**，保证立绘的可见内容正好落在桌面边框上（不自动隐藏、不改窗口尺寸、不影响点按语义） |
| 贴合基准 | 按源图**可见内容包围盒**（运行时测 alpha，阈值 `kPeekAlphaThreshold`）贴齐边框；透明留白不参与贴合，否则立绘会与边框留出空档 |
| 动效 | 贴边期间只保留**呼吸缩放**，且以贴合边为锚点；摇摆 / 惯性 / 点击位移会把立绘从边框上挪开，故不参与 |
| 命中区 | 探头立绘只露出「脸」，整块命中区都算**头**（与参考项目 peek 分区一致） |
| 与状态机的关系 | 贴边是**表现层**行为（依窗口位置），**不进状态机**：贴边期间状态机的姿态照常记录、暂不显示，离开边框后立绘立即回到「此刻应有的姿态」，不会停留在探头图 |
| 判定时机 | 窗口移动（拖拽过程中实时切换）、松手吸附、启动 / 回原位、设置改变立绘尺寸、运行期屏幕几何 / 可用区域变化与显示器增删 |

### 3.2 随机闪现（EX6）

桌宠每隔 **2–8 分钟**（随机单次，每轮重新抽取）**瞬时换一个屏幕位置**：没有连续位移、没有行走动画——
靠「缩到最小 + 完全透明 → 换位置 → 弹回 + 一次星尘」读成「闪现」。**复用既有 93 张立绘、零新依赖**
（不新增美术，也不占用任何既有立绘的语义：闪现不换图）。

| 项 | 规则 |
|---|---|
| 触发 | `viewmodel::FlickerService` 随机单次 `QTimer`（`Qt::CoarseTimer` + `setSingleShot`；区间 `kMinIntervalMs` 2 分钟 → `kMaxIntervalMs` 8 分钟，每轮重抽，与回收站提醒同构） |
| 开关 | `flicker_enabled`，**默认关**（侵入性行为默认关，与 `code_egg_enabled` 同口径）；设置面板「陪伴表现」页单一入口（EX7 起菜单不再有开关项），启停幂等 |
| 门槛 | 桌宠可见且启用 → 非拖拽中 → 松手惯性（`kInertiaMs` 420ms）已收敛 → 非深夜「装死」（`lateNightWeak`）→ 无可见小游戏 → 并通过**与「主动提问」同一门槛链**（工作忙 / 编程 / 游戏静默 / 深夜 / 问答面板或气泡占用）。任一不满足即**静默跳过本轮**，等下一轮随机间隔 |
| 落点 | 当前屏（窗口中心所在屏，回退主屏）的 `availableGeometry()` 四边内缩 `kFlickerMarginPx` = 20（贴边带 + 1px）+ 20（立绘透明留白）= **41px**；与当前位置的切比雪夫距离 ≥ `kFlickerMinDistancePx`（120px），抽样 `kFlickerMaxAttempts`（12）次仍太近则退化为**对角镜像**；算法为纯逻辑 `core::pickFlickerTarget()`（零 Qt，可脱界面单测） |
| 观感 | `PoseView::startFlash()`：**260ms** 帧驱动，缩放 `1.0 → 0.35 → 1.0`、不透明度 `1.0 → 0 → 1.0`（同相位）；**位移发生在最不可见的那一帧**——由帧进度发 `flashMidpointReached()`，不靠「开始时刻 + 定时器」隐式决定（`docs/pitfalls/` `P-011`） |
| 粒子 | 出现端一次 `star`；消失端**不再补发**（全局 500ms 冷却会丢弃第二次爆发，见 §2.1） |
| 面板跟随 | 位移后显式调用 `DialoguePanel::reposition()`——面板只在 `showOptions` 时定位过一次，**不随窗口移动自动重排**（此前只有拖拽路径碰巧不受影响） |
| 与贴边的关系 | 落点**硬性排除 20px 贴边带**（进入贴边带会立刻换探头立绘，且贴边分支只保留呼吸缩放，闪现的淡入淡出将不可见）；位移后仍判定一次贴边，兜住「夹回 / 屏幕变化把窗口推到边框附近」的边界情形。闪现**不调用** `snapToDesktopEdge()`（那是拖拽松手语义） |
| 与状态机的关系 | **不进状态机**：不改姿态、不产生台词、不刷新空闲计时（`m_lastInputMs`），因此不影响挂机（60s / 180s）、睡眠循环（20min）、日间小剧场池与工作立绘池的既有优先级 |
| 与「回原位」的关系 | 闪现**不持久化坐标**（项目本就不持久化窗口位置，见 `docs/pitfalls/ext0/P-070`）；「回原位」仍是「回到主屏可用区域中心」 |
| 性能 | 只在这 260ms 内进入 16ms 帧档（并入 `PoseView::dynamicsActive()`），结束后自动回落 40ms；单次 `move()`，**不新增周期定时器** |

## 4. 台词气泡

- 独立无边框子窗口（非模态），跟随立绘位置，流式播完后再停留约 3–5s 消失。
- 样式：深色底、圆角、白字（与工作区全局样式一致；具体外观遵循 qt-ui 规范）。
- **圆角矩形背景框**：取值**全部来自全局样式表**的 `#SpeechBubble` 规则
  （`resources/qt-ui/project.qss`：`#000000` 底 + 1px `#3C3C3C` 边框 + `border-radius: 7px`）。
  气泡是自定义 `QWidget` 子类的透明顶层窗口，样式表的背景**必须**在
  `SpeechBubble::paintEvent()` 中转发 `QStyle::PE_Widget` 才会被绘制
  （只加 `WA_StyledBackground` 实测无效）—— 详见 `docs/pitfalls/` `TRAP-P2-012`。
  代码不写颜色字面量、不改样式表、不新增 CSS 类。
- **尺寸自适应**：随文本贴合（`QLabel` 自动换行 + 10/7 内边距，宽度上限 `kBubbleMaxWidth`）；
  按整句预排版后固定，流式打字过程中背景框与文本都不抖动（见 §4.1）。
- **不遮挡立绘**：气泡整体贴在立绘窗口**之外** —— 上方优先，上方放不下（立绘贴屏幕顶端）时
  自动翻到下方，与立绘矩形永不相交。气泡是独立顶层窗口，**不用 z 序避让**
  （降 z 会被立绘 / 桌面遮挡），统一靠「偏移方向」实现。
- 与状态机解耦：只接收 `lineKey` + 文本。

### 4.1 流式输出（P2 增补）

| 项 | 规则 |
|---|---|
| 节奏 | `kStreamCharIntervalMs` = **40ms/字**（≈25 字/秒）；标点后额外停顿 `kStreamPunctPauseMs` = **120ms** |
| 打断 | 新台词到达 → 立即中止当前流式，**清空并从第一个字重新开始**（连点只保留最后一次操作的台词） |
| TTL | 隐藏计时从**流式结束**起算（`总时长 = 打字时长 + ttlMs`），长句不会没打完就消失 |
| 尺寸 | 按**整句**预排版后固定，打字过程中气泡不抖动、位置不跳 |
| 去重 | 由 `PoseResult.lineSerial` 保证「一次操作只播一次」（否则每 tick 都会换一句） |
| 点击（EX9） | 左键点气泡：流式中 → 立即补全整句（TTL 从补全起算）；已打完 → 关闭气泡。点击落在气泡窗口上，**不会**穿透成新的角色交互 |

> 根因与踩坑：`docs/pitfalls/` `TRAP-P2-009`。

## 5. 交互

| 操作 | 反馈 |
|---|---|
| 单击（分区） | 头 `react-head` / 肚 `react-belly` / 尾 `react-tail` 专属立绘 + 台词（`Fx::None`，无粒子特效） |
| 三连击 | `star` + 粒子 + 庆祝 |
| 拖拽 | pick-up 立绘 + 惯性滑行 |
| 右键 | 投喂 / 戳一下 / 夸夸 / 回原位 / 状态 / 日常 / 设置 / 小游戏… / 热词录入 / 退出 |
| 双击（EX9） | `wink` + `click.double` 台词（6 条）；双击前那次单击照常生效，但**不重复计养成**、清零三连击 |
| 悬停（EX9） | 光标进入**立绘内容区**时轻微抬起（+1.5%，160ms），离开回落；透明留白不触发 |

## 6. 性能目标（对齐 DesktopPet 指标）

> **口径（P12 修订）**：本节目标值已收敛到 [`PERFORMANCE.md`](PERFORMANCE.md)（唯一基线表）。
> 启动耗时的采集口径是 `StartupTrace` 的 `first-frame` 分点（M12），不再是估测值。

- 空闲 CPU < 5%，内存 < 30MB，启动 < 0.5s。
- 立绘切换：**分档预载** —— core **14 张同步**、warm **25 张**进 `QTimer`（每 ~120ms 一张）、
  其余按需加载并受 LRU（容量 40）约束；预取失败走负缓存、静默重试一次即放弃
  （旧「首屏只预载 5 张」口径已作废，见 `POSE-ASSETS.md` 阶段 B）。

## 7. 资源打包

- 立绘/台词随程序分发（`.qrc` 或紧邻数据目录）。
- 个人使用场景优先**外部资源目录**（便于替换立绘、改台词）；打包时随安装目录分发。
