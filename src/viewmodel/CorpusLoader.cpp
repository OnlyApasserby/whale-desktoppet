#include "viewmodel/CorpusLoader.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonParseError>
#include <QSaveFile>

#include <algorithm>

namespace whalepet::viewmodel {

namespace {

constexpr int kMaxWarningsPerFile = 20;

const QStringList &allowedCategories()
{
    static const QStringList kCategories = { QStringLiteral("normal"), QStringLiteral("choice"),
                                             QStringLiteral("sensitive"),
                                             QStringLiteral("weather") };
    return kCategories;
}

// 单文件告警收集（带上限，避免坏文件刷屏）
struct WarningSink {
    CorpusFileReport *report = nullptr;
    int dropped = 0;

    void add(const QString &message)
    {
        if (report == nullptr) {
            return;
        }
        if (report->warnings.size() < kMaxWarningsPerFile) {
            report->warnings.append(message);
        } else {
            ++dropped;
        }
    }

    void flush()
    {
        if (report != nullptr && dropped > 0) {
            report->warnings.append(
                QStringLiteral("另有 %1 条同类告警被省略").arg(dropped));
        }
    }
};

bool questionExists(const CorpusLoadResult &out, const QString &id)
{
    for (const CorpusQuestion &question : out.questions) {
        if (question.id == id) {
            return true;
        }
    }
    return false;
}

bool validText(const QString &text)
{
    return !text.isEmpty() && text.size() <= CorpusLoader::kMaxTextLength;
}

// 解析一条 entries[i]；合法但无效的条目只跳过（文件整体仍算成功）
void parseEntry(const QString &pathLabel, const QJsonObject &entry, int index,
                CorpusLoadResult *out, CorpusFileReport *report, WarningSink *warnings)
{
    const QString type = entry.value(QStringLiteral("type")).toString();
    if (type == QLatin1String("line")) {
        const QString scene = entry.value(QStringLiteral("scene")).toString().trimmed();
        const QString text = entry.value(QStringLiteral("text")).toString().trimmed();
        if (scene.isEmpty() || !validText(text)) {
            warnings->add(QStringLiteral("第 %1 条 line 缺少 scene/text 或文本超长，已跳过").arg(index));
            return;
        }
        out->lines.append(CorpusLine{ scene, text });
        ++report->lines;
        return;
    }

    if (type == QLatin1String("dialogue")) {
        CorpusQuestion question;
        question.id = entry.value(QStringLiteral("id")).toString().trimmed();
        question.category = entry.value(QStringLiteral("category")).toString().trimmed();
        question.question = entry.value(QStringLiteral("question")).toString().trimmed();

        if (question.id.isEmpty() || !validText(question.question)) {
            warnings->add(QStringLiteral("第 %1 条 dialogue 缺少 id/question 或问题超长，已跳过").arg(index));
            return;
        }
        if (!allowedCategories().contains(question.category)) {
            warnings->add(QStringLiteral("第 %1 条 dialogue 的 category「%2」非法，已跳过")
                              .arg(index)
                              .arg(question.category));
            return;
        }
        if (questionExists(*out, question.id)) {
            warnings->add(QStringLiteral("重复的问答 id「%1」，保留首次").arg(question.id));
            return;
        }

        const QJsonObject answers = entry.value(QStringLiteral("answers")).toObject();
        int total = 0;
        for (auto it = answers.constBegin(); it != answers.constEnd(); ++it) {
            const QString slot = it.key().trimmed();
            if (slot.isEmpty() || !it.value().isArray()) {
                continue;
            }
            CorpusAnswer answer;
            answer.slot = slot;
            for (const QJsonValue &value : it.value().toArray()) {
                const QString text = value.toString().trimmed();
                if (!validText(text)) {
                    warnings->add(QStringLiteral("问答「%1」slot「%2」含空/超长回答，已跳过该条")
                                      .arg(question.id, slot));
                    continue;
                }
                answer.texts.append(text);
                ++total;
                if (total >= CorpusLoader::kMaxAnswersPerQuestion) {
                    break;
                }
            }
            if (!answer.texts.isEmpty()) {
                question.answers.append(answer);
            }
            if (total >= CorpusLoader::kMaxAnswersPerQuestion) {
                warnings->add(QStringLiteral("问答「%1」回答数超过上限 %2，已截断")
                                  .arg(question.id)
                                  .arg(CorpusLoader::kMaxAnswersPerQuestion));
                break;
            }
        }
        if (question.answers.isEmpty()) {
            warnings->add(QStringLiteral("第 %1 条 dialogue「%2」没有有效回答，已跳过")
                              .arg(index)
                              .arg(question.id));
            return;
        }

        out->questions.append(question);
        ++report->questions;
        report->answers += total;
        return;
    }

    warnings->add(QStringLiteral("第 %1 条 type「%2」未知，已跳过").arg(index).arg(type));
}

QString suffixOf(const QFileInfo &info)
{
    return info.suffix().toLower();
}

void collectJsonFiles(const QDir &dir, int depth, QVector<QFileInfo> *files)
{
    const QFileInfoList entries =
        dir.entryInfoList(QDir::Files | QDir::NoSymLinks | QDir::NoDotAndDotDot);
    for (const QFileInfo &info : entries) {
        if (suffixOf(info) == QLatin1String("json")) {
            files->append(info);
        }
    }
    if (depth >= CorpusLoader::kMaxDepth) {
        return;
    }
    const QFileInfoList subdirs =
        dir.entryInfoList(QDir::Dirs | QDir::NoSymLinks | QDir::NoDotAndDotDot);
    for (const QFileInfo &info : subdirs) {
        if (info.fileName().startsWith(QLatin1Char('.'))) {
            continue; // 隐藏目录不扫（.git / .cache 等）
        }
        collectJsonFiles(QDir(info.absoluteFilePath()), depth + 1, files);
    }
}

} // namespace

int CorpusLoadResult::answerCount() const
{
    int total = 0;
    for (const CorpusQuestion &question : questions) {
        for (const CorpusAnswer &answer : question.answers) {
            total += answer.texts.size();
        }
    }
    return total;
}

int CorpusLoadResult::filesOk() const
{
    int count = 0;
    for (const CorpusFileReport &file : files) {
        if (file.ok) {
            ++count;
        }
    }
    return count;
}

int CorpusLoadResult::filesFailed() const
{
    return files.size() - filesOk();
}

bool CorpusLoader::parseDocument(const QString &pathLabel, const QByteArray &data,
                                 CorpusLoadResult *out)
{
    if (out == nullptr) {
        return false;
    }

    CorpusFileReport report;
    report.path = pathLabel;

    if (data.size() > kMaxFileBytes) {
        report.warnings.append(QStringLiteral("文件超过 %1 字节，已拒绝").arg(kMaxFileBytes));
        out->files.append(report);
        out->warnings.append(QStringLiteral("%1: 文件过大").arg(pathLabel));
        return false;
    }

    QJsonParseError parseError;
    const QJsonDocument doc = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        report.warnings.append(QStringLiteral("JSON 解析失败：%1").arg(parseError.errorString()));
        out->files.append(report);
        out->warnings.append(QStringLiteral("%1: JSON 解析失败").arg(pathLabel));
        return false;
    }

