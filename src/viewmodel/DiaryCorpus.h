#pragma once

// 鲸鱼娘的日记本语料（内置 qrc：:/corpus/builtin-diary.json）。
//
// 格式沿用 whalepet-corpus 文件头，条目类型为 "diary"：
//   {
//     "format": "whalepet-corpus", "version": 1, "name": "builtin-diary",
//     "entries": [
//       { "type": "diary", "id": "diary-001",
//         "ops": [
//           {"op":"text","text":"今天主人又..."},
//           {"op":"text","text":"其实有点担心他"},
//           {"op":"pause","ms":1100},
//           {"op":"text","text":"（划掉）"},
//           {"op":"text","text":"才没有呢。"}
//         ] }
//     ]
//   }
//
// 与普通语料分开存放/加载：日记是「输入剧本」，不是气泡台词。

#include "core/DiaryScript.h"

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

namespace whalepet::viewmodel {

struct DiaryCorpus {
    QVector<core::DiaryEntry> entries;
    QStringList warnings;

    bool isEmpty() const { return entries.isEmpty(); }
    int count() const { return entries.size(); }
};

class DiaryCorpusLoader {
public:
    static constexpr int kFormatVersion = 1;
    static constexpr qint64 kMaxFileBytes = 512 * 1024;

    // 解析一份文档；成功返回 true（可能带 warnings）。
    static bool parseDocument(const QByteArray &data, DiaryCorpus *out, QString *errorOut = nullptr);

    // 读取文件（磁盘或 qrc 路径）。
    static bool loadFile(const QString &path, DiaryCorpus *out, QString *errorOut = nullptr);

    // 读取内置日记语料（:/corpus/builtin-diary.json）。
    static DiaryCorpus loadBundled(QString *errorOut = nullptr);

    static QString bundledPath() { return QStringLiteral(":/corpus/builtin-diary.json"); }
};

} // namespace whalepet::viewmodel
