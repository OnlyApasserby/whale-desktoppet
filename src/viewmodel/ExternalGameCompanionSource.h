#pragma once

// EX15：**受限外部游戏陪玩**的文件快照数据源（自研游戏专用）。
//
// 口径（docs/EXTERNAL-BRIDGE.md / docs/ROADMAP-EX15.md）：
//   * 只读一个本地 JSON 文件；不联网、不注入、不读内存；
//   * 读取节拍由 external_companion_poll_seconds 控制（默认 30s，夹取 5–300s），
//     与陪玩管线的 200ms 采样解耦：未到节拍时返回上一帧缓存；
//   * 任何失败都如实置 available=false 并记录原因，**绝不伪造数据**；
//   * invalidated() 恒 false：文件恢复后自动重新可用（不自动停用整个陪玩管线）。
//
// 新鲜度：staleAfterMs = clamp(2 × 轮询, 15s, 900s)；超过即判「游戏已退出」。

#include "viewmodel/IGameCompanionSource.h"

#include <QObject>
#include <QString>

#include <functional>

namespace whalepet::viewmodel {

class ExternalGameCompanionSource : public QObject, public IGameCompanionSource {
public:
    using Clock = std::function<qint64()>;

    explicit ExternalGameCompanionSource(QString path, int pollSeconds = 30,
                                         Clock clock = {}, QObject *parent = nullptr);

    void setPath(const QString &path);
    void setPollSeconds(int seconds);
    QString path() const { return m_path; }
    int pollSeconds() const { return m_pollSeconds; }

    bool attach(QString *error) override;
    void detach() override;
    bool attached() const override { return m_attached; }
    bool read(core::GameSample *out, QString *error) override;
    bool readSnapshot(core::GameSnapshot *out, QString *error) override;
    bool invalidated() const override { return false; }

    // 立即读取一次（忽略节拍；单测 / 设置页「测试读取」用）。
    bool reload(QString *error = nullptr);

    // ---- 诊断（设置页只读状态行 / 单测）----
    bool available() const { return m_last.available; }
    QString lastError() const { return m_lastError; }
    qint64 lastReadMs() const { return m_lastReadMs; }
    int noticesSeen() const { return m_noticesSeen; }
    const core::GameSnapshot &lastSnapshot() const { return m_last; }

    static int clampPollSeconds(int seconds);
    static std::int64_t staleAfterMsFor(int pollSeconds);

private:
    bool load(QString *error);
    void markUnavailable(const QString &error, qint64 now);
    qint64 nowMs() const;

    QString m_path;
    int m_pollSeconds = 30;
    Clock m_clock;

    bool m_attached = false;
    bool m_hasLast = false;
    core::GameSnapshot m_last;
    qint64 m_lastReadMs = -1;
    QString m_lastError;
    int m_noticesSeen = 0;
};

} // namespace whalepet::viewmodel