    const QJsonObject root = doc.object();
    if (root.value(QStringLiteral("format")).toString() != formatId()) {
        report.warnings.append(QStringLiteral("format 不是 %1").arg(formatId()));
        out->files.append(report);
        out->warnings.append(QStringLiteral("%1: format 不匹配").arg(pathLabel));
        return false;
    }
    if (root.value(QStringLiteral("version")).toInt() != formatVersion) {
        report.warnings.append(QStringLiteral("version 不支持（期望 %1）").arg(formatVersion));
        out->files.append(report);
        out->warnings.append(QStringLiteral("%1: version 不支持").arg(pathLabel));
        return false;
    }
    if (!root.value(QStringLiteral("entries")).isArray()) {
        report.warnings.append(QStringLiteral("缺少 entries 数组"));
        out->files.append(report);
        out->warnings.append(QStringLiteral("%1: 缺少 entries").arg(pathLabel));
        return false;
    }

    const QJsonArray entries = root.value(QStringLiteral("entries")).toArray();
    if (entries.size() > kMaxEntriesPerFile) {
        report.warnings.append(
            QStringLiteral("条目数 %1 超过上限 %2，已拒绝整个文件").arg(entries.size()).arg(kMaxEntriesPerFile));
        out->files.append(report);
        out->warnings.append(QStringLiteral("%1: 条目数超限").arg(pathLabel));
        return false;
    }

