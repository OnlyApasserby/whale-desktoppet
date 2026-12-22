# WhalePet 桌宠 · 设计文档索引

> 工作名 **WhalePet**：基于 Qt 原生底座、复用「鲸鱼娘」立绘与养成/梗聊天逻辑的 **Windows 独立桌面宠物**。
> 本目录（`docs/`）存放全部设计文档与分阶段 ROADMAP。

---

## 一、文档清单

| 文档 | 内容 | 状态 |
|---|---|---|
| `README.md` | 索引、命名约定、已锁定决策 | ✅ 已完成 |
| `ARCHITECTURE.md` | 总体架构、分层、模块划分、目录结构、参考项目映射；附录 A~C 为历史裁决，附录 D = P10 工作能力插件裁决（含状态机新通道口径），附录 E = P11 绘画模块裁决（工作台多页化 + `WorkbenchPage` 贡献点），**附录 F = EX8 学习栏裁决（复用同一贡献点，宿主零业务分支），**附录 G = 鲸鱼娘的日记本裁决（builtin 插件 + 外部独立工具进程）**；**附录 B.7 = 2026-11-16 修订（允许受限外部陪玩，仅自研游戏）** | ✅ 已完成 |
| `BUILD.md` | 构建基线（Qt 6.8.4 + MSVC + CMake 4.4.2）与环境/命令模板 | ✅ 已完成 |
| `packages.md` | 打包与分发（免安装版 + NSIS 安装包）：安装/卸载「三处对应表」、运行期写权限（`stomach/`）、功能更新时的同步维护清单 | ✅ 已完成 |
| `release.md` | **发布记录**（唯一台账）：版本号、免安装版 / NSIS 安装版产物名与路径、与 `references/` 协议检测结论的关联、待确认项 | 随每次发布维护 |
| `STATE-MACHINE.md` | 状态机设计（移植 whale `core.js`） | ✅ 已完成 |
| `PRESENTATION.md` | 立绘资产、静态立绘 + 程序化动效、窗口与交互表现 | ✅ 已完成 |
| [`PERFORMANCE.md`](PERFORMANCE.md) | **性能基线表（唯一口径）**：M1~M17 指标与阈值（含 M9 预载命中率、M16 帧唤醒次数、M17 拖动合并率）、采样规则（多次取稳态 / 固定条件 / 单调时钟）、M12 冷启动分点与 M13 tick 耗时的采集步骤、外部采样脚本、旧内存基线冲突裁决 | ✅ 已建立（P12，2026-10-19；EX12 扩至 M17） |
| [`CORPUS.md`](CORPUS.md) | **语料库（唯一真源）**：JSON 数据结构（`line` / `dialogue`）、目录遍历与合并规则、限额与容错、设置页图形化接入的交互与范围、迁移记录与门禁 | ✅ 已建立（P13，2026-10-20） |
| [`VOICE.md`](VOICE.md) | **语音播报与语音扩展包（唯一真源）**：边界（不做在线 TTS）、音源链（DeepSeek `stella` 样本 → 本地 GPT-SoVITS v2Pro 微调，**三档参考音频**）、**音频键 = `SHA1(NFC(text).trim())` 的文本-音频强对应方案（语料结构零改动）**、扩展包规格（`manifest.json` / MP3 32 kbps / 实测 26.54 MB）、运行期架构（`AudioKey` / `AudioRules` / `IVoiceSink` / `VoicePackLoader` / `AudioService`）、4 个设置键、六条离线门禁与测试口径；权重不入库 | ✅ 已落地（EX14，2026-11-14） |
| `POSE-ASSETS.md` | **poses 资源利用率提升方案**：资源定义/分类/现状、根因分析（R1–R6）、优化策略（唯一索引 `poses.json` + 生成器 + 门禁测试 + 预载分档 + 命名规范 + 审查机制）、量化指标（M1–M11）、四阶段实施（A–D）与责任分工、与上游 `dsh-whale-musume` 对标评估 | ✅ **A/B/C 已落地（2026-10-20）**：`poses.json` 唯一真源 + `tools/gen_pose_names.py` 生成器 + `tools/audit_poses.py` 审计 + A1~A9 门禁；档位由索引 `preload` 驱动（代码白名单降为兜底）；5 张资产命名归族（NC 100%）；M1/M5/M6 = 100%、M7 = 0。**D 仅剩季度审计报告**；D4/D5 已裁决「不退役」 |
| `DATA-MODEL.md` | SQLite 表结构、存储路径、版本迁移与降级 | ✅ 已完成 |
| `GAMEPLAY.md` | 养成系统（心情/好感/饱食/等级/成就/任务/签到/羁绊/日记） | ✅ 已完成 |
| `CHAT.md` | 梗聊天、台词库组织、关键词表情感知 | ✅ 已完成（P8 起与预设对话并列） |
| `DIALOGUE.md` | **预设问答（P8）**：主人提问 → 鲸鱼娘回答；五选一选项池（固定天气题 · 无 API 不可用；固定敏感题 · 好感度 5000 解锁且每日 3 次；其余 3 题每次随机刷新）、每题三回答随机取一、独立立绘池 + **按题立绘池（107 条）**、触发门槛、彩云天气接入与降级 | ✅ 已完成 |
| `DIALOGUE-CORPUS.md` | **预设问答语料扩充案（已接入）**：普通问答 100 题（A–J 十组主题）+ 私密问答 15 题，**每题三条回答（slot 0/1/2，与现行系统随机取一口径一致）**，每题含问题 / 三条回答 / 立绘接入判断（✅ 专属 · ✅ 通用 · ❌ 三档口径，立绘 key 全部取自 93 张既有资产）；与原有 `dialogue.txt` 零重复，含接入口径与落地记录 | ✅ 已接入（2026-10-10） |
| `MINIGAME-INTERFACE.md` | 小游戏**插件化接入机制**与各插件规格（扫雷：接口 / 注册表 / 通用结算契约 / 难度预设 / 立绘台词 / 成就；鲸鱼娘找小猫：地图探索 / 物体交互 / 场景切换 / 外部可配置资源 / **单格 15px 与地图翻倍**；国际象棋：外部 UCI 引擎（QProcess）/ 规则校验 / 引擎目录与打包 / **六档棋力（深度 3–14）与棋盘朝向**）；**§2.6 陪玩接入（EX4，可选）**：插件侧自描述 `IMiniGameCompanionSource` + 陪玩侧通用聚合，**新增小游戏陪玩零改动** | ✅ 已完成（含 EX5 体验优化） |
| [`ROOM.md`](ROOM.md) | **鲸鱼娘的房间（EX11）**：定位与边界（UI 贡献点插件，**不结算、不产生收益**）、素材来源与规格（唯一背景已裁水印 / 角色图集 192×208）、舞台几何（可行走梯形常量与夹取规则）、逐帧动画语义、解锁条件（与私密对话同源常量 5000，不联动）、交互与实现落位 | ✅ 已建立（EX11，2026-10-20） |
| `PLUGIN-ARCHITECTURE.md` | **通用分层插件总线**：模块划分、依赖方向、三层插件（内置 / DLL / 外部进程）、统一 capability 协议、数据流与状态流转、小游戏兼容策略 | ✅ 已完成（P7.0 落地；三层均已接入组合根） |
| `CONTEXT-API.md` | **本地 Context API**：上下文数据模型、JSON-RPC 方法表与错误码、**三通道**（MCP stdio + 本地回环 + 命名管道）、访问控制与隐私边界、MCP Client（外部进程插件）、ACP / IDE Agent 集成（含 P7.6 直连 DeepSeek Harness） | ✅ 已完成（P7.0 落地；P7.2 / P7.4 / P7.5 / P7.6 补实现） |
| `ACP-EVAL.md` | **ACP 实现评估**：Vibe Coding 实时状态接入方案对比（ACP Client / DOM·CDP / MCP）、ACP v1 协议要点与 `session/update` 事件映射、许可与验证边界（官方无 C++ SDK） | ✅ 已完成（映射已实现并用真实 dsh 报文验证） |
| [`GAME-BRIDGE-EVAL.md`](GAME-BRIDGE-EVAL.md) | **外部游戏陪玩可行性评估（Vstock + TypeScript 桥接）**：Vstock 读接口与状态字段取证、5 种桥接方案对比、Vstock→`GameSnapshot` 映射、WhalePet 侧改动清单与风险登记、P0/P1/P2 分阶段建议；结论「技术可行，成本可控，但表达力受中立契约上限约束」 | ✅ 已建立（2026-11-15）；2026-11-16 已裁决并实施（EX15） |
| [`CONSISTENCY-AUDIT.md`](CONSISTENCY-AUDIT.md) | **文档 ↔ 代码口径审计与统一方案**：汇总设置/语音/插件/玩法/计数等与实现不一致的条目（带证据），给出统一口径真源、历史快照标注规则与分阶段修正建议 | ✅ 已建立（2026-12-22） |
| [`DIARY-BOOK.md`](DIARY-BOOK.md) | **鲸鱼娘的日记本（唯一设计真源）**：开关/每日一次/空闲 100s、记事本 + 外部 `KeyboardInputEmulator --auto-plan` 输入、心里话→停顿→（划掉）→嘴硬正文、日记语料与剧本、落盘 `<数据目录>/diary/`、完成关闭记事本并触发一次聊天、中止语义与人工验收 | ✅ 已落地（2026-12-22，builtin 插件试点） |
| [`EXTERNAL-BRIDGE.md`](EXTERNAL-BRIDGE.md) | **外部游戏桥接 · 文件快照协议 v1（唯一真源）**：文件位置 / 原子写 / 256 KiB 上限、字段与校验矩阵、`reachable` 语义、新鲜度窗口、通知去重限流与桥接侧环形缓冲、语气→立绘白名单、文本规范；两侧共同遵守 | ✅ 已建立（EX15，2026-11-16） |
| `mapinit.md` | 小游戏**地图 / 棋盘控件的初始化与尺寸强制规范**（尺寸必须由自身参数显式计算，禁止用布局返回值定尺寸；新增地图类插件必读） | ✅ 已完成 |
| `SETTINGS.md` | 设置项清单与设置面板设计 | ✅ 已完成 |
| [`manual/UX-HANDBOOK.md`](manual/UX-HANDBOOK.md) | **用户体验优化与参数微调手册**：四个优化维度（界面交互 / 性能响应 / 可访问性 / 反馈机制）的现状与潜在方向、设置项全表、代码常量速查、场景映射、操作步骤与注意事项 | ✅ 已建立（2026-10-15） |
| [`NEXT-DIRECTIONS.md`](NEXT-DIRECTIONS.md) | **后续版本开发方向候选池**：以现状基线（版本 / 阶段 / 规模 / 性能 / 质量）为依据，按「性能与资源 / 界面与交互 / 功能与内容 / 智能感知与集成 / 工程化与质量」五域汇总候选条目（含证据位置、成本风险、优先级矩阵、候选版本节奏与明确边界）；**仅候选，不是已批准计划** | ✅ 已建立（2026-10-18） |
| [`NEXT-DIRECTIONS2.md`](NEXT-DIRECTIONS2.md) | **第二轮优化候选池（资源与生命周期治理）**：对 `references/dsh-pet-indesktop` **代码逻辑**的只读研判结论（其美术资源因 CC BY-NC-SA 类授权**全部否决**、零引入）；候选 O1~O8（字节预算 LRU / 不可见四档降频 / 单实例门 / 大图空闲释放 / 进程内内存自报 / 预测预热）＋「明确不借鉴」清单与边界 | ✅ 已建立（2026-10-21）；**仅候选，不是已批准计划** |
| `TESTING.md` | 自研测试策略（Qt6::Test） | ✅ 已完成 |
| `P7-REMAINING-INTERFACES-AUDIT.md` | **P7.2 / P7.3 交付核查报告**（原「剩余接口」已清零）：两组接口的逐项实现 / 接线 / 打包 / 测试核查与改动清单（文件名保留以不破坏交叉引用） | ✅ 已完成（2026-10-02） |
| `ROADMAP-P0.md` ~ `ROADMAP-P8.md` | 分阶段实施路线图（已验收阶段带 `-Fin` 后缀；P7.0–P7.6 **全部完成**；P8（时段常驻立绘 / 工作立绘池 / 预设对话）**已完成**） | 见下 |
| ~~`NONACTION-COMPANION.md`~~（EX3 已归档） | **非动作类游戏陪玩 · 研究目标（待立项）**：EX1 的 `hp/gold` 中心模型在无 HP/金币游戏上的语义缺口、要回答的 Q1–Q6、候选指标族（进度/事件/计数/时间/会话/弱信号）与设计方向、验收设想、风险与明确不做 | 🗄 已归档（EX3 随外部游戏陪玩移入 `dump/docs/`，不入库） |
| `ROADMAP-P9-Fin.md` | **P9 渐进式插件化**：P9-A（宿主服务经 builtin 层注册化，剥离 5 个 `setup*`）+ P9-B（外部进程型深化）+ P9-C（`IPluginUiHost` UI 宿主契约与贡献点协议）；范围、交付物、A1~A6 与 C1~C6 验收、零回归约束；裁决见 `ARCHITECTURE.md` §A.6 / §A.7 | ✅ **已完成**（P9-A / P9-B / P9-C 全部验收通过，2026-10-06） |
| `ROADMAP-P10.md` | **P10 工作能力插件**：预制 Python 块工作台（勾选功能块 → 到点产出脚本到用户指定目录）+ 戳一戳彩蛋迁移 + 构建/部署目录收敛；交付物 ①~④、A1~A6 验收与明确不做 | ✅ 已交付（A6 待用户目视验收） |
| `DRAWING.md` | **P11 绘画模块**：工作台**多页化**（新增通用 `WorkbenchPage` 贡献点）与三页功能——抽象画生成器（**完全随机 RGB** + QPainter 实时画布）、线条画生成器（基础平面几何线框 + 图形拼接 / 风格一致性）、简易画板（**纯白画布** + 外围控件沿用全局样式 + **屏幕取色**：Win32 1×1 BitBlt + 系统 Magnification API 放大镜）；含依赖口径、降级与取舍 | ✅ 已完成（2026-10-11） |
| `ROADMAP-P11.md` | **P11 绘画模块**：交付物 ①~④（工作台多页化 / 抽象画 / 线条画 / 画板 + 屏幕取色）、A1~A6 验收与明确不做 | ✅ 已交付（A6 待用户目视验收） |
| `ROADMAP-P12.md` | **P12 可观测性与口径收口**：冷启动分点（M12）/ tick 埋点（M13）/ 焦点态 qss / 补 6 个设置项控件 / 文案与口径修正 / 统一性能基线表 / 文档一致性门禁；明确不做与 A1~A6 验收 | ✅ 已交付（A6 待用户目视验收，2026-10-19） |
| `ROADMAP-EX9.md` | **EX9 界面与交互优化**：悬停微反应 / 双击专属表现 / 气泡点击跳过打字 / 提醒优先级仲裁 / 三个交互阈值设置项 / 象棋键盘走子；明确不做（设置页重构、小游戏界面统一、立绘键盘语义）与 A1~A6 验收 | ✅ 已交付（A6 待用户目视验收，2026-10-19） |
| `ROADMAP-P13.md` | **P13 语料库外置与图形化接入**：现有语料迁移为 JSON、统一 `CorpusLoader`（格式 / 遍历 / 合并 / 容错）、运行时重建、设置页「语料库」页（启用 / 目录 / 状态 / 重新加载 / 手动新增 / 导入）；明确不做与 A1~A6 验收 | ✅ 已交付（A6 待用户目视验收，2026-10-20） |
| `ROADMAP-EX13.md` | **EX13 资源生命周期治理**：O1 立绘缓存「条数上限 → 字节预算」（10 MiB 硬预算 + 双闸 + 单条超预算拒收 + 逐空守卫）、O3 单实例门（`QLockFile` + `WHALEPET_ALLOW_MULTI` 逃生阀）、O4 房间图集空闲释放（不可见 ≥5 min 释放 ≈14 MiB，背景保留）；含逐项实现规格、明确不做与 A1~A6 验收 | ✅ 已交付（A1/A2 通过：Debug / Release CTest 各 45/45；A6 待用户目视验收，2026-10-21） |
| [`ROADMAP-EX14.md`](ROADMAP-EX14.md) | **EX14 语音播报与语音扩展包**：V1 素材链（DeepSeek `stella` 样本 + `gsv_pipeline` 微调 + `tools/voice_pack.py` 五子命令）/ V2 运行期骨架（`AudioKey` / `AudioRules` / `IVoiceSink` / `VoicePackLoader` / `AudioService`）/ V3 接线与 4 设置项 + 点击去抖 / V4 验收；含 A1~A6 验收、明确不做与 R-1~R-6 风险 | ✅ 已交付（V1~V4 编码完成，Debug / Release CTest 各 **46/46**，发布回归第 1~9 项通过；A6 待目视验收，2026-11-14） |
| [`ROADMAP-EX15.md`](ROADMAP-EX15.md) | **EX15 受限外部游戏陪玩（Vstock 文件快照 + 文本通道）**：协议 v1（原子写 / 新鲜度 / 去重限流）、core 加法扩展（`GameSnapshot.notices` / `ownText`、`PoseResult.lineText`）、文件源与表现通道、4 个设置项、Vstock 侧桥接与黑色幽默文案规范、A1~A6 验收 | ✅ 已交付（Debug / Release CTest 各 **47/47**，四条反向验证通过；A6 待目视验收，2026-11-16） |
| `STUDY.md` | **EX8 工作台「学习」栏**：手动导入「干活」功能块条目 + 外部代码文本、只读阅读、拼接整脚本（**import 归位到文件头并去重**，`core::hoistImports` 口径）、清单持久化 `study_imported`、三层落位与测试验收 | ✅ 已完成（2026-10-11，详见 §二 EX8） |
| `Learn/` | **C++/Qt6 学习规划**：以本项目为教材的分阶段学习路线（L1 构建体系 → L11 打包发布，共 11 个阶段），每阶段锚定真实源码、知识点清单、可验证的实践任务与自检问题；入口 [`Learn/README.md`](Learn/README.md) | ✅ 已建立（2026-10-15） |
| `pitfalls/` | **踩坑记录唯一存放位置**：按实施阶段分文件夹（`p1/` … `p13/`、`ext0/`、`ex1/` … `ex15/` 等，以 [`pitfalls/index.md`](pitfalls/index.md) 为唯一入口），每个真实问题一份文件 `P-<三位序号>-<短横线短语>.md`（当前共 **129 条**） | 随问题追加 |
| `pitfalls/index.md` | **踩坑记录唯一索引入口**（含非条目材料归档：新增条目模板、阶段实测结论、待人工验收项）；由本文件 §七 指向 | 随追加维护 |

