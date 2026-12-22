#pragma once

// 语音播报规则（纯函数，零 GUI / 零音频依赖）—— docs/VOICE.md §4.3、§4.5。
//
// 需求（owner 2026-11-14）：
//   「在快速点击触发多条文字轮播时，仅播报最后呈现的一条对应语音；
//     点击间隔小于 0.5s 的文字输出不播报语音。」
// 去抖**只覆盖点击**（`click.*`）；问候 / 提醒 / 成就 / 小游戏一律立即播报。

#include <QString>

#include <cstdint>

namespace whalepet::viewmodel {

// 点击类台词：lineKey 以 "click." 开头（click.head / click.tail / click.triple / click.double …）
bool isClickScene(const QString &lineKey);

// 0–100 → 感知线性化后的 0–100（平方曲线；线性滑块听感不自然）。
// 调用方再按 /100.0 交给 QAudioOutput::setVolume。
int perceptualVolume(int percent);

// 单次台词输出的播报决策。
enum class VoiceDecision {
    PlayNow, // 立即播报（并抢占正在播放的）
    Defer,   // 连击中的中间条目：不播，只把「最后一条」挂起
};

// gapMs       距上一次点击类台词输出的毫秒数；首次输出传入一个很大的值
// debounceMs  去抖阈值；<= 0 表示关闭去抖（退化为每条都播）
VoiceDecision decideVoice(const QString &lineKey, std::int64_t gapMs, int debounceMs);

} // namespace whalepet::viewmodel