    report.name = root.value(QStringLiteral("name")).toString();
    report.ok = true;

    WarningSink warnings{ &report };
    for (int i = 0; i < entries.size(); ++i) {
        if (!entries.at(i).isObject()) {
            warnings.add(QStringLiteral("第 %1 条不是对象，已跳过").arg(i));
            continue;
        }
        parseEntry(pathLabel, entries.at(i).toObject(), i, out, &report, &warnings);
    }
    warnings.flush();

    for (const QString &warning : report.warnings) {
        out->warnings.append(QStringLiteral("%1: %2").arg(pathLabel, warning));
    }
    out->files.append(report);
    return true;
}

CorpusLoadResult CorpusLoader::loadBuiltin()
{
    CorpusLoadResult result;
    const char *const files[] = { ":/corpus/builtin-lines.json",
                                  ":/corpus/builtin-dialogue.json" };
    for (const char *path : files) {
        QFile file(QString::fromLatin1(path));
        if (!file.open(QIODevice::ReadOnly)) {
            result.warnings.append(QStringLiteral("%1: 内置语料缺失").arg(QString::fromLatin1(path)));
            qWarning() << "[CorpusLoader] 内置语料缺失:" << path;
            continue;
        }
        parseDocument(QString::fromLatin1(path), file.readAll(), &result);
    }
    return result;
}

CorpusLoadResult CorpusLoader::loadDirectory(const QString &directory)
{
    CorpusLoadResult result;
    if (directory.trimmed().isEmpty()) {
        return result;
    }

    const QDir root(directory);
    if (!root.exists()) {
        result.warnings.append(QStringLiteral("外部语料目录不存在：%1（忽略）").arg(directory));
        return result;
    }

    QVector<QFileInfo> files;
    collectJsonFiles(root, 0, &files);

    std::sort(files.begin(), files.end(), [&root](const QFileInfo &a, const QFileInfo &b) {
        const QString ra = root.relativeFilePath(a.absoluteFilePath());
        const QString rb = root.relativeFilePath(b.absoluteFilePath());
        const int ci = QString::compare(ra, rb, Qt::CaseInsensitive);
        return ci != 0 ? ci < 0 : ra < rb;
    });

    if (files.size() > kMaxFiles) {
        result.warnings.append(
            QStringLiteral("JSON 文件数 %1 超过上限 %2，只加载前 %2 个")
                .arg(files.size())
                .arg(kMaxFiles));
        files.resize(kMaxFiles);
    }

    for (const QFileInfo &info : files) {
        if (info.size() > kMaxFileBytes) {
            result.warnings.append(QStringLiteral("%1: 文件超过 1 MiB，已跳过")
                                       .arg(root.relativeFilePath(info.absoluteFilePath())));
            CorpusFileReport report;
            report.path = info.absoluteFilePath();
            result.files.append(report);
            continue;
        }
        QFile file(info.absoluteFilePath());
        if (!file.open(QIODevice::ReadOnly)) {
            result.warnings.append(QStringLiteral("%1: 无法读取").arg(info.fileName()));
            continue;
        }
        parseDocument(info.absoluteFilePath(), file.readAll(), &result);
    }
    return result;
}

