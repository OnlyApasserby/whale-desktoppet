#pragma once

// 语音扩展包加载器（docs/VOICE.md §3）。
//
// 职责：读 `<dir>/manifest.json` → 内存索引 `QHash<key, VoiceItem>`。
// **manifest.json 是唯一真源**：不落库、不缓存副本，换包即重新 parse，
// 因此不存在「库与包不一致」的失效态（owner 2026-11-14 选定方案 B）。
//
// 容错口径（VOICE.md §6.1）：目录缺失 / JSON 损坏 / 版本不识别 / 条目非法
// 一律降级为「空包 + 原因」，**不抛异常、不阻断气泡**。

#include <QHash>
#include <QString>

namespace whalepet::viewmodel {

struct VoiceItem {
    QString file;    // 绝对路径
    double durSec = 0.0;
};

class VoicePackLoader {
public:
    void clear();

    // 返回是否装载成功（false 时 error() 给出原因，旧内容已被清空）。
    bool load(const QString &dir);

    bool valid() const { return m_valid; }
    int count() const { return m_items.size(); }
    const QString &error() const { return m_error; }
    const QString &dir() const { return m_dir; }
    const QString &voiceName() const { return m_voice; }
    const QString &fingerprint() const { return m_corpusHash; }

    // 命中返回 true 并写出条目；文件已不存在时返回 false（并计入 missing）。
    bool lookup(const QString &key, VoiceItem *out);

    int hits() const { return m_hits; }
    int misses() const { return m_misses; }
    int missingFiles() const { return m_missingFiles; }

private:
    QHash<QString, VoiceItem> m_items;
    QString m_dir;
    QString m_error;
    QString m_voice;
    QString m_corpusHash;
    bool m_valid = false;
    int m_hits = 0;
    int m_misses = 0;
    int m_missingFiles = 0;
};

} // namespace whalepet::viewmodel
