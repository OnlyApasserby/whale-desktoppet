#pragma once

// AudioService：语音播报的**唯一**音频出口（docs/VOICE.md §4.2）。
//
// 实现 viewmodel::IVoiceSink：
//   - QMediaPlayer + QAudioOutput **3 实例轮转**（首次 setSource 在
//     Media Foundation 后端有 100~300ms 延迟，轮转可显著降低重复播放的起播延迟）；
//   - 新语音**抢占**旧语音（桌宠同时只说一句话），不混音；
//   - **懒初始化**：首次播放才探测音频设备，避免在无声卡 / CI 环境初始化后端；
//   - 播放失败只记日志与计数，绝不弹窗、绝不阻断气泡。

#include "viewmodel/IVoiceSink.h"

#include <QObject>
#include <QString>
#include <QVector>

class QAudioOutput;
class QMediaPlayer;

namespace whalepet {

class AudioService : public QObject, public viewmodel::IVoiceSink {
    Q_OBJECT
public:
    explicit AudioService(QObject *parent = nullptr);
    ~AudioService() override;

    // 未初始化时**乐观返回 true**（P-126）：ready() 是播报链路的前置判断，若这里返回
    // false，play() 永远不会被调用 → ensureInitialized() 永不执行 → m_ready 恒为 false，
    // 形成「ready 等 play、play 等 ready」的死锁，表现为「配好语音包也一声不响」。
    // 真实可用性在首次 play() 内探测；探测失败后 m_ready=false，此后如实返回 false。
    bool ready() const override { return !m_initialized || m_ready; }
    void play(const QString &filePath, int volumePercent) override;
    void stop() override;

    // 诊断计数（日志 / 状态面板 / 单测观察点）
    int playCount() const { return m_playCount; }
    int failCount() const { return m_failCount; }
    int slotCount() const { return m_slots.size(); }

private:
    struct Slot {
        QMediaPlayer *player = nullptr;
        QAudioOutput *output = nullptr;
    };

    void ensureInitialized();
    void releaseSlots();

    QVector<Slot> m_slots;
    int m_next = 0;
    bool m_initialized = false;
    bool m_ready = false;
    int m_playCount = 0;
    int m_failCount = 0;
};

} // namespace whalepet
