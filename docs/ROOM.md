# 鲸鱼娘的房间（ROOM）

> 阶段：**EX11**（主目标交付后的非核心变动）。
> 一句话：一张固定卧室背景 + 一个**可拖拽**的鲸鱼娘，只观赏，**不结算、不产生任何收益**。

---

## 1. 定位与边界

| 项 | 结论 |
|---|---|
| 形态 | **UI 贡献点插件**（`ui::RoomUiPlugin`），右键 / 托盘菜单各一个「鲸鱼娘的房间…」入口 |
| 不是小游戏 | 不做成 `IMiniGamePlugin`：那套契约是「一局 → `MiniGameResult` → 结算」，且入口固定挂在「小游戏…」子菜单；房间两者都不需要 |
| 收益 | **零**：不调用 `MiniGameService` / `GrowthService` / `AchievementService`，不占每日 3 局额度，不解锁成就 |
| 私密对话 | **不联动**：不调用 `DialogueService`、不显示问答 UI、不共享每日 3 次配额；只复用**同一个解锁常量**（见 §5） |
| 外观 | 背景与角色都是美术资源；`WhaleRoomWindow` 不写颜色字面量，不改 `default.qss` / `project.qss` |

## 2. 素材（唯一来源与规格）

| 文件 | 规格 | 说明 |
|---|---|---|
| `assets/room/bedroom.webp` | 2848×1490，WebP，无透明 | 由参考素材包的完整房间图（2848×1600）**裁掉底部 110px 生成水印**后得到；只保留这一张 |
| `assets/room/jinglan-spritesheet.png` | 1536×2288，RGBA（含透明），8 列 × 11 行，单格 192×208，73 个有效姿态 | 角色图集；11 个状态见参考包 `manifest.json` |

- 来源：`references/assets-for-whale-desktoppet01/`（MIT）。`references/` **只读、不入库**，因此实际使用的两张图是**复制**到 `assets/room/` 并登记进 `assets/assets.qrc` 的；
- 图集逐帧时长取自参考包 `manifest.json`，本仓库只使用 `idle`（第 0 行，6 帧，`280/110/110/140/140/320` ms）；
- 立绘通道的「必须 256×256、仅 WebP」闸门（`PoseImageLoader`）**不适用**于房间素材：那是立绘专用约束，房间由自己的绘制路径加载。

## 3. 舞台几何（拖拽范围限制）

角色脚底坐标一律用**归一化坐标**（相对房间图宽高），与窗口分辨率解耦。

可行走区是一个**梯形**（远端窄、近端宽，模拟透视），常量集中在 `core::RoomStageConfig`：

| 常量 | 取值 | 含义 |
|---|---|---|
| `floorFarY` | 0.885 | 地板远端（踢脚线下沿） |
| `floorNearY` | 0.985 | 地板近端（图底） |
| `xLeftFar` / `xRightFar` | 0.63 / 0.975 | 远端左右界（床与门之间的空地） |
| `xLeftNear` / `xRightNear` | 0.02 / 0.975 | 近端左右界（几乎整幅地板） |
| `heightFar` / `heightNear` | 0.40 / 0.46 | 角色高度占房间高的比例（远端略小） |
| `characterAspect` | 192 / 208 | 单格宽高比 |

规则：

1. `roomStageClampFeet()` **先夹纵深、再按该深度的左右界夹横向**——因此远端不能把角色拖到床/桌子里面；
2. `roomStageCharacterRect()` 由脚底点推导绘制矩形（水平居中、底边贴脚底）；
3. 所有尺寸**显式计算**（`docs/mapinit.md` 同源口径）：窗口固定 `960×502`，角色高度 = 比例 × 窗口高，禁止把布局返回值交给 `setFixedSize()`。

## 4. 逐帧动画

`core::SpriteClip` 只做一件事：`每帧时长表 + 已播放毫秒 → 帧序号`。

- 语义：`t < 累计边界` 归属当前帧，**正好落在边界时进入下一帧**；总时长取模循环；
- 任一时长 ≤ 0 视为 100ms（容错，不卡帧）；空表 / 零帧 / 负时间统一返回第 0 帧；
- 视图层按帧索引从图集裁 `192×208` 格子，再缩放到目标矩形（`SmoothPixmapTransform`）；
- 帧定时器 40ms（≈25fps），**`hideEvent` 停表、`showEvent` 续表**——窗口不可见时零重绘，保护空闲 CPU 基线。

## 5. 解锁条件（与私密对话同条件，不联动）

- 门槛：`core::kSensitiveUnlockAffinity = 5000`（`src/core/DialogueOptions.h`，**唯一真源，禁止在别处写字面量**）；
- 未解锁：入口**常驻可见**，点击不建窗口，只播一句 `room.locked`（不消耗任何配额）；
- 解锁播报：`GrowthService::stateChanged` → `PetWindow::announceRoomUnlock()`，跨过 5000 且 `meta.room.unlock_announced` 为空时，写标记并播一句 `room.unlock`（立绘 `meme-heart`）；**跨启动只播一次**；
- 台词落位：`assets/corpus/builtin-lines.json` 的 `room.unlock` / `room.locked`（各 3 条）——改文案不需要改代码。

## 6. 交互

| 操作 | 行为 |
|---|---|
| 左键按住角色 | 进入拖拽（光标变抓取手），拖动过程中落点**实时夹取**到可行走梯形 |
| 松开 | 结束拖拽，角色停在合法落点（不越界、不浮空、不穿墙） |
| 悬停角色 | 光标变张开手（提示可拖） |
| Esc / 关闭 | 关闭窗口（窗口实例由插件持有、复用，不销毁） |

**未做**：位置持久化（重启回默认位）、双击反应、行走寻路、睡觉/坐姿（素材无对应帧）。

## 7. 实现落位

| 交付项 | 位置 |
|---|---|
| 舞台几何（零 Qt） | `src/core/RoomStage.h` |
| 帧索引（零 Qt） | `src/core/SpriteClip.h` |
| 房间窗口（背景 + 雪碧图 + 拖拽） | `src/view/WhaleRoomWindow.{h,cpp}` |
| UI 贡献点插件（右键 / 托盘入口 + 解锁回调） | `src/view/ui/RoomUiPlugin.{h,cpp}` |
| 注册与解锁播报接线 | `src/view/PetWindow.cpp`（`setupUiPlugins` / `setupGrowth` / `announceRoomUnlock`） |
| 资源与登记 | `assets/room/*`、`assets/assets.qrc`（`:/room/bedroom.webp`、`:/room/jinglan-spritesheet.png`） |
| 台词 | `assets/corpus/builtin-lines.json`（`room.unlock` / `room.locked`） |
| 单测 | `tests/test_room.cpp`（`test_room`） |

## 8. 验证

- `test_room` 12 例：纵深夹取 / 纵深相关左右界 / 夹取结果恒在可行走区内 / 矩形锚点与宽高比 / 高度随纵深递增 / 帧索引边界与循环 / 零时长容错 / 起始列偏移 / 窗口程序化定位被夹 / **真实鼠标拖拽越界后仍合法且不跑出窗口**；
- 全量回归：Debug CTest 通过（含 `test_docs_consistency` 的测试目标数口径）；
- 人工目视项（待用户复验）：水印是否已消失、角色与家具的比例、远/近端可拖范围是否符合直觉、拖拽手感。
