#include "viewmodel/ExternalGameCompanionSource.h"

#include "core/GameNoticeRules.h"
#include "core/MiniGameCompanion.h"

#include <QDateTime>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonParseError>
#include <QJsonValue>

#include <algorithm>
#include <cmath>
#include <vector>

namespace whalepet::viewmodel {

namespace {

// 单帧文件上限（docs/EXTERNAL-BRIDGE.md §1）：超出即判不可用，不截断解析。
constexpr qint64 kMaxSnapshotBytes = 256 * 1024;
constexpr std::int64_t kMaxFutureSkewMs = 5'000;

int clampIntFromJson(const QJsonValue &value, int fallback)
{
    if (!value.isDouble()) {
        return fallback;
    }
    const double raw = value.toDouble();
    if (!std::isfinite(raw)) {
        return fallback; // JSON 通常不会有 NaN/Inf，但防御性处理（P-058）
    }
    const double bounded = std::max(-1.0e9, std::min(1.0e9, raw));
    return static_cast<int>(bounded);
}

std::int64_t clampInt64FromJson(const QJsonValue &value, std::int64_t fallback)
{
    if (!value.isDouble()) {
        return fallback;
    }
    const double raw = value.toDouble();
    if (!std::isfinite(raw)) {
        return fallback;
    }
    const double bounded = std::max(-9.0e15, std::min(9.0e15, raw));
    return static_cast<std::int64_t>(bounded);
}

bool boolFromJson(const QJsonValue &value, bool fallback)
{
    return value.isBool() ? value.toBool() : fallback;
}

} // namespace

ExternalGameCompanionSource::ExternalGameCompanionSource(QString path, int pollSeconds,
                                                         Clock clock, QObject *parent)
    : QObject(parent)
    , m_path(std::move(path))
    , m_pollSeconds(clampPollSeconds(pollSeconds))
    , m_clock(std::move(clock))
{
}

void ExternalGameCompanionSource::setPath(const QString &path)
{
    m_path = path;
}

void ExternalGameCompanionSource::setPollSeconds(int seconds)
{
    m_pollSeconds = clampPollSeconds(seconds);
}

int ExternalGameCompanionSource::clampPollSeconds(int seconds)
{
    if (seconds < 5) {
        return 5;
    }
    if (seconds > 300) {
        return 300;
    }
    return seconds;
}

std::int64_t ExternalGameCompanionSource::staleAfterMsFor(int pollSeconds)
{
    const std::int64_t pollMs = static_cast<std::int64_t>(clampPollSeconds(pollSeconds)) * 1000;
    const std::int64_t doubled = pollMs * 2;
    if (doubled < 15'000) {
        return 15'000;
    }
    if (doubled > 900'000) {
        return 900'000;
    }
    return doubled;
}

qint64 ExternalGameCompanionSource::nowMs() const
{
    return m_clock ? m_clock() : QDateTime::currentMSecsSinceEpoch();
}

bool ExternalGameCompanionSource::attach(QString *error)
{
    if (m_path.trimmed().isEmpty()) {
        if (error != nullptr) {
            *error = QStringLiteral("未配置外部陪玩快照文件路径");
        }
        return false;
    }
    m_attached = true;
    m_hasLast = false;
    m_lastReadMs = -1;
    m_last = core::GameSnapshot{};
    m_lastError.clear();
    m_noticesSeen = 0;
    return true;
}

void ExternalGameCompanionSource::detach()
{
    m_attached = false;
    m_hasLast = false;
    m_lastReadMs = -1;
    m_last = core::GameSnapshot{};
    m_lastError.clear();
}

bool ExternalGameCompanionSource::reload(QString *error)
{
    m_lastReadMs = -1;
    return load(error);
}

bool ExternalGameCompanionSource::readSnapshot(core::GameSnapshot *out, QString *)
{
    if (out == nullptr || !m_attached) {
        return false;
    }
    const qint64 now = nowMs();
    const qint64 intervalMs = static_cast<qint64>(m_pollSeconds) * 1000;
    if (!m_hasLast || m_lastReadMs < 0 || now - m_lastReadMs >= intervalMs) {
        load(nullptr);
    }
    *out = m_last;
    out->nowMs = now;
    return true;
}

bool ExternalGameCompanionSource::read(core::GameSample *out, QString *error)
{
    core::GameSnapshot snapshot;
    if (!readSnapshot(&snapshot, error)) {
        return false;
    }
    if (out != nullptr) {
        *out = core::gameSampleFromSnapshot(snapshot);
    }
    return true;
}

void ExternalGameCompanionSource::markUnavailable(const QString &error, qint64 now)
{
    m_last = core::GameSnapshot{};
    m_last.available = false;
    m_hasLast = true;
    m_lastReadMs = now;
    m_lastError = error;
}

bool ExternalGameCompanionSource::load(QString *error)
{
    const qint64 now = nowMs();

    if (m_path.trimmed().isEmpty()) {
        markUnavailable(QStringLiteral("未配置快照文件路径"), now);
        if (error != nullptr) {
            *error = m_lastError;
        }
        return false;
    }

    QFile file(m_path);
    if (!file.exists()) {
        markUnavailable(QStringLiteral("快照文件不存在：%1").arg(m_path), now);
        if (error != nullptr) {
            *error = m_lastError;
        }
        return false;
    }
    const qint64 size = file.size();
    if (size <= 0) {
        markUnavailable(QStringLiteral("快照文件为空"), now);
        if (error != nullptr) {
            *error = m_lastError;
        }
        return false;
    }
    if (size > kMaxSnapshotBytes) {
        markUnavailable(QStringLiteral("快照文件超过上限（%1 > %2 字节）").arg(size).arg(kMaxSnapshotBytes),
                        now);
        if (error != nullptr) {
            *error = m_lastError;
        }
        return false;
    }
    if (!file.open(QIODevice::ReadOnly)) {
        markUnavailable(QStringLiteral("快照文件无法读取：%1").arg(file.errorString()), now);
        if (error != nullptr) {
            *error = m_lastError;
        }
        return false;
    }
    QByteArray data = file.readAll();
    file.close();
    // 容忍 UTF-8 BOM（P-101 的教训：本仓曾因 BOM/编码差异误判）。
    if (data.size() >= 3 && static_cast<unsigned char>(data.at(0)) == 0xEF
        && static_cast<unsigned char>(data.at(1)) == 0xBB
        && static_cast<unsigned char>(data.at(2)) == 0xBF) {
        data.remove(0, 3);
    }

    QJsonParseError parseError{};
    const QJsonDocument document = QJsonDocument::fromJson(data, &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        markUnavailable(QStringLiteral("快照 JSON 解析失败：%1").arg(parseError.errorString()), now);
        if (error != nullptr) {
            *error = m_lastError;
        }
        return false;
    }
    const QJsonObject root = document.object();
    if (clampIntFromJson(root.value(QStringLiteral("schema")), -1) != 1) {
        markUnavailable(QStringLiteral("快照 schema 版本不受支持"), now);
        if (error != nullptr) {
            *error = m_lastError;
        }
        return false;
    }
    if (root.value(QStringLiteral("source")).toString() != QStringLiteral("vstock")) {
        markUnavailable(QStringLiteral("快照 source 不是 vstock"), now);
        if (error != nullptr) {
            *error = m_lastError;
        }
        return false;
    }

    const QJsonValue tsValue = root.value(QStringLiteral("ts"));
    if (!tsValue.isDouble()) {
        markUnavailable(QStringLiteral("快照缺少 ts"), now);
        if (error != nullptr) {
            *error = m_lastError;
        }
        return false;
    }
    const double tsRaw = tsValue.toDouble();
    if (!std::isfinite(tsRaw)) {
        markUnavailable(QStringLiteral("快照 ts 非法"), now);
        if (error != nullptr) {
            *error = m_lastError;
        }
        return false;
    }
    const std::int64_t ts = static_cast<std::int64_t>(tsRaw);
    if (ts > now + kMaxFutureSkewMs) {
        markUnavailable(QStringLiteral("快照 ts 超前（%1 ms）").arg(ts - now), now);
        if (error != nullptr) {
            *error = m_lastError;
        }
        return false;
    }
    const std::int64_t staleAfterMs = staleAfterMsFor(m_pollSeconds);
    if (now - ts > staleAfterMs) {
        // P-090：不得让「游戏已退出」被读成「游戏正常」。
        markUnavailable(QStringLiteral("快照已陈旧（偏差 %1 ms > 上限 %2 ms）")
                            .arg(now - ts)
                            .arg(staleAfterMs),
                        now);
        if (error != nullptr) {
            *error = m_lastError;
        }
        return false;
    }

    // 桥接进程活着但连不上游戏：reachable=false ⇒ 立即判不可用（不必等新鲜度判死）。
    const bool reachable = boolFromJson(root.value(QStringLiteral("reachable")), true);

    const QJsonObject state = root.value(QStringLiteral("state")).toObject();
    core::GameSnapshot snapshot;
    snapshot.available = reachable;
    snapshot.gameId = "vstock";
    snapshot.sessionId = state.value(QStringLiteral("sessionId")).toString().left(64).toStdString();
    snapshot.running = boolFromJson(state.value(QStringLiteral("running")), false);
    snapshot.finished = boolFromJson(state.value(QStringLiteral("finished")), false);
    snapshot.won = boolFromJson(state.value(QStringLiteral("won")), false);
    snapshot.ownText = boolFromJson(state.value(QStringLiteral("ownText")), false);
    snapshot.danger = boolFromJson(state.value(QStringLiteral("danger")), false);
    snapshot.level = clampIntFromJson(state.value(QStringLiteral("level")), 0);
    snapshot.progressDone = clampIntFromJson(state.value(QStringLiteral("progressDone")), 0);
    snapshot.progressTotal = clampIntFromJson(state.value(QStringLiteral("progressTotal")), 0);
    snapshot.score = clampIntFromJson(state.value(QStringLiteral("score")), 0);

    // 通知：只接受非负 seq；超过上限时保留 seq 最大的 8 条（环形缓冲的读取端兜底）。
    std::vector<core::GameNotice> notices;
    const QJsonArray rawNotices = root.value(QStringLiteral("notices")).toArray();
    notices.reserve(static_cast<std::size_t>(rawNotices.size()));
    for (const QJsonValue &value : rawNotices) {
        if (!value.isObject()) {
            continue;
        }
        const QJsonObject object = value.toObject();
        const int seq = clampIntFromJson(object.value(QStringLiteral("seq")), -1);
        if (seq < 0) {
            continue;
        }
        const QJsonValue textValue = object.value(QStringLiteral("text"));
        if (!textValue.isString()) {
            continue;
        }
        core::GameNotice notice;
        notice.seq = seq;
        notice.id = object.value(QStringLiteral("id")).toString().left(64).toStdString();
        notice.kind = object.value(QStringLiteral("kind")).toString().left(64).toStdString();
        notice.tone = object.value(QStringLiteral("tone")).toString().left(32).toStdString();
        notice.text = core::sanitizeGameNoticeText(textValue.toString().toStdString());
        if (notice.text.empty()) {
            continue;
        }
        notice.atMs = clampInt64FromJson(object.value(QStringLiteral("at")), 0);
        notice.ttlMs = core::clampGameNoticeTtl(
            clampInt64FromJson(object.value(QStringLiteral("ttlMs")), 0));
        notices.push_back(std::move(notice));
    }
    std::sort(notices.begin(), notices.end(),
              [](const core::GameNotice &lhs, const core::GameNotice &rhs) {
                  return lhs.seq < rhs.seq;
              });
    if (notices.size() > static_cast<std::size_t>(core::kGameNoticeMaxPerFile)) {
        notices.erase(notices.begin(),
                      notices.end() - static_cast<std::ptrdiff_t>(core::kGameNoticeMaxPerFile));
    }
    if (!reachable) {
        notices.clear(); // 游戏未启动：不展示任何旧通知
    }
    m_noticesSeen += static_cast<int>(notices.size());
    snapshot.notices = std::move(notices);
    snapshot.nowMs = now;

    m_last = std::move(snapshot);
    m_hasLast = true;
    m_lastReadMs = now;
    m_lastError.clear();
    if (error != nullptr) {
        error->clear();
    }
    return true;
}

} // namespace whalepet::viewmodel
