#include "viewmodel/VoicePackLoader.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>

namespace whalepet::viewmodel {

namespace {
constexpr int kKeyLength = 40; // sha1 hex
}

void VoicePackLoader::clear()
{
    m_items.clear();
    m_dir.clear();
    m_error.clear();
    m_voice.clear();
    m_corpusHash.clear();
    m_valid = false;
    m_hits = 0;
    m_misses = 0;
    m_missingFiles = 0;
}

bool VoicePackLoader::load(const QString &dir)
{
    clear();
    m_dir = dir;

    if (dir.trimmed().isEmpty()) {
        m_error = QStringLiteral("未配置语音包目录");
        return false;
    }
    const QDir root(dir);
    if (!root.exists()) {
        m_error = QStringLiteral("目录不存在");
        return false;
    }
    QFile file(root.filePath(QStringLiteral("manifest.json")));
    if (!file.open(QIODevice::ReadOnly)) {
        m_error = QStringLiteral("无法打开 manifest.json");
        return false;
    }
    QJsonParseError parseError{};
    const QJsonDocument doc = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !doc.isObject()) {
        m_error = QStringLiteral("manifest.json 解析失败");
        return false;
    }
    const QJsonObject rootObj = doc.object();
    if (rootObj.value(QStringLiteral("format")).toString() != QLatin1String("whalepet-voice")) {
        m_error = QStringLiteral("manifest.format 不是 whalepet-voice");
        return false;
    }
    if (rootObj.value(QStringLiteral("version")).toInt() != 1) {
        m_error = QStringLiteral("manifest.version 不受支持");
        return false;
    }

    m_voice = rootObj.value(QStringLiteral("voice")).toString();
    m_corpusHash = rootObj.value(QStringLiteral("corpusHash")).toString();

    const QDir audioDir(root.filePath(QStringLiteral("audio")));
    const QJsonObject items = rootObj.value(QStringLiteral("items")).toObject();
    m_items.reserve(items.size());
    for (auto it = items.constBegin(); it != items.constEnd(); ++it) {
        const QJsonObject rec = it.value().toObject();
        const QString fileName = rec.value(QStringLiteral("file")).toString();
        if (it.key().size() != kKeyLength || fileName.isEmpty()) {
            continue; // 条目级跳过（VOICE.md §6.1）
        }
        VoiceItem item;
        item.file = audioDir.filePath(fileName);
        item.durSec = rec.value(QStringLiteral("dur")).toDouble();
        m_items.insert(it.key(), item);
    }

    m_valid = true;
    return true;
}

bool VoicePackLoader::lookup(const QString &key, VoiceItem *out)
{
    const auto it = m_items.constFind(key);
    if (it == m_items.constEnd()) {
        ++m_misses;
        return false;
    }
    if (!QFileInfo::exists(it->file)) {
        ++m_missingFiles;
        ++m_misses;
        return false;
    }
    ++m_hits;
    if (out != nullptr) {
        *out = *it;
    }
    return true;
}

} // namespace whalepet::viewmodel
