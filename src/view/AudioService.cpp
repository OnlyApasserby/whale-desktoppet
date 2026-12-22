#include "view/AudioService.h"

#include <QAudioDevice>
#include <QAudioOutput>
#include <QDebug>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QUrl>

namespace whalepet {

namespace {
constexpr int kSlotCount = 3; // 轮转槽位（VOICE.md §4.2）
}

AudioService::AudioService(QObject *parent)
    : QObject(parent)
{
    m_slots.reserve(kSlotCount);
}

AudioService::~AudioService()
{
    releaseSlots();
}

void AudioService::releaseSlots()
{
    for (const Slot &slot : m_slots) {
        if (slot.player != nullptr) {
            slot.player->stop();
            slot.player->deleteLater();
        }
        if (slot.output != nullptr) {
            slot.output->deleteLater();
        }
    }
    m_slots.clear();
    m_ready = false;
}

void AudioService::ensureInitialized()
{
    if (m_initialized) {
        return;
    }
    m_initialized = true;

    // 无音频输出设备（CI / 静音环境）：整体降级为静音，不崩溃、不阻断
    if (QMediaDevices::defaultAudioOutput().isNull()) {
        qWarning() << "[AudioService] 未检测到音频输出设备，语音播报降级为静音";
        return;
    }

    for (int i = 0; i < kSlotCount; ++i) {
        Slot slot;
        slot.player = new QMediaPlayer(this);
        slot.output = new QAudioOutput(this);
        slot.player->setAudioOutput(slot.output);
        connect(slot.player, &QMediaPlayer::errorOccurred, this,
                [this](QMediaPlayer::Error, const QString &message) {
                    ++m_failCount;
                    qWarning() << "[AudioService] 播放失败:" << message;
                });
        m_slots.append(slot);
    }
    m_ready = true;
}

void AudioService::play(const QString &filePath, int volumePercent)
{
    if (filePath.isEmpty()) {
        return;
    }
    ensureInitialized();
    if (!m_ready || m_slots.isEmpty()) {
        return;
    }

    const int index = m_next % m_slots.size();
    m_next = (m_next + 1) % m_slots.size();

    // 抢占：其它槽位一律停止，保证「同时只说一句话」
    for (int i = 0; i < m_slots.size(); ++i) {
        if (i != index && m_slots[i].player->playbackState() != QMediaPlayer::StoppedState) {
            m_slots[i].player->stop();
        }
    }

    Slot &slot = m_slots[index];
    const QUrl url = QUrl::fromLocalFile(filePath);
    if (slot.player->source() != url) {
        slot.player->setSource(url);
    } else {
        slot.player->setPosition(0); // 同一句重复播报：回到开头
    }
    slot.output->setVolume(qBound(0, volumePercent, 100) / 100.0);
    slot.player->play();
    ++m_playCount;
}

void AudioService::stop()
{
    for (const Slot &slot : m_slots) {
        if (slot.player != nullptr) {
            slot.player->stop();
        }
    }
}

} // namespace whalepet
