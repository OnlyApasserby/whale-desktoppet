// EX11「鲸鱼娘的房间」单测：
//   * 纯几何（core/RoomStage.h）：可行走梯形夹取 / 纵深缩放 / 角色矩形锚点；
//   * 逐帧动画（core/SpriteClip.h）：帧索引边界 / 循环 / 零时长容错 / 起始列偏移；
//   * 真实窗口（view/WhaleRoomWindow）：setFeetNormalized 夹取、拖拽越界后仍停留在可行走区。
// 约定：几何用例零 Qt UI 依赖（QTEST_MAIN 下顺带跑窗口用例，与 test_smoke 同一环境口径）。
// 参考：docs/ROOM.md §3 / §4。

#include "core/RoomStage.h"
#include "core/SpriteClip.h"
#include "view/WhaleRoomWindow.h"

#include <QtTest>

#include <QMouseEvent>

using namespace whalepet;
using namespace whalepet::core;

namespace {

constexpr double kEps = 1e-9;

} // namespace

class RoomTest : public QObject {
    Q_OBJECT

private slots:
    // ---------------- 纯几何 ----------------
    void clampFeetKeepsDepthInBand();
    void clampFeetUsesDepthDependentWidth();
    void clampedFeetAlwaysInsideWalkableArea();
    void characterRectIsBottomAnchoredAndCentered();
    void characterHeightGrowsWithDepth();

    // ---------------- 逐帧动画 ----------------
    void frameIndexRespectsDurationsAndLoops();
    void frameIndexToleratesZeroDuration();
    void clipColumnAppliesStartFrameOffset();

    // ---------------- 真实窗口 ----------------
    void windowClampsProgrammaticPosition();
    void windowDragStaysInsideWalkableArea();
};

void RoomTest::clampFeetKeepsDepthInBand()
{
    RoomStageConfig cfg;

    RoomPoint tooFar;
    tooFar.x = 0.9;
    tooFar.y = 0.10; // 天花板以上
    QCOMPARE(roomStageClampFeet(cfg, tooFar).y, cfg.floorFarY);

    RoomPoint tooNear;
    tooNear.x = 0.5;
    tooNear.y = 1.20; // 图外
    QCOMPARE(roomStageClampFeet(cfg, tooNear).y, cfg.floorNearY);

    RoomPoint inside;
    inside.x = 0.5;
    inside.y = 0.93;
    QCOMPARE(roomStageClampFeet(cfg, inside).y, 0.93);
}

void RoomTest::clampFeetUsesDepthDependentWidth()
{
    RoomStageConfig cfg;

    // 远端：左界是 xLeftFar（床与门之间的空地），x=0.1 必须被推到 0.63
    RoomPoint far;
    far.x = 0.10;
    far.y = cfg.floorFarY;
    QVERIFY(qAbs(roomStageClampFeet(cfg, far).x - cfg.xLeftFar) < kEps);

    // 近端：左界是 xLeftNear（几乎整幅地板），x=0.10 原样保留
    RoomPoint near;
    near.x = 0.10;
    near.y = cfg.floorNearY;
    QVERIFY(qAbs(roomStageClampFeet(cfg, near).x - 0.10) < kEps);

    QVERIFY(cfg.xLeftFar > cfg.xLeftNear); // 远端窄、近端宽（透视）
}

void RoomTest::clampedFeetAlwaysInsideWalkableArea()
{
    RoomStageConfig cfg;
    for (int iy = 0; iy <= 10; ++iy) {
        for (int ix = 0; ix <= 10; ++ix) {
            RoomPoint p;
            p.x = ix / 10.0;
            p.y = iy / 10.0;
            QVERIFY2(roomStageContains(cfg, roomStageClampFeet(cfg, p), 1e-6),
                     "夹取结果必须落在可行走区内");
        }
    }
}

void RoomTest::characterRectIsBottomAnchoredAndCentered()
{
    RoomStageConfig cfg;
    RoomPoint feet;
    feet.x = 0.80;
    feet.y = 0.94;

    const RoomRect r = roomStageCharacterRect(cfg, feet);
    QVERIFY(qAbs((r.y + r.h) - feet.y) < kEps);                       // 底边贴脚底
    QVERIFY(qAbs((r.x + r.w * 0.5) - feet.x) < kEps);                 // 水平居中
    QVERIFY(qAbs(r.w - r.h * cfg.characterAspect) < 1e-12);           // 保持单格宽高比
}

void RoomTest::characterHeightGrowsWithDepth()
{
    RoomStageConfig cfg;
    RoomPoint far;
    far.y = cfg.floorFarY;
    RoomPoint near;
    near.y = cfg.floorNearY;

    const double hFar = roomStageHeightAt(cfg, far.y);
    const double hNear = roomStageHeightAt(cfg, near.y);
    QVERIFY(hNear > hFar);
    QVERIFY(qAbs(hFar - cfg.heightFar) < kEps);
    QVERIFY(qAbs(hNear - cfg.heightNear) < kEps);
}

