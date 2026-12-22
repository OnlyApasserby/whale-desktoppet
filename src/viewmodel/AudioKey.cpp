#include "viewmodel/AudioKey.h"

#include <QCryptographicHash>

namespace whalepet::viewmodel {

QString voiceKey(const QString &text)
{
    // 归一化只做两件事：Unicode NFC + 去首尾空白。
    // 刻意**不**折叠内部空白、**不**去 emoji —— 见 docs/VOICE.md §2.2。
    const QString normalized = text.normalized(QString::NormalizationForm_C).trimmed();
    const QByteArray digest =
        QCryptographicHash::hash(normalized.toUtf8(), QCryptographicHash::Sha1);
    return QString::fromLatin1(digest.toHex());
}

} // namespace whalepet::viewmodel
