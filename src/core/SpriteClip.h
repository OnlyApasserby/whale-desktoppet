#pragma once

// 雪碧图逐帧动画的纯逻辑（零 Qt，可脱界面单测）—— docs/ROOM.md §4。
//
// 只做一件事：给定「每帧时长表 + 已播放毫秒」，算出当前应显示第几帧。
// 帧时长表来自素材 manifest.json（durations_ms）；界面层只负责按帧索引从图集裁格子。
//
// 约定：
//   * 循环播放（lastFrame 停留时长同样计入周期）；
//   * 任一时长 <= 0 视为 100ms（容错，不抛异常、不永久卡帧）；
//   * frameCount <= 0 返回 0（调用方据此跳过绘制）。

namespace whalepet::core {

inline int spriteFrameAt(const int *durationsMs, int frameCount, long long elapsedMs)
{
    if (durationsMs == nullptr || frameCount <= 0) {
        return 0;
    }
    if (elapsedMs < 0) {
        elapsedMs = 0;
    }

    long long total = 0;
    for (int i = 0; i < frameCount; ++i) {
        total += (durationsMs[i] > 0) ? durationsMs[i] : 100;
    }
    if (total <= 0) {
        return 0;
    }

    const long long t = elapsedMs % total;
    long long acc = 0;
    for (int i = 0; i < frameCount; ++i) {
        acc += (durationsMs[i] > 0) ? durationsMs[i] : 100;
        if (t < acc) {
            return i;
        }
    }
    return frameCount - 1;
}

// 一个动画片段：在图集某一行内连续 frameCount 帧（列 = firstFrame + i）
struct SpriteClip {
    int row = 0;               // 图集行（状态）
    int firstFrame = 0;        // 起始列
    int frameCount = 0;        // 帧数
    const int *durationsMs = nullptr; // 每帧时长；nullptr 时按 100ms/帧
};

// 片段内的帧列号；durationsMs 为空时退化为等时长
inline int spriteClipColumn(const SpriteClip &clip, long long elapsedMs)
{
    if (clip.frameCount <= 0) {
        return clip.firstFrame;
    }
    if (clip.durationsMs == nullptr) {
        const long long step = 100;
        const long long total = step * clip.frameCount;
        const long long t = (elapsedMs < 0 ? 0 : elapsedMs % total);
        return clip.firstFrame + static_cast<int>(t / step);
    }
    return clip.firstFrame + spriteFrameAt(clip.durationsMs, clip.frameCount, elapsedMs);
}

} // namespace whalepet::core