---

## 二、命名与完成标记约定

1. **ROADMAP 分阶段命名**：`ROADMAP-Pn.md`（n = 0,1,2…），每个文件对应一个实施阶段。
2. **完成标记 `Fin`**：当某个阶段（或文档）**全部交付物完成并验收通过**后，在其文件名后追加 `Fin`：
   - `ROADMAP-P0.md` → 完成后重命名为 `ROADMAP-P0-Fin.md`
   - 以此类推：`ROADMAP-P1-Fin.md`、`ROADMAP-P2-Fin.md` …
3. **当前状态**：
   - **P0（规划与设计文档）已完成** → `ROADMAP-P0-Fin.md`。
   - **P1（外壳与立绘底座）**：实现与自动化验证完成，人工目视项待复验 → 暂不含 `Fin`。
   - **P2（状态机驱动表现）**：✅ 2026-09-30 人工复验通过（9 项中 8 项通过；
     `TRAP-P2-007` 为未复现的长期观察项，不阻塞）→ `ROADMAP-P2-Fin.md`。
   - **P3（养成与数据层）**：✅ 2026-09-30 人工复验通过（5/5），Debug / Release CTest 各 5/5
     → `ROADMAP-P3-Fin.md`。
   - **P4（内容层：日常 / 成就 / 日记）**：实现与自动化验证完成（`test_content`）；文件名为
     `ROADMAP-P4.md`（暂不含 `Fin`）。
   - **P5（梗聊天）**：✅ 自动化验证完成，Debug / Release CTest 各 7/7 → `ROADMAP-P5-Fin.md`
     （人工目视项见该文件「验收标准」）。
   - **P6（设置 / 打磨 / 测试 / 打包）**：✅ 2026-10-01 完成，Debug / Release CTest 各 9/9，
     部署干净 PATH 冒烟通过 → `ROADMAP-P6-Fin.md`（**项目全部阶段完成**）。
   - **P6+ 追加**：小游戏由「戳泡泡（预留）」**替换为扫雷**（3 档预设 + 自定义尺寸/雷数，
     保留进行游戏时鲸鱼娘的立绘变化与台词播报），小游戏类 7 项成就由预留改为可解锁；
     一局结算按「通关/及格/失败」发放养成奖励（每日 3 局上限，照搬参考项目）；
     应用图标改用 `assets/icon/whalepet.ico`（窗口图标 + exe 图标）；版本升至 **0.2.0**。
     Debug / Release CTest 各 **11/11**（新增 `test_minesweeper`、`test_minigame`）→ `MINIGAME-INTERFACE.md`。
   - **P6+ 追加（第二个小游戏）**：按插件规范接入**「鲸鱼娘找小猫」**（Robot Finds Kitten 风格的地图
     探索：方向键 / WASD / 点击相邻格移动，绕过礁石、捡起沿途物件、顺着海流切换场景，在最深处找到
     小猫；不同类别物体触发差异化立绘与专属台词）。**物体列表、地图与台词全部是外部资源**
     （`assets/maps/*.txt`、`assets/lines/kitten.txt`），可自行增删替换；三个难度分别需要穿越
     1 / 2 / 3 个场景。接入过程**未改动宿主（`PetWindow`）与结算服务的任何一行**，
     验证插件机制按设计生效；Debug / Release CTest 各 **12/12**（新增 `test_kitten`）
     → `MINIGAME-INTERFACE.md` §10。
     - **P6+ 追加（第三个小游戏：国际象棋）**：接入**国际象棋**（`chess`）——对手是**外部 UCI 引擎**
     （如 Stockfish，程序不自带棋力），经 `QProcess` 启动并按 **UCI 协议**通信；本程序侧实现并校验
     合法着法 / 王车易位 / 吃过路兵 / 兵升变 / 将军将死逼和，引擎着法同样复核后落盘；
     棋盘支持**点击与拖动**两种走子方式（点击棋子高亮全部合法落点，落在非法格不移动、棋子回到原格）；
     引擎路径可指定（默认回退安装目录 `engine/`）、六档棋力（入门 → 大师，搜索深度 3 → 14）、
     执白 / 执黑，均落库；棋盘默认把玩家自己的一侧摆在下方并支持「翻转棋盘」（只上下对调）；
     引擎缺失 / 启动失败 / 返回非法着法均**优雅降级并提示**。**用户需自行准备引擎**
     （见 `README.md`「国际象棋引擎」）。打包脚本新增 `engine/` 目录并纳入卸载删除逻辑
     （`docs/packages.md` §3.1）。再次**未改动宿主与结算服务**；Debug / Release CTest 各 **18/18**
     （新增 `test_chess`）→ `MINIGAME-INTERFACE.md` §11。
     - **P7（插件化智能桌宠 + 本地 Context API）**：设计文档与第一阶段（P7.0）重构骨架
       → `PLUGIN-ARCHITECTURE.md`、`CONTEXT-API.md`、`ROADMAP-P7-Fin.md`、`docs/pitfalls/`。
       结论：**不推倒重来**，采用「渐进式泛化 + 净增层」——保留既有分层，
       **`MiniGameRegistry` 一行未改**（兼容适配在外层完成），净增 `platform`（感知）/
       `plugin`（能力总线：内置 / DLL / 外部进程三层共存，统一 capability 协议）/
       `contextapi`（JSON-RPC 分发 + MCP stdio / 回环 HTTP 双通道）+ ACP 显式信号与 ACP 客户端
       （P7.5 / P7.6 落地）三块；
       `core::WorkState*` 提供 Coding / Vibe Coding 等状态判定，`PetStateMachine` 新增工作态通道
       （默认 `Unknown`，行为与 P6 一致）。**Debug / Release CTest 各 16/16**。
       分阶段优先级 P7.0 骨架（已完成）→ P7.1 真实感知（已完成）→ P7.2 通道与 MCP 桥接（**已完成**）
       → P7.3 DLL 插件（**已完成**）→ P7.4 外部进程插件（已完成）→ P7.5 ACP / IDE 集成（已完成）
       → P7.6 ACP 实时状态接入（已完成）。**P7.0–P7.6 全部交付**。
       - **P7.1（真实桌面感知）已完成（2026-10-02）**：`platform` 层接入真实 Win32 采集
       （`Win32DesktopObserver`：前台窗口标题 + 进程名、`GetLastInputInfo` 空闲、
       **低层钩子**键鼠计数（安装失败降级为差分）、会话锁定 / 屏保 → `systemPaused`）；
       新增观察者生命周期 `setObserving()`，钩子**只在采样期间存在**（默认关闭 = 零系统资源）；
       `core::WorkStateRules` 按真实数据回归调参（会话暂停优先于「无数据」；
       新增「采样窗口内高强度单应用输入 → Coding」判据），并补 `test_win32_observer`
       （CTest 16 → 17，**Debug / Release 各 17/17**）。
       **MCP / ACP 的预留接口已于 P7.4 / P7.5 补全为具体实现**（`src/plugin/process/**`、
       `src/contextapi/acp/**`）。
       - **P7.4（外部进程插件 / MCP Client）已完成（2026-10-02）**：`ProcessPluginLoader`
       由「配置与校验骨架」升级为完整实现（`McpStdioClient` 分帧 JSON-RPC 客户端 +
       `McpPluginSession` 握手 / `tools/list` 发现 / `tools/call` 异步转发 / 崩溃隔离），
       能力 id = `ext.<pluginId>.<tool>`；超时与崩溃隔离均有单测
       （`test_process_plugin` 以真实子进程 `mcp_test_server` 端到端验证，CTest 18 → 19）。
       - **P7.5（ACP / IDE Agent 集成）已完成（2026-10-02）**：`ISignalSource` / `IAgentBridge`
       接口不变、实现落地（`AcpSignalSource` / `AcpAgentBridge` / `AcpSignalRules`），显式信号作为
       **覆盖性输入**优先于推断（窗口过期回落到推断）；新增「ACP / IDE 信号」菜单项（默认关）
       与设置项 `acp_enabled` / `acp_signal_path`；新增 `test_acp`（CTest 19 → 20），
       **Debug / Release 各 20/20**。
       - **P7.6（ACP 实时状态接入）已完成（2026-10-02）**：新增 `AcpEventMapper`
       （ACP `session/update` → `CoreSignal`，工具细分依据 `title`）与 `AcpClient`
       （NDJSON over stdio + `QProcess` 子进程 + `initialize` / `session/*` + 权限自动应答 +
       崩溃隔离）；组合根新增 dsh 路径 / profile / workspace 设置项并串起与文件信源**共用**的下游
       覆盖链路；新增 `test_acp_event_mapper`（真实 dsh 报文夹具）与 `test_acp_client`
       （假 Agent 子进程端到端），**Debug / Release 各 22/22**。
      - **P7.2（通道启用与 MCP 桥接）已完成（2026-10-02）**：新增命名管道通道
      `LocalPipeTransport`（`QLocalServer`，**每条连接复用 `StdioTransport`**，故分帧 / MCP 方法映射 /
      token 门控与 stdio 通道同源；管道名唯一约定源 `kDefaultContextPipeName = "whalepet-context-v1"`）；
      `ContextApiService::start()` **一并启停 HTTP 与命名管道**且失败回滚；新增**控制台**桥接进程
      `whalepet-mcp.exe`（`src/app/mcp_bridge_main.cpp`，**故意不加 `WIN32`**：stdio ↔ 命名管道
      `Content-Length` 分帧字节转发，`--pipe` / `--token` / `--help`）；打包脚本与 NSIS 安装 / 卸载
      清单纳入该 exe；新增 `test_context_pipe`（8 用例，含**真实桥接进程端到端**），CTest **22 → 23**。
      - **P7.3（动态插件 DLL）已完成（2026-10-02）**：`DllPluginLoader` **接入组合根**
      （`PetWindow::setupDllPlugins()`，扫描 `<applicationDirPath>/plugins`，在构建菜单之前装载）；
      新增示例插件 `ext_hello`（合法）与 `ext_badabi`（`apiVersion=99` 负例）及 `test_dll_plugin`
      （装载 / ABI 协商 / 失败降级 / 缺失目录与非插件文件不报错），CTest **23 → 24**。
      `plugins/` **不随包分发**（`File /x` 排除 + 打包前清空 + 卸载非递归兜底，保护用户自装插件）。
      **Debug / Release 各 24/24**。
      - **踩坑**：P7.0 5 条；P7.1 2 条（TRAP-P7-006 / TRAP-P7-007）；P7.4 1 条
      （TRAP-P7-008：测试桩 server 的 stdio I/O）；P7.6 1 条（TRAP-P7-009：`signals` 是 Qt
      关键字宏）；P7.2 3 条（TRAP-P7-010：桥接两侧必须都分帧；TRAP-P7-011：`std::fread` 读管道会
      阻塞到读满 4096 字节而永久死锁，须用 `_read`；TRAP-P7-012：单测 `connectToServer()` 后同步等
      5s 致空等）；安全加固 8 条（TRAP-P7-013：HTTP 通道可被浏览器跨站调用；
      TRAP-P7-014：`windows.h` 的 `max` 宏；TRAP-P7-015：JSON 数字是 `double` 致小数静默截断 /
      越界 UB；TRAP-P7-016：桥接 socket 慢速流永久阻塞；TRAP-P7-017：`QWebSocket` 需真实握手；
      TRAP-P7-018：假服务与阻塞被测同线程互相饿死；TRAP-P7-019：指针链地址加法回绕；
      TRAP-P7-020：NaN/Inf 转整数是 UB），合计 **20 条**，见 `docs/pitfalls/`。
       - **P6+ 追加（桌面四边框贴边）**：拖到桌面（屏幕可用区域）四条边框 **20px** 以内即判定贴合、
         吸附对齐，并**立即**切换为对应方向的探头立绘（上 `home-bottom` / 下 `home-peek` /
         左 `settings-peek` / 右 `workbench-peek`）；贴边期间不切拖动立绘；判定为**纯逻辑**
         `core/DesktopEdge.h`（`test_smoke` 覆盖），贴边不进状态机、离开边框即恢复
         → `PRESENTATION.md` §3.1、`STATE-MACHINE.md` §1。
         立绘清单随之由 92 张增至 **93 张**（`home-bottom` 入 `assets.qrc`）。
         Debug / Release CTest 各 **17/17**。
      - **P7+ 追加（节日换装 + 工作 / 未工作立绘同步）**：新增纯逻辑 `core/FestivalRules.h`
        （`festivalPoseOf()`：公历固定日 10-31 / 12-25 / 02-14 + 农历小表 2026 / 2027 的春节·中秋，
        共 **5** 个节日，资源**全部复用既有 93 张立绘**、零新增美术）；
        `PetStateMachine::contextPose()` 在**静息态**按当日日期换装（跨零点自动换 / 脱），
        工作态（busy）与深夜 `sleep`、挂机 `afk` / `thinking`、浏览 / 游戏 / 离开一律让位
        —— 与参考项目「忙时情绪（含节日）让位」一致。
        同时把工作 / 未工作分类具名为 `core::workStateIsBusy()`（对齐参考 `BUSY_STATES`），
        并将 `WorkState::Idle` 的立绘由 `waiting` 对齐为 `idle-cute`（参考 `idle → idle-cute`）。
        详见 `STATE-MACHINE.md` §1.1 / §5.1、`PRESENTATION.md` §1.1。
   - **安全加固 + 极端边界测试（2026-10-03）**：按 `SECURITY-REVIEW.md` 修复本地
     Context API 的 HTTP 通道漏洞（「token 为空即不校验」+ 不校验 `Origin` ⇒ 浏览器可对
     本机端口发起跨站 JSON-RPC 调用）。改为**三层纵深防御**：`LocalHttpTransport::start()`
     在 token 为空时 **fail closed**（不监听）、`Content-Type` 必须 `application/json`
     （阻断 CORS 简单请求）、`Origin` 必须同源同端口（403）；令牌改定长比较；
     响应从不带 CORS 头。无令牌时只启用命名管道（浏览器不可达），组合根
     `PetWindow::setContextApiEnabled` 自动生成并落盘 256 bit 令牌，避免功能形同虚设。
     另修复 `SECURITY-REVIEW.md` §极端边界测试建议暴露的真实缺陷：HTTP 无缓冲/连接上限、
     桥接文件与 socket 读取无大小与**总时长**上限、CDP 发现不校验 `webSocketDebuggerUrl`
     主机且响应无大小上限、profile 数值越界（负数/小数/`1e30`）触发整数转换 UB、
     指针链与静态根**地址溢出**、float/double 的 NaN/Inf 转整数 UB。
     新增 `test_context_http_security`（11 例）与 `test_gamestate_boundaries`（23 例），
     并扩充 `test_game_companion`（+4 例启停边界）、`test_context_dispatch`（+1 例
     fail-closed 守卫）；`test_rpgmaker_adapters` 既有 8 例仍全绿。
   - **当前总量（EX3 后）**：`CMakeLists.txt` 现注册 **32 个测试目标**（Windows 下；
     `test_win32_observer` 为 `WIN32` 条件目标）。EX3 移除了 5 个外部游戏陪玩测试目标
     （`test_game_memory` / `test_game_memory_e2e` / `test_unity_adapters` /
     `test_rpgmaker_adapters` / `test_gamestate_boundaries`）与辅助进程 `game_target_sim`；
     保留 `test_game_companion`（判定 / 状态机通道 / 服务编排，改为假数据源驱动）。
     P9 新增 `test_service_plugins`（P9-A）、`test_ui_plugin_host`（P9-C）；自 P8 后陆续新增
     `test_pose_assets` / `test_recyclebin` / `test_code_easter_egg` / `test_game_companion`。
     **EX4 再新增 `test_minigame_companion` → 33 个测试目标**；**EX4 追加再新增
    `test_tokencatch`（接 Token 纯逻辑）→ 现为 34 个测试目标**（Debug / Release 各 34/34）。
   - **立绘加载路径 A（2026-10-04，即 `POSE-ASSETS.md` 阶段 B）**：按需加载 + 容量受限 LRU 替代「启动全量预载 93 张」。
     新增 `view/PoseImageLoader`（**严格图片限制**：尺寸必须 256×256、仅 Qt 原生支持的格式、
     尺寸闸门前置到解码之前 → 同时是超大图的 OOM 闸门）、`view/AssetsResource`
     （`Q_INIT_RESOURCE` 收敛为单一定义，修正 `PoseLibrary` 依赖 `main()` 调用顺序的隐患）；
     `PoseLibrary` 改为 core(12) / warm(22) / 按需 三档 + LRU(36) + 负缓存；
     新增 `test_pose_assets`（18 例，CTest 31 → 32）。M3 常驻内存 23.3 → **9.0 MiB**（≤10 MiB 目标达成），
     预载冗余率 40.9% → **0%**。Debug / Release 各 **32/32**
     → `POSE-ASSETS.md` §实施状态、`docs/pitfalls/`（新增 TRAP-EXT0-005 / 006）。
   - **仍未打 `Fin` 的阶段**：`ROADMAP-P1.md`（人工目视项待复验）与 `ROADMAP-P4.md`
     （自动化验证完成、人工复验未登记）——两者均为历史遗留状态，不是新的待办；
     是否补做人工验收并由其改签为 `-Fin` 由项目 owner 决定。
   - **P9（渐进式插件化）**：✅ **2026-10-06 完成**（P9-A / P9-B 于 2026-10-05 验收通过；
     P9-C 于 2026-10-06 验收通过；Debug / Release 构建退出码 0，CTest **37 个目标**，
     `deploy-release/` offscreen 冒烟通过）→ `ROADMAP-P9-Fin.md`。
     依据 `ARCHITECTURE.md` 附录 A 的 4 缺口（G1/G2/G3/G4）与 ROI 排序，**§A.5「暂不推进」已由 §A.6 推翻**：
     - **P9-A**（宿主服务注册化）：5 个无 UI 依赖的服务经 builtin 层注册进能力总线，各暴露 1 个只读状态能力
       （`service.growth` / `service.stomach` / `service.dialogue` / `service.easterEgg` / `service.recycleBin`），
       宿主从 `setupGrowth` / `setupStomach` / `setupDialogue` / `setupEasterEgg` / `setupRecycleBin` 剥离装配；
       新增 `src/viewmodel/builtin/`（10 个文件）与 `test_service_plugins`。**A1~A6 逐条通过**（2026-10-05）。
     - **P9-B**（外部进程型深化）：`plugins.json` 解析下沉为 `plugin::ProcessPluginConfig`，新增
       `ProcessPluginLoader::sessionStates()` 与设置页「外部插件」只读列表；A1~A6 同批通过。
     - **P9-C**（UI 宿主契约与贡献点协议）：按既有调研定义引入 **`IPluginUiHost`（G1）与贡献点协议（G2）**，
       使 UI 面板型插件可在**不修改宿主**的前提下注册 UI；新增 `src/plugin/ui/`（契约，仅前向声明 `QWidget`）
       + `src/view/ui/`（宿主分发 `UiContributionHost` + 试点 `StatusPanelUiPlugin`）；宿主「状态」入口改为
       贡献点驱动；新增 `test_ui_plugin_host`（CTest **36 → 37**）。**C1~C6 逐条通过**（2026-10-06）。
     - **踩坑**：`P-081` / `P-082` / `P-083`（P9-A/B）；`P-084`（P9-C：测试替身固定字段与断言期望不一致）。
     - **裁决与证据**：`ARCHITECTURE.md` §A.6（启动 P9-A/B）/ §A.7（启动并完成 P9-C）；
      验证与达成证据见 `ROADMAP-P9-Fin.md` §6。
   - **EX4（小游戏陪玩：插件侧自描述 + 陪玩侧通用聚合）**：✅ **2026-10-09 完成**
     （裁决与实现记录见 `ARCHITECTURE.md` 附录 **B.3 / B.6**）。把「状态折算」从陪玩侧
     **下沉到插件侧**：新增**可选**接口 `IMiniGameCompanionSource`（小游戏视图实现一次
     `companionSnapshot()`）、中立契约 `core::GameSnapshot` 与中立判定 `core::MiniGameCompanion`、
     陪玩侧**通用聚合** `viewmodel::MiniGameCompanionSource`；`IGameCompanionSource` 增加
     **向后兼容**的可选出口 `readSnapshot()`（既有数据源与测试替身**一行未改**）；
     扫雷 / 找小猫 / 国际象棋三款各实现一次自描述；宿主 `syncGameCompanion()` 随小游戏窗口
     显隐启停（无小游戏 → 零开销）。**`IMiniGamePlugin` 一族与 `MiniGameRegistry` 仍未改动**
     （插件化 §7 红线保持）。**接入收益：新增小游戏只需多写一个 `companionSnapshot()`，
     陪玩侧与宿主一行不改**。新增 `test_minigame_companion`（14 例），
     Debug / Release CTest 各 **33/33**（既有 32 项零回归）；踩坑 `P-094` … `P-096`
     （见 `docs/pitfalls/ex4/`）→ `MINIGAME-INTERFACE.md` §2.6 / §9、`PLUGIN-ARCHITECTURE.md` §7.3。
     - **EX4 追加（2026-10-09，第四个插件「接 Token」= 陪玩通用聚合的实战测试用例）**：
     按需求新增小游戏 **接Token**（`tokencatch`）：底部接取区接住落下的 **Token**（界面字「币」）+1 分，
     **接到白饭（界面字「饭」）即本局立即结束并播放 `daily-picnic` 立绘**（资源
     `dsh-whale-state-daily-picnic.webp`），达成目标 Token 数（三档 12 / 20 / 30）即通关、时限 60 秒。
     参考项目与历史提交里**没有**「接元宝」，故按「收集物 + 危险物」的下落接取语义**从零实现**、
     只按需求换上这套皮。落地严格走「4 步 + 1 步可选」：`core::TokenCatch`（零 Qt）+
     `TokenCatchView`（含 `companionSnapshot()`）+ `TokenCatchPlugin` + 注册表**追加一行**；
     **宿主（`PetWindow`）、设置页、结算、成就、陪玩侧一行未改**（实证清单见 `MINIGAME-INTERFACE.md` §12.6）。
     新增 `test_tokencatch`（13 例）与 `test_smoke` 两例（网格尺寸守卫 + **真实视图经通用聚合读取快照**），
     `test_plugin_registry` 内置插件数同步 3 → 4；两条新守卫均做**反向验证**。
     **Debug / Release CTest 各 34/34**（既有 33 项零回归）；踩坑 `P-099` / `P-100`
     （均为用例侧口径问题，见 `docs/pitfalls/ex4/`）→ `MINIGAME-INTERFACE.md` §12 / §9。
     - **语料扩充与按题立绘池（2026-10-10，预设问答）**：`DIALOGUE-CORPUS.md` 的 115 题
       （普通 100 / 私密 15，每题三答）接入 `assets/lines/dialogue.txt`，语料由 11 题
       增至 **126 题 / 390 条回答**；新增**按题立绘池**（`DialoguePoseRules.h` 的
       `kDialoguePoseRules` 107 条 + `dialoguePosesForQuestion()`；8 道操作 / 说明题回落类别池，
       既有 11 题行为不变，零新增美术）；新增语料口径与立绘池双向一致性断言
       （`test_line_table` / `test_preset_dialogue`），**Debug / Release CTest 各 34/34**。
       详见 `DIALOGUE.md` §2 / §3.1 / §8、`DIALOGUE-CORPUS.md` §6。
       - **EX5（小游戏体验优化，2026-10-10）**：① **国际象棋**难度由 3 档扩为 **6 档**
       （入门 / 休闲 / 中级 / 高级 / 专家 / 大师，搜索深度 **3 / 4 / 6 / 8 / 11 / 14**，
       **最低档深度 3**）；引擎侧改下 `go depth <n> movetime <ms>`（弱档靠深度限强、强档靠 movetime 兜底），
       并在 `dummy/stockfish/` 上按六档真实参数实测通过（均返回合法 `bestmove`）；
       棋盘默认把**玩家自己的一侧摆在下方**（执黑自动上下对调），新增「翻转棋盘」（**只上下对调**，列序恒 a→h）。
       ② **找小猫**单格 UI 减半（30 → **15px**）、6 张地图**各方向翻倍**（面积 ×4，窗口观感尺寸基本不变），
       物体表新增 4 类物件（螃蟹 / 海螺 / 海胆 / 瓶盖，共 12 类），`assets/lines/kitten.txt`
       物品专属台词扩到 **336 句**（要求 ≥ 300；全场合计 382 句），风格无厘头。
       新增 / 改写 4 条规格与界面守卫并**逐条反向验证**；Debug / Release CTest 各 **34/34**
       → `MINIGAME-INTERFACE.md` §9 / §10 / §11、`docs/pitfalls/ex5/`（`P-101` … `P-103`）。
       - **P10（工作能力插件）· 第一阶段：构建与部署目录收敛（2026-10-11，已完成）**：按用户指示把
       **构建目录固定为 `build/`** —— `scripts/package-release.ps1` 取消 `-BuildDir` 参数（硬固定
       `build`，只复用、不新建）；删除 `build-package/`（旧「打包专用目录 + `-DWHALEPET_PACKAGE=ON`」
       双轨）与 `deploy-release/`（旧开发部署目录），Release 产物改为落在**构建目录内**
       `build/Release/`（含 PDB，供崩溃分析）；`cmake/OutputLayout.cmake` 的 `WHALEPET_RELEASE_DIR`
       取代 `WHALEPET_DEPLOY_DIR` / `WHALEPET_DIST_DIR` / `WHALEPET_PACKAGE`，`.gitignore` 同步移除
       两条专属忽略规则。**原 `deploy-release/data/` 的真实存档已迁入 `build/Release/data/`（未丢失）**。
       回归：Debug / Release CTest 各 **35/35**；发布脚本复用 `build` 重出 0.3.0 三产物并通过
       `TESTING.md` §8.2 第 1～9 项（第 10 项安装包静默往返待人工验收）。踩坑 `P-105` / `P-106`
       见 `docs/pitfalls/p10/`。
       - **P10 范围与架构口径（用户已确认，2026-10-11）**：① 工作能力插件按**纯产出**立项（内置
       builtin 插件 + 预制 Python 块库走 qrc + 工作台面板；产出到用户指定目录，**不引入 Python
       解释器依赖**）；② 新增**「桌宠互动（菜单选项）」状态机通道**，优先级**仅低于深夜**，并由该
       通道**向工作插件暴露接口**（工作会话期间常驻工作立绘 / 表现）；③ 戳一戳彩蛋**迁移**进工作
       插件：工作期间至多触发一次，往即将产出的 Python 脚本里插入注释俏皮话；旧 `code_egg_*` 设置键
       **退役**，改用 `work.*` 键。**进度（2026-10-11）：① ✅ ② ✅ ③ ✅ ④ ✅** ——
       ②「菜单互动」通道（`core::MenuInteraction` + `EventType::MenuInteractionChanged` +
       `PetController::handleMenuInteraction()`；`contextPose()` 第 1 档、**仅低于深夜**；会话期间
       工作态 / 陪玩态「只记录不表现」，深夜让位）；③ **工作台**（`core::PythonBlocks` +
       `assets/python/blocks/` 唯一索引与 9 个功能块 + `viewmodel::WorkService` +
       `builtin::WorkServicePlugin`（能力 `service.work`，右键 / 托盘「工作台…」）+ `ui::WorkBenchPanel`；
       产出为 `QSaveFile` 原子写、**绝不覆盖**、目录必须用户**显式指定**）；④ 彩蛋迁移（会话内
       **至多一次**把俏皮话写成 `whalepet-egg` 注释；旧 `EasterEggService` 与其 builtin 插件删除、
       `core/CodeEasterEgg` 瘦身为话池 + 注释渲染）。验收：Debug / Release CTest 各 **36/36**
       （新增 `test_python_blocks`），发布脚本回归 §8.2 第 1～9 项通过（第 10 项待人工验收）；
       详见 [`ROADMAP-P10.md`](ROADMAP-P10.md) 与 `docs/pitfalls/p10/`（5 条）。
       - **P11（绘画模块）已完成（2026-10-11）**：① **工作台多页化** —— 新增通用「工作台页」贡献点
      （`ContributionKind::WorkbenchPage`）与页容器分发（`UiContributionHost::appendToTabs(kind)`，
      默认参数仍保持 `SettingsTab` 原行为），`WorkBenchPanel` 升级为页签容器（第 1 页仍是 P10「干活」页，
      其余页由插件贡献，**宿主不认任何具体页面**）；② **抽象画生成器**（`core/AbstractArt` 笔触序列 +
      `view/ui/AbstractArtView` 离屏累积 / 33ms 刷新 / 满幅淡出重来）；③ **线条画生成器**
      （`core/LineArt` 九部位拓扑，头 / 鳍 / 尾 / 眼 / 水柱由躯干与头**派生** ⇒ 拼接是构造性的；
      风格共用一份 `LineArtStyle`，同种子可复现）；④ **简易画板 + 屏幕取色**
      （`core/CanvasBoard` 笔触模型 + `view/ui/DrawingBoardView` 纯白画布；
      `platform/Win32ScreenColorPicker`：**1×1 BitBlt**（刻意不用 `GetPixel`）+ 系统 **Magnification API**
      放大镜 + `view/ui/ScreenColorPickerOverlay` 全屏覆盖层，左键取色 · 右键 / ESC 取消，
      `MagInitialize` 失败自动降级为自绘放大镜）。新增链接库仅 `gdi32` / `magnification`
      （Windows SDK 系统库，**非第三方依赖**，已获用户同意）；**未改动任何 qss**。
      验收：Debug / Release 构建退出码 0，CTest 各 **37/37**（新增 `test_drawing`，既有 36 项零回归）；
      踩坑 `P-110` … `P-112`（`docs/pitfalls/p11/`）→ [`DRAWING.md`](DRAWING.md)、[`ROADMAP-P11.md`](ROADMAP-P11.md)。
      - **EX7（菜单精简与开关并轨，2026-10-11）**：按用户指示移除右键菜单全部 7 个开关项
      （关键词感知 / 工作状态感知 / 本地 Context API / ACP / IDE 信号 / 回收站清理提醒 /
      随机闪现 / 我可以提问），统一收敛到设置面板：新增「智能感知」页（`SettingsDialog::buildSensingTab`）
      承载三个 P7 开关，其余开关复用「陪伴表现」页既有控件，按功能分页展示；菜单只保留动作与工具入口
      （投喂 / 戳一下 / 夸夸 / 回原位 / 日常 / 设置… / 小游戏… / 热词录入… / 我想问鲸鱼娘… / 退出）。
      `PetWindow` 运行期链路去除菜单勾选态中间层，改为按落库值直接应用，交互语义不变
      （即时生效 + 即时落库）；新增菜单结构守卫 `test_smoke::contextMenuKeepsActionsOnly`
      （含反向验证：mutation 下用例红灯）。Debug / Release CTest 各 **37/37**（零回归）；
      本轮无踩坑。→ `SETTINGS.md` §2 / §7 / §8 / §9。
      - **EX8（工作台「学习」栏，2026-10-11）**：工作台页签新增第 2 页「学习」（`builtin.study`，
      又一个 `WorkbenchPage` 贡献点，`order = 5` 紧随「干活」；**宿主与贡献点契约一行未改**）：
      ① 从「干活」唯一索引**手动导入**功能块条目并只读阅读「条目信息 + 原样代码块正文」
      （正文实时读源、与产出同源：新增只读访问器 `WorkService::blockBody`）；
      ② 另有**手动粘贴 / 从文件导入**外部代码文本（上限 256 KiB，不参与拼接）；
      ③ 「拼接整脚本」= 既有组装口径（`core::assembleScript`）→ 新增纯逻辑 `core::hoistImports`
      （**顶层 import 归位到注释头之后 + 去重**：按「去行尾注释 + 折叠空白」比较、保留首次出现的原文；
      缩进与跨行语句保持原位；无 import 零改动；幂等）——**只作用于学习页预览，干活产出脚本口径不变**；
      ④ 清单持久化到新设置键 `study_imported`（宿主 `applySettings` 链路注入 / 变化回写；
      坏文本不静默清空、与当前一致时不回声写库）。新增 `test_study`（14 例），
      Debug / Release CTest 各 **38/38**（既有 37 项零回归）；因改动 `cmake/*` 触发**发布脚本回归**，
      复用 `build/` 重出 0.3.0 三产物（`TESTING.md` §8.2 第 1～9 项通过，第 10 项待人工验收）；
      踩坑 `P-113` / `P-114`（`docs/pitfalls/ex8/`）→ [`STUDY.md`](STUDY.md)。
     - **P12（可观测性与口径收口，2026-10-19）**：① 冷启动分点计时（`src/common/StartupTrace.*`，
       9 个分点，指标 **M12**）；② 状态机 tick 耗时统计 + 超预算告警（`PetController::tickStats()`，
       **M13**）；③ 焦点态 qss（**只改 `project.qss`**，`default.qss` 零字节改动）；④ 智能感知页补齐
       6 个接入参数控件（`context_api_port` / `context_api_token` / `acp_signal_path` / `acp_dsh_path` /
       `acp_profile` / `acp_workspace`），ACP 参数变更自动重启子进程；⑤ 文案与口径修正
       （学习页「只供阅读」、GAMEPLAY「4 款小游戏」与 Lv3 羁绊口径、PRESENTATION 预载分档、
       `main.cpp` 版本号改为编译期 `WHALEPET_APP_VERSION` 真源）；⑥ 新增 [`PERFORMANCE.md`](PERFORMANCE.md)
       统一性能基线表（M1~M15，含旧 109 MB 口径作废裁决）；⑦ 新增 `test_docs_consistency`
       文档一致性门禁（立绘 / 成就 / 小游戏 / 语料 / 立绘池 / 测试目标数 / 版本号 / qss）。
       **Debug / Release CTest 各 40/40**（新增 `test_observability`、`test_docs_consistency`，
       既有 38 项零回归）→ [`ROADMAP-P12.md`](ROADMAP-P12.md)。
     - **EX9（界面与交互优化，2026-10-19）**：① 悬停微反应（光标进入**立绘内容区**轻微抬起 +1.5%，
       160ms 平滑回落，透明留白不触发，过渡期升 16ms 帧档）；② 双击专属表现
       （`EventType::DoubleClick` → `wink` + `click.double` 6 条台词，**不重复计养成**、清零三连击）；
       ③ 气泡左键：流式中补全整句 / 打完即关闭；④ **提醒优先级仲裁** `core::ReminderCoordinator`
       （优先级 / 同类间隔 / 占用窗口 / 排队过期），回收站 / 主动提问 / 闪现统一放行，
       回收站被挡下时不推进边沿状态、下一轮重试；⑤ 三个交互阈值设置项
       （`edge_snap_px` / `bubble_stream_ms` / `bubble_ttl_ms`，设置页「交互手感」组）；
       ⑥ 国际象棋键盘走子（Tab 聚焦 · 方向键移动虚线光标 · Enter 选中 / 落子 · ESC 取消，
       随棋盘翻转自动换向）；⑦ 设置页按功能拆页（「外观与互动」/「内容与服务」）+ 页签顺序守卫；
       ⑧ 小游戏界面一致性（结算标签上提基类 `MiniGameReward`、操作提示收敛 `minigame/MiniGameHints.h`、
       三款游戏补齐隐藏暂停计时）。`test_interaction` **11 例**，**Debug / Release CTest 各 41/41**
       （既有 40 项零回归）→ [`ROADMAP-EX9.md`](ROADMAP-EX9.md)。
     - **P13（语料库外置与图形化接入，2026-10-20）**：① 现有语料迁移为 JSON
       （`assets/corpus/builtin-lines.json` 766 条 + `builtin-dialogue.json` 126 题 / 390 答，
       旧 `assets/lines/*.txt` 删除）；② 新增 `viewmodel::CorpusLoader`：统一格式校验、目录遍历
       （根 + 2 层 / 跳过隐藏目录 / 按相对路径排序 / 200 文件上限）、合并（**内置在前、外部追加**、
       重复问答 id 保留首次）、容错（条目级跳过 + 文件级隔离）；③ 运行时接入
       `PosePresenter` / `DialogueService` / `PetController::reloadCorpus`；④ 设置页新增「语料库」页
       （启用外部语料 / 目录 / 状态统计 / 重新加载 / 手动新增台词与问答 / 导入 JSON），
       设置键 `corpus_external_enabled` / `corpus_dir`；⑤ 新增 `test_corpus`（10 例，含运行时
       重建集成用例）并把
       `test_line_table` / `test_chat` / `test_kitten` / `test_tokencatch` / `test_docs_consistency`
       改为读 JSON。**Debug / Release CTest 各 42/42**（既有 41 项零回归）→
       [`ROADMAP-P13.md`](ROADMAP-P13.md)、[`CORPUS.md`](CORPUS.md)。
     - **EX12（优化收口，2026-10-20）**：① **poses 索引治理**——`assets/poses/poses.json` 唯一真源 +
       `tools/gen_pose_names.py`（生成 / 漂移检测）+ `tools/audit_poses.py`（M1~M8、refs 回填），
       预载档位改由索引 `preload` 驱动（代码白名单降为兜底），5 张资产命名归族（`festival-valentine`
       + 4 张 peek），`test_pose_assets` 扩到 36 例（A1~A9 四方一致性）；
       ② **M9 预载命中率埋点**（`PoseLibrary::fetchStats()`）；
       ③ **运行日志落盘 + 级别开关**（`src/common/AppLog.*`，`<数据目录>/logs/whalepet-YYYYMMDD.log`，
       保留 7 天，设置项 `log_level`）；
       ④ **数据层 schema v2**：跳过重复建表 + 补 `idx_bond_diary_kind_detail_ts`；
       ⑤ **A2** 窗口隐藏即停表（M16 帧唤醒统计）+ **A4** 拖动位移 16ms 合并（M17）；
       ⑥ **M12 冷启动超标裁决为已知缺陷、不修复**（根 `README.md`「已知缺陷」）。
       **Debug CTest 43/43** → `docs/pitfalls/ex12/`、[`POSE-ASSETS.md`](POSE-ASSETS.md)、
       [`PERFORMANCE.md`](PERFORMANCE.md)、[`DATA-MODEL.md`](DATA-MODEL.md)。
     - **EX13（资源生命周期治理，2026-10-21）**：依据 [`NEXT-DIRECTIONS2.md`](NEXT-DIRECTIONS2.md) 对
       `references/dsh-pet-indesktop` **代码逻辑**的研判（其美术资源按 CC BY-NC-SA 类授权**全部否决、零引入**），
       首批落地三条：① **O1 立绘缓存字节预算**——`PoseLibrary` 由「条数上限 40」改为
       **10 MiB 字节预算主约束 + 条数安全上限**双闸，单条超预算拒收、逐出加逐空守卫、
       `residentBytes()` 改真实累计（256×256 资源下与旧口径等价，既有等式断言未改即通过）；
       ② **O3 单实例门**——新增 `common/SingleInstanceGuard`（`QLockFile`，stale 30 s，
       锁不可用/目录不可建时**降级放行**；`WHALEPET_ALLOW_MULTI=1` 为开发期逃生阀），
       消除多开导致的热键后注册失败、双托盘与 SQLite 并发写；
       ③ **O4 房间图集空闲释放**——关闭后累计不可见 ≥5 min 释放 1536×2288 图集（≈14 MiB，背景保留），
       重开自动重载（对应新指标 **M18**）。**Debug / Release CTest 各 45/45**（新增
       `test_single_instance`、`test_room_residency`，43 → 45）→
       [`ROADMAP-EX13.md`](ROADMAP-EX13.md)、[`PERFORMANCE.md`](PERFORMANCE.md)、`docs/pitfalls/ex13/`。
     - **EX13 追加（交互反馈优先 + 贴边上收，2026-11-14，owner 决策）**：
       ① **庆祝类表现改为延迟通道**——成就 / 任务完成 / 升级 / 全成就不再在交互同一栈内
       `applyOneShot`（单槽覆盖会把刚写入的 `react-*` / `wink` / `star` 直接顶掉，且成就 3s 短于
       点击 6s 会把交互窗口截断）；改为 `PetStateMachine::deferCelebration()` 排队，
       **停手满 3s（`kCelebrationIdleMs`）且无未到期一次性姿态 / 非拖拽**时在 `Tick` 兑现，
       同 `pose+scene` 去重（批量解锁只播一次）、队列上限 4；规则见 `STATE-MACHINE.md` §5.2；
       ② **贴边收窄为左右**——上下边框只有探头图、贴边期间没有任何交互反馈素材（点击回弹 /
       悬停 / 换姿态均不上屏），故 `detectDesktopEdge()` 只判定左右、上下既不吸附也不换图；
       上边框素材 `dsh-whale-peek-bottom.webp`（pose `home-bottom`）**退役**，
       立绘 **93 → 92 张**（索引 / qrc / `PoseNames.h` 同批重生成，refs 回填，M1 覆盖 92/92、零引用 0）；
       `home-peek` 保留但只服务 `q-edge` 问答立绘；
       ③ **回归用例**：`test_state_machine` 新增 6 例（不覆盖交互 / 3s 门槛独立生效 / 批量合并 /
       顺序接续 / 拖拽阻塞 / 全成就延迟），贴边判定与表现层用例同步收窄。
       **Debug / Release CTest 各 45/45**（目标数不变，`test_state_machine` 用例 31 → 37）→
       `PRESENTATION.md` §3.1、`STATE-MACHINE.md` §5.2、`POSE-ASSETS.md`、`SETTINGS.md`、
       `TESTING.md`、`manual/UX-HANDBOOK.md`。
     - **P7 交付核查**：P7.2（命名管道 + `whalepet-mcp.exe` 桥接）与 P7.3（`plugins/` DLL 装载）
     均已交付，逐项实现 / 接线 / 打包 / 测试核查见 **`docs/P7-REMAINING-INTERFACES-AUDIT.md`**。
   - **P8（时段常驻立绘 / 工作立绘池 / 预设问答）**：✅ 2026-10-04 完成（**当时** Debug CTest **33/33**；
     当前全套 **37 个目标**）
     → `ROADMAP-P8.md` / `DIALOGUE.md` / `docs/pitfalls/`。要点：
     ① 时段常驻立绘（日间 `idle-cute` / 傍晚 `night` / 深夜 `daily-pajama`；**2026-10-04 二次修订**：深夜无唤醒态，点击不换立绘、满 10 次转虚弱，跨时段当帧立即刷新）；
     ② 编程态常驻 `running` + 13 张 `work-*` 立绘池（60s 轮转，联动热词命中与 ACP 工作态）；
     ③ 预设问答（**主人提问 → 鲸鱼娘回答**；面板标题「主人的问题」，**五选一**：
     固定 1 个天气问题（未配置彩云 key/城市时禁用）、固定 1 个敏感私密问题
     （好感度 ≥ 5000 解锁、每日 3 次），其余 3 题每次随机刷新；每题三个预设回答随机取一、
     以文字输出；敏感 / 选择 / 天气三类**独立立绘池**）。
     立绘档位随功能扩张调整为 core **14** + warm **25**（容量 36 → 40，M3 仍 ≤ 10 MiB，见 `POSE-ASSETS.md`）。
