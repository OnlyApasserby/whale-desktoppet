#pragma once

// PosePresenter：把状态机的**语义结果**翻译成 Qt 表现（docs/ARCHITECTURE.md §3）。
//
// 职责边界：
//   - 只消费 core::PoseResult（pose / lineKey / fx / ttlMs / 序号），不感知状态机内部；
//   - 不决定「什么时候切」——那是 controller 的事；
//   - 台词文本来自语料库（assets/corpus/builtin-lines.json → core::LineTable），不硬编码。
//
// EX14 语音播报（docs/VOICE.md §4.3 / §4.5）：
//   - 台词文本确定的**那一刻**即查表起播（不等流式打完：bubble_stream_ms=40ms/字，
//     23 字台词要 0.9s，等打完会出现「话都说完了才出声」）；
//   - `click.*` 台词参与去抖：间隔 < voice_click_debounce_ms 时**只播最后一条**；
//   - 其余场景（问候 / 提醒 / 成就 / 小游戏）一律立即播报。

#include "core/LineTable.h"
#include "core/PetTypes.h"
#include "viewmodel/CorpusLoader.h"

#include <QObject>
#include <QString>

#include <cstddef>
#include <cstdint>

class QTimer;

namespace whalepet {

namespace viewmodel {
class IVoiceSink;
class VoicePackLoader;
} // namespace viewmodel

class PoseView;
class SpeechBubble;

class PosePresenter : public QObject {
    Q_OBJECT
public:
    // 目标对象由 PetWindow 持有，Presenter 不接管所有权
    PosePresenter(PoseView *view, SpeechBubble *bubble, QObject *parent = nullptr);
    ~PosePresenter() override;

    void setLineTable(core::LineTable *table) { m_lines = table; }
    void setRandom(core::IRandom *rng) { m_rng = rng; } // 可与状态机共用同一随机源

    // 语义结果 → 立绘 / 特效 / 气泡 / 语音
    void present(const core::PoseResult &result);

    void hideBubble();

    // ---- EX14 语音播报（依赖注入，Presenter 不感知音频实现）----
    void setVoiceSink(viewmodel::IVoiceSink *sink) { m_voice = sink; }
    void setVoicePack(viewmodel::VoicePackLoader *pack) { m_voicePack = pack; }
    void setVoiceEnabled(bool enabled) { m_voiceEnabled = enabled; }
    void setVoiceVolume(int percent) { m_voiceVolume = percent; }
    void setVoiceClickDebounceMs(int ms);
    void setVoiceNightQuiet(bool quiet) { m_voiceNightQuiet = quiet; }

    // 诊断（单测 / 状态面板观察点）
    const QString &lastVoiceKey() const { return m_lastVoiceKey; }

    // 加载内置台词资源（qrc JSON）；缺失时降级为空表并告警（不静默）
    static std::size_t loadBundledLines(core::LineTable &table);

    // EX10：把外部语料里的场景台词追加进台词表（问答由 DialogueService 负责）
    static std::size_t applyExternalLines(core::LineTable &table,
                                          const viewmodel::CorpusLoadResult &corpus);

private:
    bool voiceUsable() const;
    void maybeSpeak(const QString &lineKey, const QString &text);
    void speakNow(const QString &lineKey, const QString &text);
    void flushPendingVoice();

    PoseView *m_view = nullptr;
    SpeechBubble *m_bubble = nullptr;
    core::LineTable *m_lines = nullptr;
    core::IRandom *m_rng = nullptr;

    // 表现批次去重（docs/ROADMAP-P2.md 增补 §0）：
    // controller 每 tick 都会重推同一个缓存结果，只有序号变化才代表「新的一次表现」。
    // 没有这层去重时，一次三连击会按 tick 连播约 10 次粒子、一句台词会被每 200ms 换掉。
    std::uint32_t m_lastFxSerial = 0;
    std::uint32_t m_lastLineSerial = 0;

    // ---- EX14 语音 ----
    viewmodel::IVoiceSink *m_voice = nullptr;
    viewmodel::VoicePackLoader *m_voicePack = nullptr;
    QTimer *m_voiceDebounce = nullptr; // 连击去抖（单次），到期播最后一条
    QString m_pendingText;             // 连击中挂起的「最后一条」
    QString m_pendingLineKey;
    QString m_lastVoiceKey;            // 最近一次实际播报的键（诊断）
    std::int64_t m_lastClickMs = -1;   // 上一次 click.* 台词时刻；<0 表示尚未发生
    int m_voiceVolume = 70;
    int m_clickDebounceMs = 500;
    bool m_voiceEnabled = false;
    bool m_voiceNightQuiet = true; // 与既有 night_quiet 设置联动：深夜不播
};

} // namespace whalepet
