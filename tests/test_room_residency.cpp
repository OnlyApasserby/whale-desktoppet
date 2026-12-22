// EX13/O4：房间图集空闲释放（docs/ROADMAP-EX13.md §1.3）。
//
// 覆盖五条不变量：
//   1. 构造后背景与图集都在（约 15.9 MiB 常驻）；
//   2. 不可见累计达阈值 → 释放图集，常驻字节显著下降；
//   3. **可见时永不释放**（判据优先于阈值）；
//   4. 再次打开 → showEvent 自动重载图集（不会画成「只有背景」）；
//   5. 背景不释放（960×502 已缩放，保留避免重采样）。
//
// 约定：阈值通过 setIdleReleaseAfterMs 注入为 0，判定通过 runIdleReleaseCheckNow
// 同步触发 —— 用例不依赖真实 5 分钟等待，也不依赖定时器时序。

#include <QtTest>

#include "view/WhaleRoomWindow.h"

using namespace whalepet;

class RoomResidencyTest : public QObject {
    Q_OBJECT
private slots:
    void windowStartsWithBothBitmaps();
    void hiddenBeyondThresholdReleasesSpritesheet();
    void visibleWindowIsNeverReleased();
    void showingAgainReloadsSpritesheet();
    void backgroundSurvivesRelease();
};

void RoomResidencyTest::windowStartsWithBothBitmaps()
{
    WhaleRoomWindow window;
    QVERIFY2(window.sheetLoaded(), "构造期应加载图集");
    // 背景 960×502 + 图集 1536×2288 ≈ 15.9 MiB
    QVERIFY2(window.approxResidentBytes() > 14LL * 1024 * 1024,
             qPrintable(QStringLiteral("构造后常驻=%1 字节，低于预期").arg(window.approxResidentBytes())));
}

void RoomResidencyTest::hiddenBeyondThresholdReleasesSpritesheet()
{
    WhaleRoomWindow window;
    window.setIdleReleaseAfterMs(0);
    window.show();
    window.hide();

    const qint64 before = window.approxResidentBytes();
    QVERIFY(before > 0);
    window.runIdleReleaseCheckNow();

    QVERIFY2(!window.sheetLoaded(), "累计不可见达阈值后应释放图集");
    QVERIFY2(window.approxResidentBytes() < before, "释放后常驻字节应下降");
    QVERIFY2(window.approxResidentBytes() < 4LL * 1024 * 1024,
             "释放后应只剩背景（≈1.9 MiB）");
}

void RoomResidencyTest::visibleWindowIsNeverReleased()
{
    WhaleRoomWindow window;
    window.setIdleReleaseAfterMs(0);
    window.show();
    window.runIdleReleaseCheckNow();
    QVERIFY2(window.sheetLoaded(), "可见时不得释放图集（判据优先于阈值）");
}

void RoomResidencyTest::showingAgainReloadsSpritesheet()
{
    WhaleRoomWindow window;
    window.setIdleReleaseAfterMs(0);
    window.show();
    window.hide();
    window.runIdleReleaseCheckNow();
    QVERIFY(!window.sheetLoaded());

    window.show();
    QVERIFY2(window.sheetLoaded(), "重开房间应自动重载图集");
    QVERIFY2(window.approxResidentBytes() > 14LL * 1024 * 1024,
             "重载后常驻应回到释放前量级");
}

void RoomResidencyTest::backgroundSurvivesRelease()
{
    WhaleRoomWindow window;
    window.setIdleReleaseAfterMs(0);
    window.show();
    window.hide();
    window.runIdleReleaseCheckNow();

    QVERIFY(!window.sheetLoaded());
    // 背景保留：仍有非零常驻，且不少于 960×502×4
    QVERIFY(window.approxResidentBytes() >= 960LL * 502 * 4);
}

QTEST_MAIN(RoomResidencyTest)
#include "test_room_residency.moc"