4. 除 ROADMAP 外的一般设计文档（如本页表格中的设计类文档）**不使用** `Fin` 后缀，其完成状态统一在本索引表「状态」列维护。
5. **踩坑记录命名 `docs/pitfalls/<阶段>/P-<三位序号>-<短横线短语>.md`**：按实施阶段分文件夹（`p1/` … `p11/`、`ext0/`、`ex1/` … `ex6/`、`ex8/`），每个**真实问题**独立成一份文件；序号**全局单调递增、不复用、不重排**。
   - **唯一入口**：`docs/pitfalls/index.md`（`docs/README.md` §七 指向它）。新增条目必须同时在 `index.md` 的「按阶段索引」补一行；**不得另建第二套踩坑目录或入口**。
   - **原始编号保留**：条目内保留历史编号 `TRAP-<阶段>-<序号>`（如 `TRAP-P7-011`），用于与既有文档、ROADMAP 与提交记录交叉引用。
   - **触发时机**：实施过程中**真实遇到** Bug、构建/配置失败、环境异常、行为与验收标准不符等问题时，**逐条新建文件**；问题解决前不得美化、删除或提前标记完成。
   - **禁止编造**：仅记录已实际复现并排查过的问题，不得凭想象填写未发生条目。
   - **每条记录字段**：现象（可复现步骤 / 报错原文）→ 根因 → 解决或规避 → 影响与关联文档（以 `debug` 技能第 4 节为准）。
   - **非条目材料**（新增条目模板、阶段实测结论、待人工验收项）统一放 `docs/pitfalls/index.md` §二，**不得混入条目文件**。
   - 踩坑记录**不随阶段完成而改序号或删除**，作为历史留存长期保留。
   - **迁移说明**：原按阶段聚合的 `docs/traps-P1.md` … `docs/traps-P8.md`、`docs/traps-extend0.md`、`docs/traps-ex1.md`（共 10 份）已于本次目录改造中按规范拆分为 **80 份**独立条目文件（`P-001` … `P-080`），**正文未改动**，原文件已删除。
