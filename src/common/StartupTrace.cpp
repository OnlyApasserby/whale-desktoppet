#include "common/StartupTrace.h"

#include <QDebug>
#include <QStringList>

#include <utility>

namespace whalepet {

namespace {

// 静态存储期实例：构造函数早于 main 执行，秒表因此覆盖「进程启动 → 首帧」全链路。
StartupTrace g_startupTrace;

} // namespace

StartupTrace &StartupTrace::instance()
{
    if (!g_startupTrace.m_clock.isValid()) {
        g_startupTrace.m_clock.start();
    }
    return g_startupTrace;
}

void StartupTrace::reset()
{
    m_marks.clear();
    m_clock.start();
}

void StartupTrace::mark(const char *point)
{
    if (point == nullptr || *point == '\0') {
        return;
    }
    if (!m_clock.isValid()) {
        m_clock.start();
    }
    const QString name = QString::fromUtf8(point);
    for (const Mark &existing : std::as_const(m_marks)) {
        if (existing.point == name) {
            return; // 只保留首次
        }
    }

    Mark entry;
    entry.point = name;
    entry.micros = m_clock.nsecsElapsed() / 1000;
    m_marks.append(entry);

    qInfo().noquote() << "[Startup]" << entry.point << entry.micros << "us";
}

bool StartupTrace::hasPoint(const char *point) const
{
    return microsAt(point) >= 0;
}

qint64 StartupTrace::microsAt(const char *point) const
{
    if (point == nullptr) {
        return -1;
    }
    const QString name = QString::fromUtf8(point);
    for (const Mark &existing : m_marks) {
        if (existing.point == name) {
            return existing.micros;
        }
    }
    return -1;
}

qint64 StartupTrace::spanMicros() const
{
    if (m_marks.size() < 2) {
        return 0;
    }
    return m_marks.last().micros - m_marks.first().micros;
}

QString StartupTrace::summary() const
{
    QStringList parts;
    parts.reserve(m_marks.size());
    for (const Mark &entry : m_marks) {
        parts.append(QStringLiteral("%1=%2us").arg(entry.point).arg(entry.micros));
    }
    return parts.join(QLatin1Char(' '));
}

void startupMark(const char *point)
{
    StartupTrace::instance().mark(point);
}

} // namespace whalepet
