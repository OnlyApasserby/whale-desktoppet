#include <QtTest>

#include <QSignalSpy>

#include "common/StartupTrace.h"
#include "view/PoseView.h"
#include "viewmodel/PetController.h"

// P12：运行期可观测性（docs/PERFORMANCE.md M12 / M13）。
//
// 覆盖点：
//   * StartupTrace：分点只保留首次、时间单调递增、未记录点返回 -1；
//   * PetController::tickStats：随 tick 累计、start() 归零、maxUs 不小于 lastUs；
//   * tickMeasured 信号：每次 tick 广播一次实测耗时。
//
// 口径：tick 耗时用 QElapsedTimer 进程内单调时钟，**不得**用墙钟（P4 教训）。

class ObservabilityTest : public QObject {
    Q_OBJECT
private slots:
    void startupTraceKeepsFirstMarkOnly();
    void startupTraceMarksAreMonotonic();
    void tickStatsAccumulateAndResetOnStart();
};

void ObservabilityTest::startupTraceKeepsFirstMarkOnly()
{
    whalepet::StartupTrace &trace = whalepet::StartupTrace::instance();
    trace.reset();

    trace.mark("mark-a");
    QVERIFY(trace.hasPoint("mark-a"));
    const qint64 first = trace.microsAt("mark-a");
    QVERIFY2(first >= 0, qPrintable(QStringLiteral("micros=%1").arg(first)));

    QTest::qWait(5);
    trace.mark("mark-a"); // 重复记录应被忽略

    QCOMPARE(trace.marks().size(), 1);
    QCOMPARE(trace.microsAt("mark-a"), first);
}

void ObservabilityTest::startupTraceMarksAreMonotonic()
{
    whalepet::StartupTrace &trace = whalepet::StartupTrace::instance();
    trace.reset();

    trace.mark("mark-a");
    QTest::qWait(2);
    trace.mark("mark-b");

    QCOMPARE(trace.marks().size(), 2);
    const qint64 a = trace.microsAt("mark-a");
    const qint64 b = trace.microsAt("mark-b");
    QVERIFY2(b > a, qPrintable(QStringLiteral("a=%1us b=%2us").arg(a).arg(b)));
    QCOMPARE(trace.spanMicros(), b - a);

    QVERIFY(!trace.hasPoint("mark-missing"));
    QCOMPARE(trace.microsAt("mark-missing"), qint64(-1));
    QVERIFY(trace.summary().contains(QStringLiteral("mark-a=")));
}

void ObservabilityTest::tickStatsAccumulateAndResetOnStart()
{
    whalepet::PoseView view;
    whalepet::PetController controller(&view, nullptr);

    QSignalSpy spy(&controller, &whalepet::PetController::tickMeasured);

    controller.start();
    QCOMPARE(controller.tickStats().count, quint64(0)); // start() 只跑时钟与首帧，不算 tick

    QTRY_VERIFY_WITH_TIMEOUT(controller.tickStats().count >= 2, 3000);
    controller.stop();

    const whalepet::PetController::TickStats stats = controller.tickStats();
    QVERIFY2(stats.maxUs >= stats.lastUs,
             qPrintable(QStringLiteral("max=%1us last=%2us").arg(stats.maxUs).arg(stats.lastUs)));
    QVERIFY2(stats.lastUs >= 0, qPrintable(QStringLiteral("last=%1us").arg(stats.lastUs)));
    QVERIFY2(stats.maxUs < 200000,
             qPrintable(QStringLiteral("单次 tick 异常耗时 max=%1us").arg(stats.maxUs)));
    QVERIFY2(spy.count() >= 2, qPrintable(QStringLiteral("tickMeasured 次数=%1").arg(spy.count())));
}

QTEST_MAIN(ObservabilityTest)
#include "test_observability.moc"
