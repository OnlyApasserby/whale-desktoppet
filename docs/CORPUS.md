# 语料库（CORPUS）· 数据格式、加载规则与图形化接入

> **本文件是语料格式与加载规则的单一真源**。内置语料、外部语料、设置页「语料库」页与
> `test_corpus` / `test_docs_consistency` 均以此为准。
> 落地实现：`src/viewmodel/CorpusLoader.{h,cpp}`；内置数据：`assets/corpus/*.json`；
> 迁移一次性脚本：`scripts/convert-lines-to-corpus.ps1`。

---

## 1. 现状与迁移（EX10 / P13）

| 项 | 迁移前 | 迁移后 |
|---|---|---|
| 场景台词 | `assets/lines/*.txt`（9 个文件，`场景key\|文本`） | `assets/corpus/builtin-lines.json`（**766 条**） |
| 预设问答 | `assets/lines/dialogue.txt`（`q\|` / `a\|` 行） | `assets/corpus/builtin-dialogue.json`（**126 题 / 390 条回答**） |
| 加载 | `PosePresenter::loadBundledLines` 逐个读 9 个 qrc 文本；`DialogueService::loadBundled` 读 1 个文本 | 二者统一走 `CorpusLoader`（同一套 JSON 解析与校验） |
| 扩展 | 只能改包内文件、重新构建 | 外部目录按规则追加；设置页可图形化新增 / 导入 / 重载 |

**旧 `.txt` 已从仓库删除**（内容已 1:1 迁移，`builtin-lines.json` 与 `builtin-dialogue.json` 为唯一真源）。
迁移脚本保留作历史留档：它从旧 txt 生成 JSON；源文件删除后运行会明确报 `missing corpus file`。

---

> **附：日记语料（2026-12-22）**：`assets/corpus/builtin-diary.json` 使用同一文件头（`format/version`），但条目为 `type="diary"`，
> 由独立的 `DiaryCorpusLoader`（`src/viewmodel/DiaryCorpus.*`）加载为「输入剧本」（`ops`: text/pause/backspace/enter/save），
> 不进入气泡台词表，也不参与本文件的 `line` / `dialogue` 外部目录规则；详见 [`DIARY-BOOK.md`](DIARY-BOOK.md) §4。

## 2. 数据结构

### 2.1 文件级

一个 `.json` 文件是一个「语料包」，必须满足：

```json
{
  "format": "whalepet-corpus",
  "version": 1,
  "name": "显示名（可选，用于设置页展示）",
  "entries": [ /* 条目数组 */ ]
}
```

| 字段 | 类型 | 必填 | 规则 |
|---|---|---|---|
| `format` | string | ✅ | **必须**等于 `whalepet-corpus`，否则整包拒绝 |
| `version` | int | ✅ | **必须**为 `1`；未来版本整包拒绝（不猜测兼容） |
| `name` | string | ⬜ | 任意；仅展示用 |
| `entries` | array | ✅ | 条目对象数组；超过 5000 条整包拒绝 |

### 2.2 条目：场景台词（`line`）

```json
{ "type": "line", "scene": "click.head", "text": "再摸？一次收费一个蛋糕，主人记好账🍰" }
```

| 字段 | 规则 |
|---|---|
| `type` | `"line"` |
| `scene` | 非空；对应状态机 / 小游戏 / 聊天的场景 key（如 `click.head`、`greet.morning`、`meme.omg`、`kitten.shell`） |
| `text` | 非空，≤ 2000 字符；允许 `|`、换行转义等任意字符 |

语义：等价于旧 `scene|text` 一行；**同一 scene 可有多条**，由 `LineTable::pick` 随机取一条（带最近 8 条去重）。

### 2.3 条目：预设问答（`dialogue`）

```json
{
  "type": "dialogue",
  "id": "q-custom-1",
  "category": "normal",
  "question": "今天想吃什么？",
  "answers": {
    "0": ["火锅！但要主人请客"],
    "1": ["随便，主人做什么我吃什么"],
    "2": ["想吃甜的，心情会变好"]
  }
}
```