void RoomTest::frameIndexRespectsDurationsAndLoops()
{
    const int durations[] = {100, 100, 100};
    QCOMPARE(spriteFrameAt(durations, 3, 0), 0);
    QCOMPARE(spriteFrameAt(durations, 3, 99), 0);
    QCOMPARE(spriteFrameAt(durations, 3, 100), 1);
    QCOMPARE(spriteFrameAt(durations, 3, 299), 2);
    QCOMPARE(spriteFrameAt(durations, 3, 300), 0); // 循环
    QCOMPARE(spriteFrameAt(durations, 3, 450), 1);

    // 素材真实 idle 时序：{280,110,110,140,140,320}，累计边界 280 / 390 / 500 / 640 / 780 / 1100
    // 语义为「t < 累计边界」归属当前帧，因此正好落在边界时进入下一帧
    const int idle[] = {280, 110, 110, 140, 140, 320};
    QCOMPARE(spriteFrameAt(idle, 6, 0), 0);
    QCOMPARE(spriteFrameAt(idle, 6, 279), 0);
    QCOMPARE(spriteFrameAt(idle, 6, 280), 1);
    QCOMPARE(spriteFrameAt(idle, 6, 499), 2);
    QCOMPARE(spriteFrameAt(idle, 6, 500), 3); // 边界 500 → 落到第 4 帧
    QCOMPARE(spriteFrameAt(idle, 6, 1099), 5); // 最后 320ms 停留在末帧
    QCOMPARE(spriteFrameAt(idle, 6, 1100), 0); // 周期 1100ms → 循环回首帧
}

void RoomTest::frameIndexToleratesZeroDuration()
{
    const int durations[] = {0, 100}; // 首帧时长为 0 → 视为 100ms
    QCOMPARE(spriteFrameAt(durations, 2, 0), 0);
    QCOMPARE(spriteFrameAt(durations, 2, 100), 1);
    QCOMPARE(spriteFrameAt(durations, 2, 200), 0);

    QCOMPARE(spriteFrameAt(nullptr, 4, 500), 0); // 空表 → 帧 0
    QCOMPARE(spriteFrameAt(durations, 0, 500), 0); // 零帧 → 帧 0
    QCOMPARE(spriteFrameAt(durations, 2, -50), 0); // 负时间 → 帧 0
}

void RoomTest::clipColumnAppliesStartFrameOffset()
{
    const int durations[] = {100, 100};
    SpriteClip clip;
    clip.row = 3;
    clip.firstFrame = 2;
    clip.frameCount = 2;
    clip.durationsMs = durations;

    QCOMPARE(spriteClipColumn(clip, 0), 2);
    QCOMPARE(spriteClipColumn(clip, 150), 3);
    QCOMPARE(spriteClipColumn(clip, 200), 2);

    SpriteClip empty;
    empty.firstFrame = 5;
    empty.frameCount = 0;
    QCOMPARE(spriteClipColumn(empty, 1000), 5);
}

void RoomTest::windowClampsProgrammaticPosition()
{
    WhaleRoomWindow window;
    const RoomStageConfig &cfg = window.stageConfig();

    window.setFeetNormalized(QPointF(0.0, 1.0)); // 左下角之外
    const QPointF feet = window.feetNormalized();
    QVERIFY(feet.y() <= cfg.floorNearY + 1e-9);
    QVERIFY(feet.x() >= roomStageLeftAt(cfg, feet.y()) - 1e-9);
}

void RoomTest::windowDragStaysInsideWalkableArea()
{
    WhaleRoomWindow window;
    window.show();
    QVERIFY(QTest::qWaitForWindowExposed(&window));

    const RoomStageConfig &cfg = window.stageConfig();
    window.setFeetNormalized(QPointF(0.85, 0.94));

    const QRectF rect = window.characterRect();
    const QPoint grab = rect.center().toPoint();
    QTest::mousePress(&window, Qt::LeftButton, Qt::NoModifier, grab);

    // 把角色往左上角（墙 / 天花板方向）拖：必须被夹回可行走区
    const QPoint target(2, 2);
    QMouseEvent move(QEvent::MouseMove, QPointF(target), window.mapToGlobal(target),
                     Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(&window, &move);
    QTest::mouseRelease(&window, Qt::LeftButton, Qt::NoModifier, target);

    const QPointF feet = window.feetNormalized();
    RoomPoint p;
    p.x = feet.x();
    p.y = feet.y();
    QVERIFY2(roomStageContains(cfg, p, 1e-6), "拖拽越界后必须仍落在可行走区内");
    QVERIFY2(!window.dragging(), "松手后必须结束拖拽");

    // 角色矩形不得跑出窗口
    const QRectF drawn = window.characterRect();
    QVERIFY(drawn.left() >= -1.0);
    QVERIFY(drawn.top() >= -1.0);
    QVERIFY(drawn.right() <= window.width() + 1.0);
    QVERIFY(drawn.bottom() <= window.height() + 1.0);
}

QTEST_MAIN(RoomTest)
#include "test_room.moc"
