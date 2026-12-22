// EX13/O3：单实例门（docs/ROADMAP-EX13.md §1.2）。
//
// 覆盖四条不变量：
//   1. 默认锁路径落在**用户域**（AppDataLocation），不落安装目录；
//   2. 同一把锁的第二个 guard 必须拿不到（这才是「单实例」的实质）；
//   3. release() 之后可被重新取得（关窗退出 / 重启路径）；
//   4. 锁路径不可用时**降级放行**（可读性优先于单实例：绝不因锁失败拒绝启动）。

#include <QtTest>
#include <QCoreApplication>
#include <QDir>
#include <QTemporaryDir>

#include "common/SingleInstanceGuard.h"

using namespace whalepet;

class SingleInstanceTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void defaultLockPathIsUserScoped();
    void secondGuardCannotAcquireSameLock();
    void releaseAllowsReacquire();
    void emptyPathDegradesToAllow();
};

void SingleInstanceTest::initTestCase()
{
    // QStandardPaths::AppDataLocation 依赖应用名；未设置时会退化为通用目录。
    QCoreApplication::setOrganizationName(QStringLiteral("WhalePet"));
    QCoreApplication::setApplicationName(QStringLiteral("WhalePetTest"));
}

void SingleInstanceTest::defaultLockPathIsUserScoped()
{
    const QString path = SingleInstanceGuard::defaultLockPath();
    QVERIFY2(!path.isEmpty(), "默认锁路径不应为空");
    QVERIFY2(path.endsWith(QStringLiteral("whalepet.instance.lock")),
             qPrintable(QStringLiteral("锁文件名不符合约定: %1").arg(path)));
    // 必须落在用户域（AppDataLocation），不能落安装目录（便携版可能只读）
    const QString appData = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QVERIFY2(path.startsWith(appData),
             qPrintable(QStringLiteral("锁路径 %1 不在 AppData %2 下").arg(path, appData)));
}

void SingleInstanceTest::secondGuardCannotAcquireSameLock()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString lockPath = dir.filePath(QStringLiteral("second.lock"));

    SingleInstanceGuard first(lockPath);
    QVERIFY(first.tryAcquire());
    QVERIFY(first.isHeld());
    QCOMPARE(first.lockPath(), lockPath);

    SingleInstanceGuard second(lockPath);
    QVERIFY2(!second.tryAcquire(), "同一把锁的第二个 guard 必须拿不到");
    QVERIFY(!second.isHeld());
    QCOMPARE(second.holderPid(), static_cast<qint64>(QCoreApplication::applicationPid()));

    // 第一个 guard 不受第二个尝试影响
    QVERIFY(first.isHeld());
}

void SingleInstanceTest::releaseAllowsReacquire()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString lockPath = dir.filePath(QStringLiteral("release.lock"));

    SingleInstanceGuard guard(lockPath);
    QVERIFY(guard.tryAcquire());
    guard.release();
    QVERIFY(!guard.isHeld());

    SingleInstanceGuard again(lockPath);
    QVERIFY2(again.tryAcquire(), "释放后应可重新取得");
    QVERIFY(again.isHeld());
}

void SingleInstanceTest::emptyPathDegradesToAllow()
{
    // 注意：这里必须用花括号 —— `SingleInstanceGuard guard(QString());` 会被解析成
    // 函数声明（most vexing parse），`guard` 随即变成函数名而非对象。
    SingleInstanceGuard guard{QString()};
    QVERIFY2(guard.tryAcquire(), "锁路径不可用时必须降级放行，不得拒绝启动");
    QVERIFY2(!guard.isHeld(), "降级放行不应把 guard 标记为已持有");
}

QTEST_GUILESS_MAIN(SingleInstanceTest)
#include "test_single_instance.moc"