6. **当前测试目标数**：**48 个**（真源 = `cmake/Tests.cmake` 与 `cmake/PluginExamples.cmake` 的 `add_test(NAME …)` 计数，Windows 下含条件目标 `test_dll_plugin`）。该数字由 `test_docs_consistency` 断言；**新增测试目标必须同轮更新本行**。
   - EX13（2026-10-21）新增 `test_single_instance`（单实例门）与 `test_room_residency`（房间图集空闲释放）：43 → **45**。
   - EX14（2026-11-14）新增 `test_voice`（语音键与生成器向量一致 / 点击去抖判定 / 音量曲线 / 语音包容错）：45 → **46**。
   - EX15（2026-11-16）新增 `test_external_companion`（外部文件快照协议 / 新鲜度 / 通知去重限流 / 文本直出）：46 → **47**。
   - 鲸鱼娘的日记本（2026-12-22）新增 `test_diary`（剧本/语料/每日触发/设置键/工具缺失降级）：47 → **48**。

---

## 三、已锁定的产品决策

| # | 决策项 | 结论 |
|---|---|---|
| 1 | 产品形态 | **独立桌面应用**（双击即用，无宿主依赖） |
| 2 | 目标平台 | **仅 Windows** |
| 3 | 技术路线 | **原生 Qt 底座 + 移植 whale 的 JS 逻辑与资产** |
| 4 | 运行形态 | **原生 Qt Widgets**（非 WebEngine、非 Web 壳） |
| 5 | 桌宠形象 | **鲸鱼娘**，复用参考项目的 92 张 webp 立绘（曾新增 1 张贴边立绘 `home-bottom`，2026-11-14 退役，合计 **92 张**） |
| 6 | 动画方案 | **不做逐帧动画**，采用「静态立绘 + 程序化动效」 |
| 7 | 玩法主线 | **以 whale 的养成系统为主** |
| 8 | 保留的延伸功能 | **仅保留「梗聊天」**；数据源全部落在安装目录 |
| 9 | 数据存储 | **SQLite**；**不迁移**参考项目历史数据 |
| 10 | 测试与受众 | 不沿用参考项目测试体系；**自研测试用例**；面向个人使用 |