| 字段 | 规则 |
|---|---|
| `type` | `"dialogue"` |
| `id` | 非空；**跨文件唯一**（重复时保留首次并告警）；回答的台词 key 为 `dialogue.<id>.<slot>` |
| `category` | `normal` / `choice` / `sensitive` / `weather`，其它值整条拒绝 |
| `question` | 非空，≤ 2000 字符（面板上显示给用户选的「主人的问题」） |
| `answers` | 对象：`slot → 文本数组`；普通 / 选择 / 私密题用 `"0"/"1"/"2"`，天气题用天气类型 id（`sunny` / `rain` / …）；同一 slot 可多条；整题 ≤ 24 条 |

语义：等价于旧 `q|` + `a|` 行组；「每题三条回答随机取一」由 slot 选择实现，slot 内多候选再由
`LineTable::pick` 随机，二者与迁移前完全一致。

### 2.4 单条目的容错边界

| 情况 | 处理 |
|---|---|
| 未知 `type` / 条目不是对象 | 跳过该条 + 告警（文件仍算成功） |
| `scene` / `text` / `id` / `question` 为空或超长 | 跳过该条 + 告警 |
| `category` 非法 | 跳过该条 + 告警 |
| `answers` 没有有效文本 | 跳过该题 + 告警 |
| 跨文件重复 `id` | 保留首次，后者跳过 + 告警 |

> 设计取舍：**条目级错误不连坐文件**（便于用户边写边试）；**文件级错误整包跳过**（格式 / 版本 / 条目数超限）。

---

## 3. 文件夹遍历与加载规则（`CorpusLoader::loadDirectory`）

### 3.1 位置

| 场景 | 目录 |
|---|---|
| 未配置 `corpus_dir` | `<数据目录>/corpus/`（数据目录 = `whalepet.db` 所在目录；内存模式回落 `AppDataLocation`） |
| 配置了 `corpus_dir` | 该绝对路径；不存在 = 不加载外部语料（**不猜测、不创建**） |
| 内置语料 | qrc：`:/corpus/builtin-lines.json`、`:/corpus/builtin-dialogue.json`（只读，永不被外部覆盖） |

### 3.2 遍历

1. 从根目录开始，**最多 2 层子目录**（根 = 0 层，`sub/` = 1 层，`sub/deep/` = 2 层；第 3 层起忽略）；
2. 跳过以 `.` 开头的目录（`.git`、`.cache` 等）与符号链接；
3. 只收扩展名为 `json` 的文件（**大小写不敏感**）；其它文件忽略；
4. 文件按**相对路径排序**（忽略大小写比较，完全相同时按原字符串），保证加载顺序可复现；
5. 超过 **200 个文件**只加载前 200 个并告警。

### 3.3 合并语义

- **内置在前，外部在后**，两者都是**追加**：外部语料**不能删除或替换**内置条目；
- 场景台词：同 scene 追加候选（随机池变大）；
- 预设问答：同 `id` 保留首次（内置优先，其次按文件加载顺序）；
- 外部目录内的多个文件之间：按 3.2 的顺序合并。

### 3.4 限制（超出即拒绝 / 跳过并告警）

| 限制 | 值 | 触发时行为 |
|---|---|---|
| 单文件大小 | 1 MiB | 跳过该文件 |
| 单文件条目数 | 5000 | 整包拒绝 |
| 目录内文件数 | 200 | 只加载前 200 |
| 单条文本长度 | 2000 字符 | 跳过该条 |
| 单题回答数 | 24 | 截断 + 告警 |

### 3.5 失败与可观测

- 任何一个文件解析失败**只影响自己**，其余照常加载（`CorpusLoadResult::filesFailed()` 计数）；
- 所有跳过原因进入 `CorpusLoadResult::warnings`，同时打到 `qWarning`（`[CorpusLoader]` / `[PetController]`）；
- 设置页「语料库」页展示：内置 / 外部文件数、台词数、问答数、告警数与首个告警；
- **绝不因语料问题崩溃**：最坏情况是「某组场景没有台词」（既有逻辑已支持静默降级）。

