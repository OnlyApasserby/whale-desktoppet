# P13 · 语料库外置与图形化接入

> 阶段性质：**主阶段（可交付里程碑）**，编号 `P13`。
> 目标：把「只能改包内 txt、改完要重新构建」的语料维护方式，换成「JSON 单一格式 +
> 外部目录追加 + 设置页图形化接入」。
> 规格单一真源：[`CORPUS.md`](CORPUS.md)（本文只记范围与验收，不重复格式细节）。

---

## 1. 范围

| # | 交付物 | 落点 |
|---|---|---|
| ① | **语料迁移为 JSON** | `assets/corpus/builtin-lines.json`（766 条）、`builtin-dialogue.json`（126 题 / 390 答）；`assets/lines/*.txt` 删除；`assets.qrc` 改登记 |
| ② | **统一加载器** | `src/viewmodel/CorpusLoader.{h,cpp}`：解析 / 校验 / 目录遍历 / 合并 / 追加 / 导入 |
| ③ | **运行时接入** | `PosePresenter::loadBundledLines` 改读 JSON；`DialogueService::loadBundled` 改读 JSON + `applyCorpus`；`PetController::reloadCorpus` 统一重建 |
| ④ | **设置项与页面** | `corpus_external_enabled` / `corpus_dir`（json_ext）；设置页新增「语料库」页（目录 / 启用 / 状态 / 重新加载 / 手动新增台词与问答 / 导入 JSON） |
| ⑤ | **迁移脚本** | `scripts/convert-lines-to-corpus.ps1`（一次性；源 txt 删除后仅作历史留档） |
| ⑥ | **测试** | 新增 `test_corpus`（7 例）；改造 `test_line_table` / `test_chat` / `test_kitten` / `test_tokencatch` / `test_docs_consistency` 改读 JSON；`test_interaction` 页签顺序 +1 |

### 1.1 格式与规则（摘要，详见 `CORPUS.md`）

- 文件头：`format = "whalepet-corpus"`、`version = 1`、`entries[]`；
- 条目：`line`（`scene` + `text`）或 `dialogue`（`id` + `category` + `question` + `answers{slot: [文本]}`）；
- 目录：根 + **2 层**子目录，跳过隐藏目录与符号链接，`*.json` 大小写不敏感，按相对路径排序；
- 合并：**内置在前、外部追加**；重复问答 id 保留首次；外部不能覆盖内置；
- 限额：单文件 1 MiB / 5000 条，≤ 200 个文件，单条文本 ≤ 2000 字符；
- 容错：条目级错误跳过并告警，文件级错误整包跳过，单文件失败不连坐。

---

## 2. 明确不做

- 页面内**条目列表的编辑 / 删除 / 拖拽排序**（需要稳定条目 id 与撤销语义，另立项）；
- 在线语料市场、下载、版本升级与冲突合并 UI；
- 旧 `.txt` 格式的图形化导入（迁移已完成，只保留 JSON）；
- 外部语料覆盖 / 禁用内置条目（内置是基线，改内置必须改 JSON 并重新构建）；
- 词典级校验（如 `scene` 是否属于已知集合）：允许用户自定义新场景，仅做非空 / 长度校验。

---

## 3. 验收标准（A1~A6）

| 项 | 条件 | 判定方式 |
|---|---|---|
| A1 构建 | Debug / Release 退出码 0 | `cmake --build … --config Debug/Release` |
| A2 测试 | CTest **42 个目标**全绿（新增 `test_corpus`） | `ctest -C Debug/Release` |
| A3 产物 | 外部语料为运行期数据，不进安装包；发布产物不含 `assets/lines/` | 打包清单核对 |
| A4 文档 | `CORPUS.md`、`ROADMAP-P13.md`、`README.md`（索引 / 规模 / 测试目标数）、`CHAT.md`、`DIALOGUE.md`、`DIALOGUE-CORPUS.md`、`MINIGAME-INTERFACE.md`、`TESTING.md`、`SETTINGS.md`、`manual/UX-HANDBOOK.md`、`NEXT-DIRECTIONS.md`、`pitfalls/index.md` 同步 | 文档对照 + `test_docs_consistency` |
| A5 行为 | 内置语料迁移后 126/390 与场景覆盖口径不变；外部追加 / 重载 / 图形化新增可复现 | CTest + 手工 |
| A6 用户确认 | 目视：设置页「语料库」页、手动新增后气泡生效、外部包导入 | 人工 |

---

## 4. 风险与取舍

| 风险 | 处置 |
|---|---|
| 一次性替换 10 个 txt，回归面大 | 迁移前先写 JSON 解析器与 `test_corpus`；迁移后用等价口径（126/390、场景覆盖）逐项断言 |
| JSON 手写错误导致整组不说话 | 条目级错误只跳过该条；设置页显示告警数与首条原因；`qWarning` 落应用输出 |
| 同一 (id, slot) 覆盖语义 | JSON 路径使用 `appendAnswer`（追加候选），不复用旧的 `addAnswer`（覆盖） |
| 热重载导致候选累积 | `LineTable::clear()` + `DialogueService::loadBundled()` 重建；外部语料每次重扫，不做增量 |
| 用户误改 `custom-corpus.json` 成坏文件 | 图形化追加时**拒绝覆盖**坏文件并提示；外部加载时跳过并告警，不影响内置 |
| 旧脚本在 txt 删除后不可用 | 脚本保留为历史留档并在文件头写明；缺失时明确报 `missing corpus file` |

---

## 5. 交付记录

| 日期 | 内容 | 结论 |
|---|---|---|
| 2026-10-20 | ①~⑥ 落地；`test_corpus` 10 例（含运行时 `reloadCorpus` 集成）；Debug / Release CTest 各 42/42；Release 冒烟日志确认内置 1156 条台词（766 台词 + 390 问答回答）/ 126 道问答、无语料告警 | 待 A6 目视确认 |
