#pragma once

// EX10：语料库加载器（内置 + 外部目录），docs/CORPUS.md 为唯一口径。
//
// 数据格式（单个 .json 文件）：
//   {
//     "format": "whalepet-corpus",
//     "version": 1,
//     "name": "显示名（可选）",
//     "entries": [
//       { "type": "line", "scene": "click.head", "text": "..." },
//       { "type": "dialogue", "id": "q-custom", "category": "normal",
//         "question": "...", "answers": { "0": ["..."], "1": ["..."], "2": ["..."] } }
//     ]
//   }
//
// 目录规则（loadDirectory）：
//   * 根目录 + 最多 2 层子目录；跳过以 '.' 开头的目录与符号链接；
//   * 只收 `*.json`（扩展名大小写不敏感），按相对路径排序（忽略大小写，再按原序）；
//   * 单文件 ≤ 1 MiB、≤ 200 个文件、单文件 ≤ 5000 条条目；
//   * 单个文件失败只记录 warning 并跳过，不影响其它文件（永不崩溃）；
//   * 外部语料是**追加**：不能删除内置台词；重复的问答 id 保留首次。
//
// 边界：本类只做「读 / 校验 / 结构化」，不直接改 LineTable / DialogueService，
// 由调用方（PosePresenter / DialogueService / PetWindow）应用，便于单测。

#include <QByteArray>
#include <QJsonObject>
#include <QString>
#include <QStringList>
#include <QVector>

namespace whalepet::viewmodel {

// 一条场景台词（等价于旧 `scene|text` 行）
struct CorpusLine {
    QString scene;
    QString text;
};

// 一道预设问答；answers 为 slot → 多条候选（普通题 slot = 0/1/2，天气题 = 天气 id）
struct CorpusAnswer {
    QString slot;
    QStringList texts;
};

struct CorpusQuestion {
    QString id;
    QString category; // normal / choice / sensitive / weather
    QString question;
    QVector<CorpusAnswer> answers;
};

// 单个文件的加载结果（供设置页展示）
struct CorpusFileReport {
    QString path;   // 绝对路径 / qrc 路径（展示用）
    QString name;   // JSON 里的 name（可为空）
    int lines = 0;
    int questions = 0;
    int answers = 0;
    bool ok = false;
    QStringList warnings;
};

// 一次加载（内置或某个目录）的聚合结果
struct CorpusLoadResult {
    QVector<CorpusLine> lines;
    QVector<CorpusQuestion> questions;
    QVector<CorpusFileReport> files;
    QStringList warnings;

    int lineCount() const { return lines.size(); }
    int questionCount() const { return questions.size(); }
    int answerCount() const;
    int filesOk() const;
    int filesFailed() const;
};

class CorpusLoader {
public:
    // ---- 硬限制（超出即拒绝 / 截断并告警，不崩溃）----
    static constexpr int kMaxFiles = 200;
    static constexpr int kMaxDepth = 2;         // 根目录为 0 层
    static constexpr int kMaxEntriesPerFile = 5000;
    static constexpr int kMaxTextLength = 2000; // 单条文本字符数
    static constexpr int kMaxAnswersPerQuestion = 24;
    static constexpr qint64 kMaxFileBytes = 1024 * 1024; // 1 MiB

    // 内置语料（qrc：:/corpus/builtin-lines.json + :/corpus/builtin-dialogue.json）
    static CorpusLoadResult loadBuiltin();

    // 外部目录（不存在 = 空结果 + 一条 info 级 warning，不是错误）
    static CorpusLoadResult loadDirectory(const QString &directory);

    // 解析一份文档；结果合并进 out。成功（格式与结构合法）返回 true。
    static bool parseDocument(const QString &pathLabel, const QByteArray &data,
                              CorpusLoadResult *out);

    // 图形化输入：把一条条目追加到 <directory>/custom-corpus.json。
    // 目录不存在则创建；已有文件解析失败 → 拒绝覆盖并回填 error。
    static bool appendEntry(const QString &directory, const QJsonObject &entry, QString *error);

    // 图形化输入：把外部 .json 复制进目录（同名则加序号，绝不覆盖）。
    static bool importFile(const QString &directory, const QString &sourcePath, QString *savedPath,
                           QString *error);

    static QString customFileName() { return QStringLiteral("custom-corpus.json"); }
    static QString formatId() { return QStringLiteral("whalepet-corpus"); }
    static constexpr int formatVersion = 1;
};

} // namespace whalepet::viewmodel