### 3.6 何时生效

- 启动：`PetWindow::applySettings` → `PetController::reloadCorpus()`（清空并重建台词表 + 题库）；
- 运行期：设置页「重新加载」、手动追加、导入成功后**立即**重建；
- 只有 `corpus_dir` / `corpus_external_enabled` **真的变化**时才重建，避免每次保存设置都重载。

---

## 4. 图形化输入界面（设置 →「语料库」页）

### 4.1 页面结构

| 区块 | 控件 | 行为 |
|---|---|---|
| 说明 | 只读文案 | 指向本文件；写明「追加、不覆盖」 |
| 外部语料库 | `启用外部语料库` 复选框 | 即时落库 + 立即重载；默认**关**（可预期优先） |
| | `目录` 输入框 + 「浏览…」+「默认目录」 | 留空 = `<数据目录>/corpus/`；改目录立即重载 |
| | 状态标签 | `内置：N 文件 / X 条台词 / Y 道问答；外部：…`，附告警统计与首个告警 |
| | 「重新加载」 | 重新扫描目录并重建语料 |
| 手动新增 | 台词：`场景 key` + `文本` + 「追加一条台词」 | 写入 `<目录>/custom-corpus.json`，保留已有条目 |
| | 问答：`问题` + `类别`（normal/choice/sensitive/weather）+ 3 个回答 + 「追加一道问答」 | id 自动生成 `q-custom-<毫秒时间戳>`；空回答自动跳过，至少 1 条 |
| 导入 | 「从 JSON 文件导入…」 | 先按同一规则校验；通过后复制到目录（同名加 `-1`/`-2`，**绝不覆盖**）；导入成功会自动勾选「启用」 |

### 4.2 交互与反馈

- 文件写入使用 `QSaveFile`（原子写）；
- 写入成功 → 状态行显示「已写入 custom-corpus.json（重新加载后生效）」并**立即触发重载**；
- 写入失败 / 校验失败 → 状态行显示具体原因，**不静默**；
- 已有 `custom-corpus.json` 若不是合法语料 → **拒绝覆盖**（提示用户先修或改名），避免吞掉用户数据；
- 所有新增条目**只写文件**，不改内存中的题库；内存重建统一走 `reloadCorpus()`。

### 4.3 明确不做（本阶段）

- 不做页面内的「条目列表编辑 / 删除 / 排序」——需要稳定的条目 id 与撤销语义，属独立项；
- 不做在线语料市场 / 下载 / 合并冲突 UI；
- 不做 `.txt` 旧格式的图形化导入（旧格式已迁移完成）；
- 不允许外部语料**覆盖内置**条目（要改内置请改 JSON 并重新构建）。

---

## 5. 示例：最小可用外部语料包

```json
{
  "format": "whalepet-corpus",
  "version": 1,
  "name": "我的第一包",
  "entries": [
    { "type": "line", "scene": "click.head", "text": "主人今天也很准时呢" },
    {
      "type": "dialogue",
      "id": "q-custom-tea",
      "category": "normal",
      "question": "今天喝什么茶？",
      "answers": {
        "0": ["乌龙！香气比较稳"],
        "1": ["随便，主人泡的都行"],
        "2": ["想喝甜的，加两块糖"]
      }
    }
  ]
}
```

---

## 6. 验收与门禁

| 门禁 | 覆盖 |
|---|---|
| `test_corpus` | 文件头校验、条目规则、目录遍历（层级 / 隐藏目录 / 排序 / 坏文件隔离）、重复 id、追加与导入语义 |
| `test_line_table` | 内置 JSON 的 126 题 / 390 答口径、每题三 slot、按题立绘池反向一致、状态机场景全覆盖 |
| `test_chat` / `test_kitten` / `test_tokencatch` | 场景 key 覆盖与规模阈值 |
| `test_docs_consistency` | README「126 题 / 390 条回答」与 JSON 实际计数一致 |
| `test_interaction` | 设置页页签顺序（含「语料库」页） |
