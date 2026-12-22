#include "viewmodel/DiaryCorpus.h"

#include "view/AssetsResource.h"

#include <QDebug>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>

namespace whalepet::viewmodel {

namespace {

bool parseInt(const QJsonValue &value, int *out)
{
    if (!value.isDouble()) {
        return false;
    }
    const double raw = value.toDouble();
    if (raw < 0.0 || raw > 30000.0 || raw != static_cast<double>(static_cast<int>(raw))) {
        return false;
    }
    *out = static_cast<int>(raw);
    return true;
}

} // namespace

bool DiaryCorpusLoader::parseDocument(const QByteArray &data, DiaryCorpus *out, QString *errorOut)
{
    const auto fail = [errorOut](const QString &message) {
        if (errorOut != nullptr) {
            *errorOut = message;
        }
        return false;
    };
    if (out == nullptr) {
        return fail(QStringLiteral("输出为空"));
    }
    if (data.size() > kMaxFileBytes) {
        return fail(QStringLiteral("日记语料文件超过 512 KiB 上限"));
    }
    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return fail(QStringLiteral("日记语料不是合法 JSON 对象：%1").arg(parseError.errorString()));
    }
    const QJsonObject root = document.object();
    if (root.value(QStringLiteral("format")).toString() != QStringLiteral("whalepet-corpus")) {
        return fail(QStringLiteral("日记语料 format 必须为 whalepet-corpus"));
    }
    if (root.value(QStringLiteral("version")).toInt() != kFormatVersion) {
        return fail(QStringLiteral("日记语料 version 必须为 1"));
    }
    if (!root.value(QStringLiteral("entries")).isArray()) {
        return fail(QStringLiteral("日记语料缺少 entries 数组"));
    }

    DiaryCorpus result;
    QSet<QString> seenIds;
    const QJsonArray entries = root.value(QStringLiteral("entries")).toArray();
    for (int i = 0; i < entries.size(); ++i) {
        const QJsonObject item = entries.at(i).toObject();
        if (item.value(QStringLiteral("type")).toString() != QStringLiteral("diary")) {
            continue; // 忽略非 diary 条目（向前兼容）
        }
        const QString id = item.value(QStringLiteral("id")).toString().trimmed();
        if (id.isEmpty()) {
            result.warnings << QStringLiteral("第 %1 条 diary 缺少 id，已跳过").arg(i + 1);
            continue;
        }
        if (seenIds.contains(id)) {
            result.warnings << QStringLiteral("diary id 重复，已跳过：%1").arg(id);
            continue;
        }
        const QJsonValue opsValue = item.value(QStringLiteral("ops"));
        if (!opsValue.isArray()) {
            result.warnings << QStringLiteral("diary %1 缺少 ops 数组，已跳过").arg(id);
            continue;
        }

        core::DiaryEntry entry;
        entry.id = id.toStdString();
        bool entryOk = true;
        const QJsonArray ops = opsValue.toArray();
        for (const QJsonValue &value : ops) {
            const QJsonObject opObject = value.toObject();
            const QString kind = opObject.value(QStringLiteral("op")).toString().trimmed().toLower();
            core::DiaryOp op;
            if (kind == QStringLiteral("text")) {
                const QString text = opObject.value(QStringLiteral("text")).toString();
                if (text.isEmpty()) {
                    entryOk = false;
                    result.warnings << QStringLiteral("diary %1 的 text 为空，已跳过").arg(id);
                    break;
                }
                op.kind = core::DiaryOpKind::Text;
                op.text = text.toStdString();
            } else if (kind == QStringLiteral("pause")) {
                int ms = 0;
                if (!parseInt(opObject.value(QStringLiteral("ms")), &ms) || ms > 30000) {
                    entryOk = false;
                    result.warnings << QStringLiteral("diary %1 的 pause.ms 非法，已跳过").arg(id);
                    break;
                }
                op.kind = core::DiaryOpKind::Pause;
                op.value = ms;
            } else if (kind == QStringLiteral("backspace")) {
                int count = 0;
                if (!parseInt(opObject.value(QStringLiteral("count")), &count) || count < 1
                    || count > 1000) {
                    entryOk = false;
                    result.warnings << QStringLiteral("diary %1 的 backspace.count 非法，已跳过").arg(id);
                    break;
                }
                op.kind = core::DiaryOpKind::Backspace;
                op.value = count;
            } else if (kind == QStringLiteral("enter")) {
                op.kind = core::DiaryOpKind::Enter;
            } else if (kind == QStringLiteral("save")) {
                op.kind = core::DiaryOpKind::Save;
            } else {
                entryOk = false;
                result.warnings << QStringLiteral("diary %1 含未知操作 %2，已跳过").arg(id, kind);
                break;
            }
            entry.ops.push_back(std::move(op));
        }
        if (!entryOk) {
            continue;
        }
        std::string error;
        if (!core::validateDiaryOps(entry.ops, &error)) {
            result.warnings << QStringLiteral("diary %1 校验失败：%2")
                                   .arg(id, QString::fromStdString(error));
            continue;
        }
        seenIds.insert(id);
        result.entries.append(std::move(entry));
    }
    if (result.entries.isEmpty()) {
        return fail(QStringLiteral("日记语料中没有任何有效 diary 条目"));
    }
    if (out != nullptr) {
        *out = result;
    }
    if (errorOut != nullptr) {
        errorOut->clear();
    }
    return true;
}

bool DiaryCorpusLoader::loadFile(const QString &path, DiaryCorpus *out, QString *errorOut)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        if (errorOut != nullptr) {
            *errorOut = QStringLiteral("无法读取日记语料：%1（%2）").arg(path, file.errorString());
        }
        return false;
    }
    const QByteArray data = file.readAll();
    if (data.isEmpty()) {
        if (errorOut != nullptr) {
            *errorOut = QStringLiteral("日记语料为空：%1").arg(path);
        }
        return false;
    }
    return parseDocument(data, out, errorOut);
}

DiaryCorpus DiaryCorpusLoader::loadBundled(QString *errorOut)
{
    whalepetInitAssetsResource();
    DiaryCorpus corpus;
    QString error;
    if (!loadFile(bundledPath(), &corpus, &error)) {
        qWarning() << "[DiaryCorpus] 内置日记语料不可用:" << error;
        if (errorOut != nullptr) {
            *errorOut = error;
        }
        return DiaryCorpus{};
    }
    return corpus;
}

} // namespace whalepet::viewmodel