---

## 四、参考项目与复用边界

| 参考项目 | 路径 | 复用什么 | 不复用什么 |
|---|---|---|---|
| DesktopPet | `references/DesktopPet/` | 透明置顶窗口 / 拖拽 / 右键菜单的实现思路；分层解耦思路 | 其构建系统（Qt 6.9.1 + MinGW）、GIF 播放路线、RPG 玩法 |
| dsh-whale-musume | `references/dsh-whale-musume/` | 92 张立绘；状态机纯逻辑；养成/成就/任务/签到/日记规则；台词库与关键词感知 | DSH DOM 契约层、天气、余额、TTS、无障碍、主题适配、注入式设置 |

---

## 五、明确不做（Out of Scope）

- 任何宿主（DeepSeek Harness）相关的 DOM 契约、设置页 slot 注入、localStorage 数据。
- 余额代理、无障碍模式、宿主主题跟随。
- **在线 TTS → 已改签为「不做在线 TTS」**（2026-11-14，owner 决策）：离线语音播报**已放开**，
  音频以**独立扩展包**分发，运行期不联网、不内嵌 TTS 引擎；口径见 [`VOICE.md`](VOICE.md)、
  阶段见 [`ROADMAP-EX14.md`](ROADMAP-EX14.md)。原「MiMo TTS 播报」的口径**继续不做**。
