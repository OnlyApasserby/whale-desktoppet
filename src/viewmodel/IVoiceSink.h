#pragma once

// 语音输出抽象（docs/VOICE.md §4.1）。
//
// viewmodel 层只依赖本接口，**不**依赖 Qt6::Multimedia；真实实现是
// view::AudioService（QMediaPlayer 池）。测试注入替身，避免在无声卡 /
// offscreen 环境下初始化多媒体后端。

#include <QString>

namespace whalepet::viewmodel {

class IVoiceSink {
public:
    virtual ~IVoiceSink() = default;

    // 后端可用（音频设备打开成功等）；不可用时调用方应静默降级。
    virtual bool ready() const = 0;

    // 播放指定文件；volumePercent 为 0–100（已做感知线性化）。
    // 约定：新语音**抢占**旧语音（桌宠同时只说一句话）。
    virtual void play(const QString &filePath, int volumePercent) = 0;

    // 停止当前播放（无播放时为空操作）。
    virtual void stop() = 0;
};

} // namespace whalepet::viewmodel
