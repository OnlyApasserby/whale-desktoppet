#include "viewmodel/AudioRules.h"

#include <QtGlobal>

namespace whalepet::viewmodel {

bool isClickScene(const QString &lineKey)
{
    return lineKey.startsWith(QLatin1String("click."));
}

int perceptualVolume(int percent)
{
    const int p = qBound(0, percent, 100);
    // 四舍五入的平方映射：0→0 / 50→25 / 70→49 / 100→100
    return (p * p + 50) / 100;
}

VoiceDecision decideVoice(const QString &lineKey, std::int64_t gapMs, int debounceMs)
{
    if (!isClickScene(lineKey)) {
        return VoiceDecision::PlayNow; // 非点击：不参与去抖
    }
    if (debounceMs <= 0) {
        return VoiceDecision::PlayNow; // 去抖关闭
    }
    return gapMs >= static_cast<std::int64_t>(debounceMs) ? VoiceDecision::PlayNow
                                                          : VoiceDecision::Defer;
}

} // namespace whalepet::viewmodel