- ~~天气（Open-Meteo）~~ → **P8 修订**：天气以**受限形态**回归 —— 仅作为预设对话的「天气题」，
  数据源为**彩云天气**（非 Open-Meteo），且 **key / 城市为空时完全不联网**；不做天气卡片、
  不做待机闲聊插天气、不做多城市（见 `DIALOGUE.md` §5、`SETTINGS.md` §8）。
- 逐帧动画素材制作。
- 跨平台（macOS / Linux）适配。
- **外部游戏陪玩**：2026-11-16 修订（EX15）——**仅允许自研游戏**，且只走**本地文件快照 + 只读文本**；
  不做第三方商业游戏适配，不做内存读取 / 指针链 / 注入 / 反调试 / CDP（红线见 `ARCHITECTURE.md` 附录 B.7）。

### 5.1 依赖口径（P7 修订）

- **原口径**（P0–P6）：`ARCHITECTURE.md` §2 曾写「**零新依赖**」。
- **现行口径**（P7 起）：**零第三方依赖，允许 Qt 官方模块**。
  - 新增 `Qt6::Network`（`QTcpServer` / `QLocalServer`）用于**本机回环**通道；
  - JSON 序列化用 `Qt6::Core` 的 `QJsonDocument` / `QJsonObject`，**不引**第三方 JSON 库；
  - SQLite 仍走 `Qt6::Sql` 的 QSQLITE 驱动；插件动态加载用 Qt 官方 `QPluginLoader`。
