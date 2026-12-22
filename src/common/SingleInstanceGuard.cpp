#include "common/SingleInstanceGuard.h"

#include <QDebug>
#include <QDir>
#include <QFileInfo>
#include <QLockFile>
#include <QStandardPaths>

namespace whalepet {

namespace {

// 崩溃残留锁的容忍窗口：进程异常退出后 30s 内即可被新实例接管。
// 取值与参考实现的 `STALE_LOCK_MS` 同量级（docs/NEXT-DIRECTIONS2.md §三 O3）。
constexpr int kStaleLockMs = 30 * 1000;

} // namespace

QString SingleInstanceGuard::defaultLockPath()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (dir.isEmpty()) {
        return {};
    }
    return QDir(dir).filePath(QStringLiteral("whalepet.instance.lock"));
}

SingleInstanceGuard::SingleInstanceGuard()
    : SingleInstanceGuard(defaultLockPath())
{
}

SingleInstanceGuard::SingleInstanceGuard(const QString &lockPath)
    : m_lockPath(lockPath)
{
}

SingleInstanceGuard::~SingleInstanceGuard()
{
    release();
}

bool SingleInstanceGuard::tryAcquire()
{
    if (m_held) {
        return true;
    }
    m_holderPid = -1;

    // 降级 ①：拿不到锁路径（QStandardPaths 定位失败 / 单测显式传空）。
    // 必须放行 —— 拒绝启动的代价远大于「偶尔多开一个」。
    if (m_lockPath.isEmpty()) {
        qWarning() << "[SingleInstance] 无法定位锁文件路径，跳过单实例检查";
        return true;
    }

    // 降级 ②：目录建不出来（只读介质 / 权限不足）。同上，放行但留痕。
    const QFileInfo info(m_lockPath);
    if (!QDir().mkpath(info.absolutePath())) {
        qWarning() << "[SingleInstance] 无法创建锁目录，跳过单实例检查:" << info.absolutePath();
        return true;
    }

    m_lock = new QLockFile(m_lockPath);
    m_lock->setStaleLockTime(kStaleLockMs);
    if (m_lock->tryLock(0)) {
        m_held = true;
        return true;
    }

    if (m_lock->error() == QLockFile::LockFailedError) {
        qint64 pid = -1;
        QString host;
        QString app;
        if (m_lock->getLockInfo(&pid, &host, &app)) {
            m_holderPid = pid;
        }
    }
    delete m_lock;
    m_lock = nullptr;
    return false;
}

void SingleInstanceGuard::release()
{
    if (m_lock != nullptr) {
        if (m_held) {
            m_lock->unlock();
        }
        delete m_lock;
        m_lock = nullptr;
    }
    m_held = false;
}

} // namespace whalepet