bool CorpusLoader::appendEntry(const QString &directory, const QJsonObject &entry, QString *error)
{
    const auto fail = [error](const QString &message) {
        if (error != nullptr) {
            *error = message;
        }
        return false;
    };

    if (directory.trimmed().isEmpty()) {
        return fail(QStringLiteral("语料库目录为空"));
    }
    QDir dir(directory);
    if (!dir.exists() && !QDir().mkpath(directory)) {
        return fail(QStringLiteral("无法创建目录：%1").arg(directory));
    }

    const QString path = dir.filePath(customFileName());
    QJsonObject root;
    if (QFileInfo::exists(path)) {
        QFile existing(path);
        if (!existing.open(QIODevice::ReadOnly)) {
            return fail(QStringLiteral("无法读取已有文件：%1").arg(path));
        }
        QJsonParseError parseError;
        const QJsonDocument doc = QJsonDocument::fromJson(existing.readAll(), &parseError);
        if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
            return fail(QStringLiteral("已有 %1 不是合法 JSON，拒绝覆盖").arg(customFileName()));
        }
        root = doc.object();
        if (root.value(QStringLiteral("format")).toString() != formatId()
            || !root.value(QStringLiteral("entries")).isArray()) {
            return fail(QStringLiteral("已有 %1 不是 %2 格式，拒绝覆盖").arg(customFileName(), formatId()));
        }
    } else {
        root.insert(QStringLiteral("format"), formatId());
        root.insert(QStringLiteral("version"), formatVersion);
        root.insert(QStringLiteral("name"), QStringLiteral("custom"));
        root.insert(QStringLiteral("entries"), QJsonArray());
    }

    QJsonArray entries = root.value(QStringLiteral("entries")).toArray();
    if (entries.size() >= kMaxEntriesPerFile) {
        return fail(QStringLiteral("条目数已达上限 %1").arg(kMaxEntriesPerFile));
    }
    entries.append(entry);
    root.insert(QStringLiteral("entries"), entries);

    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly)) {
        return fail(QStringLiteral("无法写入：%1").arg(path));
    }
    file.write(QJsonDocument(root).toJson(QJsonDocument::Indented));
    if (!file.commit()) {
        return fail(QStringLiteral("写入失败：%1").arg(path));
    }
    return true;
}

bool CorpusLoader::importFile(const QString &directory, const QString &sourcePath,
                              QString *savedPath, QString *error)
{
    const auto fail = [error](const QString &message) {
        if (error != nullptr) {
            *error = message;
        }
        return false;
    };

    if (directory.trimmed().isEmpty()) {
        return fail(QStringLiteral("语料库目录为空"));
    }
    QFile source(sourcePath);
    if (!source.open(QIODevice::ReadOnly)) {
        return fail(QStringLiteral("无法读取源文件：%1").arg(sourcePath));
    }
    const QByteArray data = source.readAll();
    source.close();

    // 先按同一套规则校验：不合格的文件不落库（避免把坏文件塞进目录）
    CorpusLoadResult probe;
    if (!CorpusLoader::parseDocument(sourcePath, data, &probe)) {
        return fail(QStringLiteral("文件不是合法的 %1 语料").arg(formatId()));
    }

    QDir dir(directory);
    if (!dir.exists() && !QDir().mkpath(directory)) {
        return fail(QStringLiteral("无法创建目录：%1").arg(directory));
    }

    const QFileInfo sourceInfo(sourcePath);
    QString target = dir.filePath(sourceInfo.fileName());
    int suffix = 1;
    while (QFileInfo::exists(target)) {
        target = dir.filePath(QStringLiteral("%1-%2.%3")
                                  .arg(sourceInfo.completeBaseName())
                                  .arg(suffix++)
                                  .arg(sourceInfo.suffix()));
        if (suffix > 999) {
            return fail(QStringLiteral("同名文件过多，放弃导入"));
        }
    }

    QSaveFile out(target);
    if (!out.open(QIODevice::WriteOnly)) {
        return fail(QStringLiteral("无法写入：%1").arg(target));
    }
    out.write(data);
    if (!out.commit()) {
        return fail(QStringLiteral("写入失败：%1").arg(target));
    }
    if (savedPath != nullptr) {
        *savedPath = target;
    }
    return true;
}

} // namespace whalepet::viewmodel