- 该修订已同步至 `ARCHITECTURE.md` §2/§3，并记录于 `PLUGIN-ARCHITECTURE.md` §3.2。

---

## 六、开发协作与调试约定

1. **崩溃一律交回用户调试，AI 不得自行排查。**
   一旦出现崩溃（进程异常退出、访问违例，如退出码 `0xC0000409` / `-1073740791`、`0xC0000005` 等），**立即停止**继续编译、构建、测试与复现尝试；**不得**自行加 ASan/调试器插桩、不得新建 sanitizer 构建目录、不得用「改代码试探」的方式定位。应改为**如实记录现象并交回用户**，由用户使用 **Qt Creator**（Debug 构建 + PDB）或 **WinDbg** 等调试器定位。
2. **交回用户时必须给出**：可复现步骤、退出码/报错原文、涉及的构建配置与二进制路径、已排除项，以及**明确标注**哪些是「已验证」、哪些只是「推测」。
3. **崩溃排查的临时产物**（sanitizer 构建目录、转储、日志）不进入仓库；如需新建独立构建目录，先与用户确认。
4. **修复顺序**：由用户调试确认根因后，AI 再实施修复，并把结论按 `docs/pitfalls/` 规范记入对应阶段踩坑记录。
5. **全量回归必须包含构建 / 发布脚本回归。**
   「全量回归」= **CTest（Debug + Release）** ＋ **发布脚本回归**，两者同轮完成，缺一不可。
   触发条件：改动过 `CMakeLists.txt` / `cmake/*` / `scripts/*` / 随包二进制 / 资源清单 / 版本号。
   动作：先在 `build` 上重新 configure + 构建（`--config Release`），再跑
   `scripts/package-release.ps1`，然后逐条核验 [`TESTING.md`](TESTING.md) **§8.2** 的 11 项清单
   （三产物齐备且命名合规、无调试符号、`engine/` 为空且无 `plugins/`、`LICENSE` 随包、
   **干净 PATH 启动存活**、安装包静默安装/卸载往返），并把版本与产物登记到 [`release.md`](release.md)。
   **约束**：① 脚本退出码必须显式判定（不得用管道末端 cmdlet 判据，见 `P-096`）；
   ② 发布产物不含 `qoffscreen.dll`，发布级冒烟走「干净 PATH + 真实平台 + 有界存活」，不得用 offscreen；
   ③ 安装包需提权，静默往返无法自动完成时**登记为待人工验收**，不得记作通过；
   ④ 未完成本步**不得**宣称本轮发布门禁通过。

