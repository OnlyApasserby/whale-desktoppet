#include "viewmodel/PosePresenter.h"

#include "core/DaySlotRules.h"
#include "view/PoseView.h"
#include "view/SpeechBubble.h"
#include "viewmodel/AudioKey.h"
#include "viewmodel/AudioRules.h"
#include "viewmodel/IVoiceSink.h"
#include "viewmodel/VoicePackLoader.h"

#include <QDateTime>
#include <QDebug>
#include <QFile>
#include <QTime>
#include <QTimer>

#include <limits>

namespace whalepet {

PosePresenter::PosePresenter(PoseView *view, SpeechBubble *bubble, QObject *parent)
    : QObject(parent)
    , m_view(view)
    , m_bubble(bubble)
{
    // 连击去抖：单次定时器，每次新的点击类台词都重置；到期只播「最后一条」
    m_voiceDebounce = new QTimer(this);
    m_voiceDebounce->setSingleShot(true);
    connect(m_voiceDebounce, &QTimer::timeout, this, &PosePresenter::flushPendingVoice);
}

PosePresenter::~PosePresenter() = default;

void PosePresenter::setVoiceClickDebounceMs(int ms)
{
    m_clickDebounceMs = ms;
    if (m_voiceDebounce != nullptr) {
        m_voiceDebounce->setInterval(qMax(0, ms));
    }
}

bool PosePresenter::voiceUsable() const
{
    if (!m_voiceEnabled || m_voice == nullptr || m_voicePack == nullptr) {
        return false;
    }
    if (!m_voice->ready() || !m_voicePack->valid()) {
        return false;
    }
    // 深夜静默（与既有 night_quiet 设置联动）：23:00–06:59 不播语音
    if (m_voiceNightQuiet
        && core::daySlotOf(QTime::currentTime().hour()) == core::DaySlot::LateNight) {
        return false;
    }
    return true;
}

void PosePresenter::speakNow(const QString &lineKey, const QString &text)
{
    Q_UNUSED(lineKey);
    viewmodel::VoiceItem item;
    const QString key = viewmodel::voiceKey(text);
    if (!m_voicePack->lookup(key, &item)) {
        return; // 外部语料 / 未覆盖条目：静默
    }
    m_lastVoiceKey = key;
    m_voice->play(item.file, viewmodel::perceptualVolume(m_voiceVolume));
}

void PosePresenter::maybeSpeak(const QString &lineKey, const QString &text)
{
    if (!voiceUsable() || text.isEmpty()) {
        return;
    }
    const std::int64_t now = QDateTime::currentMSecsSinceEpoch();
    std::int64_t gap = std::numeric_limits<std::int64_t>::max();
    if (m_lastClickMs >= 0) {
        gap = now - m_lastClickMs;
    }
    if (viewmodel::isClickScene(lineKey)) {
        m_lastClickMs = now;
    }

    const viewmodel::VoiceDecision decision =
        viewmodel::decideVoice(lineKey, gap, m_clickDebounceMs);
    if (decision == viewmodel::VoiceDecision::PlayNow) {
        if (m_voiceDebounce != nullptr) {
            m_voiceDebounce->stop();
        }
        m_pendingText.clear();
        m_pendingLineKey.clear();
        speakNow(lineKey, text);
        return;
    }

    // 连击中间条目：立即掐断正在播的（「仅播报最后呈现的一条」），只挂起最后一条
    m_voice->stop();
    m_pendingLineKey = lineKey;
    m_pendingText = text;
    if (m_voiceDebounce != nullptr) {
        m_voiceDebounce->start(qMax(0, m_clickDebounceMs)); // 每次重置
    }
}

void PosePresenter::flushPendingVoice()
{
    if (m_pendingText.isEmpty() || !voiceUsable()) {
        m_pendingText.clear();
        m_pendingLineKey.clear();
        return;
    }
    const QString text = m_pendingText;
    const QString lineKey = m_pendingLineKey;
    m_pendingText.clear();
    m_pendingLineKey.clear();
    speakNow(lineKey, text);
}

std::size_t PosePresenter::loadBundledLines(core::LineTable &table)
{
    // EX10：语料已迁移为 JSON（assets/corpus/builtin-lines.json，qrc 内嵌）。
    // 解析与校验统一交给 CorpusLoader（docs/CORPUS.md），此处只负责「追加进 LineTable」。
    // 失败仍逐份隔离并告警，不静默。
    const viewmodel::CorpusLoadResult bundled = viewmodel::CorpusLoader::loadBuiltin();
    std::size_t total = 0;
    for (const viewmodel::CorpusLine &line : bundled.lines) {
        table.addLine(line.scene.toStdString(), line.text.toStdString());
        ++total;
    }

    for (const QString &warning : bundled.warnings) {
        qWarning() << "[PosePresenter] 内置语料告警:" << warning;
    }
    if (bundled.filesFailed() > 0) {
        qWarning() << "[PosePresenter] 有" << bundled.filesFailed() << "份内置语料不可用";
    }
    if (total == 0) {
        qWarning() << "[PosePresenter] 全部台词资源不可用，降级为不说话（立绘与动效不受影响）";
    }
    return total;
}

std::size_t PosePresenter::applyExternalLines(core::LineTable &table,
                                              const viewmodel::CorpusLoadResult &corpus)
{
    std::size_t total = 0;
    for (const viewmodel::CorpusLine &line : corpus.lines) {
        table.addLine(line.scene.toStdString(), line.text.toStdString());
        ++total;
    }
    return total;
}

void PosePresenter::present(const core::PoseResult &result)
{
    if (result.pose.empty()) {
        return;
    }

    if (m_view != nullptr) {
        m_view->setPose(QString::fromStdString(result.pose));
        // 序号去重：controller 每 tick 重推同一结果时 fxSerial 不变 → 特效只播一次
        // 注意：序号在提交前即消费——若该次被 PoseView 的 500ms 强制间隔丢弃，
        // 不会在下一个 tick 补播（「丢弃而非排队」，见 docs/ROADMAP-P2.md §A）。
        if (result.fx != core::Fx::None && result.fxSerial != 0
            && result.fxSerial != m_lastFxSerial) {
            m_lastFxSerial = result.fxSerial;
            m_view->playFx(result.fx);
        }
    }

    // EX15：lineText 非空时直接使用（外部桥接文本），否则按 lineKey 从语料库取。
    if ((result.lineKey.empty() && result.lineText.empty()) || m_bubble == nullptr) {
        return;
    }
    if (result.lineText.empty() && m_lines == nullptr) {
        return;
    }
    // 同理：一次操作只播一次台词。台词文本是**播放时**才随机选取的，
    // 因此重复重放同一 lineKey 会不断换句——必须靠序号拦住。
    if (result.lineSerial == 0 || result.lineSerial == m_lastLineSerial) {
        return;
    }
    m_lastLineSerial = result.lineSerial;

    const QString text = !result.lineText.empty()
                             ? QString::fromStdString(result.lineText)
                             : QString::fromStdString(m_lines->pick(result.lineKey, m_rng));
    if (!text.isEmpty()) {
        // 流式输出；新台词会打断上一条（连点只保留最后一次操作对应的台词）
        m_bubble->startStream(text, result.ttlMs);
        // EX14：文本一确定就查表起播，不等流式打完（VOICE.md §1.5 口径）
        maybeSpeak(QString::fromStdString(result.lineKey), text);
    }
}

void PosePresenter::hideBubble()
{
    if (m_bubble != nullptr) {
        m_bubble->hideLine();
    }
}

} // namespace whalepet
