# L5 · 数据层：Qt SQL / SQLite / 仓储模式

> 阶段定位：养成数值、设置、成就、签到、日记、热词全部落 SQLite。本阶段读透
> `src/model/`（22 个文件），掌握 Qt 的数据库编程与「仓储（Repo）分层」写法。

## 阶段目标

- 会用 `QSqlDatabase` 连接 SQLite，写 `prepare` / `bindValue` / `exec` 查询；
- 理解连接管理、事务、schema 迁移与「三级降级」存储策略；
- 掌握仓储模式：上层服务不写 SQL，只调 repo 方法；
- 能新增一个设置键并走完「读 → 改 → 落库 → 重启恢复」全链路。

## 先修

- L3（QObject 基础）；
- 基本 SQL 概念（表、行、主键、`INSERT` / `UPDATE` / `SELECT`）。

## 对应源码（本阶段教材）

| 文件 | 学什么 |
|---|---|
| `src/model/Database.{h,cpp}` | 本阶段大教材：唯一连接实例、禁拷贝、`open()/openAt()/openPath()/openMemory()`、`beginTransaction/commit/rollback`、`meta` 表读写、`schemaVersion()` |
| `src/model/DataPaths.{h,cpp}` | **三级降级**：安装目录 → 用户目录 → 内存库；每级不可用的判定与告警（不崩溃、不静默） |
| `src/model/Schema.{h,cpp}` | 建表与版本迁移：`schema_version` 驱动的 upgrade 链 |
| `src/model/SettingsRepo.{h,cpp}`、`src/model/SettingsData.h` | 设置读写：普通键 + `json_ext` 扩展键（如 `work_output_dir`、`study_imported`、`acp_signal_path`） |
| `src/model/PetStateRepo.{h,cpp}`、`src/model/PetStateData.h` | 养成数值（等级/经验/心情/好感/饱食/羁绊/累计陪伴）的读写 |
| `src/model/AchievementRepo`、`QuestRepo`、`SigninRepo`、`DiaryRepo`、`HotwordRepo` | 同一模式的重复运用：对比读能快速掌握「一个表 = 一个 repo」 |
| `src/viewmodel/GrowthService.{h,cpp}` | 上层如何消费 repo：读数值 → 算规则 → 写回 → 发信号 |

## 知识点清单

| 知识点 | 项目中的实例 | 掌握标准 |
|---|---|---|
| `QSqlDatabase` 与连接名 | `Database::m_connectionName`、`db()` 访问器 | 知道连接按名管理、默认连接的概念 |
| 预编译语句 | repo 里的 `prepare()` + `bindValue()` + `exec()` | 理解防注入与性能，绝不字符串拼 SQL |
| 查询结果遍历 | `QSqlQuery::next()` + `value()` 取值 | 会把一行映射成一个 struct |
| 事务 | `beginTransaction/commit/rollback`（签到 + 数值累加等复合写） | 说得清「哪类操作必须进事务」 |
| schema 迁移 | `Schema` 按版本号升级 | 能设计「加一列不丢老数据」的迁移 |
| 降级策略 | `DataPaths` 三级目录 + 最终内存库 | 能解释「安装目录不可写」时程序如何不丢功能 |
| 仓储模式 | `*Repo` 一族：上层零 SQL | 能说出分层好处（可换存储、可单测） |
| `json_ext` 扩展键 | `SettingsRepo` 的 JSON 文本列存设置 | 理解「结构化扩展位」如何避免频繁改表 |
| 单测注入 | `Database::openMemory()` / `openPath(":memory:")` | 会写不碰真实文件的数据库测试 |

## 实践任务

### 任务 1 · 读：打开一条数据库的完整旅程

从 `main()` → `PetWindow` 组合根持有 `Database` → `Database::open()` → `DataPaths` 选目录 →
`Schema` 建表/迁移 → 某个 repo 第一次读设置，把每一步的失败分支列出来。

**验收**：能回答「三个目录都不可写时会发生什么」（答案：内存库 + 日志告警，功能不中断）。

### 任务 2 · 改：新增一个设置键

仿照 `work_output_dir` 或 `study_imported`（后者链路见 `docs/STUDY.md` §5），
新增键 `my_debug_flag`：`SettingsData.h` 加字段 → `SettingsRepo` 读写 → 宿主 `applySettings`
注入 → 某个行为读它 → 变化时回写。

**验收**：能画出「页面改 → 宿主 load + 只改该键 + save」的回写链路，并说明
「与当前一致时不回声写库」如何实现（抑制重复写）。

### 任务 3 · 读：迁移设计

读 `Schema.{h,cpp}`，回答：当前 `schema_version` 是多少？加一列的正确做法是什么？
为什么不能简单删库重建？

**验收**：能写出一段「v1 → v2 加列」的迁移伪代码。

## 自检问题

1. `Database` 为什么删除拷贝构造？如果被拷贝会发生什么（连接名重复）？
2. 事务在哪个 repo 方法里用？复合写不用事务的风险是什么（中途失败留半截数据）？
3. 三级降级的顺序和理由？为什么最终降级是内存库而不是退出程序？
4. 上层服务为什么不允许直接写 SQL？（仓储边界；`StudyService` 的注释明确「不直接读写数据库」）
5. `json_ext` 里存 `study_imported` 这类结构化数据，比加一张表好在哪？

## 延伸阅读

- [`../DATA-MODEL.md`](../DATA-MODEL.md)（表结构、存储路径、版本迁移与降级）
- [`../SETTINGS.md`](../SETTINGS.md)（设置项全清单）
- [`../STUDY.md`](../STUDY.md) §5（`study_imported` 的完整落库链路范例）
- `tests/test_database.cpp`、`tests/test_settings.cpp`（内存库注入测试写法）