---

## 七、踩坑记录索引

> **唯一入口**：本区只指向 **[`pitfalls/index.md`](pitfalls/index.md)**（索引表在该文件内维护），不在此重复列表。
> **存放规则**：按实施阶段分文件夹 —— `docs/pitfalls/p1/` … `p8/`、`p9/`、`p10/`、`p11/`、`ext0/`、`ex1/` … `ex6/`、`ex8/`；每个真实问题一份文件，命名 `P-<三位序号>-<短横线短语>.md`，序号**全局单调递增、不复用、不重排**。
> **原始编号**：条目内保留历史编号 `TRAP-<阶段>-<序号>`（如 `TRAP-P7-011`），可与既有文档 / ROADMAP / 提交记录交叉引用。
> **非条目材料**（新增条目模板、阶段实测结论、待人工验收项）：见 `pitfalls/index.md` §二。
> **迁移说明**：原按阶段聚合的 `docs/traps-P1.md` … `traps-P8.md`、`traps-extend0.md`、`traps-ex1.md` 已拆分为 **80 份**独立条目文件，正文未改动；源码与文档注释中凡引用旧文件名者，一律指向 `docs/pitfalls/`。

阶段与文件夹对照：

| 阶段 | 文件夹 | 条目数 | 序号区间 |
|---|---|---|---|
| P1 | [`p1/`](pitfalls/p1/) | 5 | `P-001` … `P-005` |
| P2 | [`p2/`](pitfalls/p2/) | 12 | `P-006` … `P-017` |
| P3 | [`p3/`](pitfalls/p3/) | 5 | `P-018` … `P-022` |
| P4 | [`p4/`](pitfalls/p4/) | 6 | `P-023` … `P-028` |
| P5 | [`p5/`](pitfalls/p5/) | 3 | `P-029` … `P-031` |
| P6 | [`p6/`](pitfalls/p6/) | 7 | `P-032` … `P-038` |
| P7 | [`p7/`](pitfalls/p7/) | 20 | `P-039` … `P-058` |
| P8 | [`p8/`](pitfalls/p8/) | 10 | `P-059` … `P-068` |
| EXT0 | [`ext0/`](pitfalls/ext0/) | 5 | `P-069` … `P-073` |
| EX1 | [`ex1/`](pitfalls/ex1/) | 12 | `P-074` … `P-080`、`P-087` … `P-091` |
| P9 | [`p9/`](pitfalls/p9/) | 4 | `P-081` … `P-084` |
| EX2 | [`ex2/`](pitfalls/ex2/) | 2 | `P-085` … `P-086` |
| EX3 | [`ex3/`](pitfalls/ex3/) | 2 | `P-092` … `P-093` |
| EX4 | [`ex4/`](pitfalls/ex4/) | 7 | `P-094` … `P-100` |
| EX5 | [`ex5/`](pitfalls/ex5/) | 3 | `P-101` … `P-103` |
| EX6 | [`ex6/`](pitfalls/ex6/) | 1 | `P-104` |
| P10 | [`p10/`](pitfalls/p10/) | 5 | `P-105` … `P-109` |
| P11 | [`p11/`](pitfalls/p11/) | 3 | `P-110` … `P-112` |
| EX7 | 无条目（本轮无踩坑） | 0 | — |
| EX8 | [`ex8/`](pitfalls/ex8/) | 2 | `P-113` … `P-114` |
| P12 | （暂无条目：本轮无踩坑） | 0 | — |
| EX9 | [`ex9/`](pitfalls/ex9/) | 1 | `P-115` |
| P13 | [`p13/`](pitfalls/p13/) | 1 | `P-116` |
| EX11 | [`ex11/`](pitfalls/ex11/) | 1 | `P-117` |
| EX12 | [`ex12/`](pitfalls/ex12/) | 4 | `P-118` … `P-121` |
| EX13 | [`ex13/`](pitfalls/ex13/) | 2 | `P-122` … `P-123` |
