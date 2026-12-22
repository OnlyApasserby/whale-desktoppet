#pragma once

// 鲸鱼娘的房间（EX11）：一张固定卧室背景 + 一个可拖拽的角色雪碧图。
//
// 边界：
//   * **不产生收益**：不调用任何结算 / 成就 / 养成接口，关闭即结束；
//   * 几何规则全部委托 core::RoomStage（零 Qt，可单测）：拖拽落点必须夹在可行走梯形内；
//   * 逐帧动画的帧索引委托 core::SpriteClip；本类只做「裁格子 + 绘制 + 鼠标」；
//   * 外观取值：房间与角色都是美术资源（assets/room/），本类不写任何颜色字面量、
//     不改 default.qss / project.qss。
//
// 资源：
//   :/room/bedroom.webp          2848×1490（已裁掉生成水印）
//   :/room/jinglan-spritesheet.png  1536×2288，8 列 × 11 行，单格 192×208，透明 PNG

#include "core/RoomStage.h"

#include <QDialog>
#include <QElapsedTimer>
#include <QPixmap>
#include <QPointF>
#include <QString>

class QTimer;

namespace whalepet {

class WhaleRoomWindow : public QDialog {
    Q_OBJECT
public:
    explicit WhaleRoomWindow(QWidget *parent = nullptr);

    // 舞台几何（尺寸显式计算，见 docs/mapinit.md 的同源口径）
    static int cellWidth() { return 192; }
    static int cellHeight() { return 208; }
    static int windowWidth() { return 960; }
    static int windowHeight() { return 502; }

    // 角色脚底坐标（归一化 [0,1]）
    QPointF feetNormalized() const { return QPointF(m_feet.x, m_feet.y); }
    void setFeetNormalized(const QPointF &feet); // 内部夹取到可行走区

    // 角色绘制矩形（像素，窗口坐标）
    QRectF characterRect() const;

    const core::RoomStageConfig &stageConfig() const { return m_stage; }
    bool dragging() const { return m_dragging; }

    // 当前显示的帧（诊断 / 单测用）
    int currentFrameColumn() const;

    // ---- EX13/O4：图集空闲释放（docs/ROADMAP-EX13.md §1.3）----
    // 关闭只是隐藏（WA_DeleteOnClose=false，生命周期由插件持有），因此图集若不显式释放
    // 会一直常驻（1536×2288 RGBA ≈14 MiB）——这是空载内存基线最容易被打破的场景。
    // 策略：隐藏后由**单次**定时器周期性检查，累计不可见达阈值且仍不可见才释放；
    //       释放只针对图集，背景（已缩放到 960×502）保留。
    static constexpr qint64 kIdleReleaseAfterMs = 5LL * 60 * 1000; // 不可见累计阈值
    static constexpr int kIdleCheckMs = 10 * 1000;                // 检查节拍（单次定时器，非活跃期不唤醒）

    bool sheetLoaded() const { return !m_sheet.isNull(); }
    // 当前常驻位图估算（ARGB32 理论下限，字节）
    qint64 approxResidentBytes() const;
    // 阈值可注入：单测缩短到毫秒级，正常运行走默认 5 分钟
    void setIdleReleaseAfterMs(qint64 ms);
    qint64 idleReleaseAfterMs() const { return m_idleReleaseAfterMs; }
    // 立即执行一次判定（单测用；正常路径由 m_idleReleaseTimer 驱动）
    void runIdleReleaseCheckNow();

protected:
    void paintEvent(QPaintEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void showEvent(QShowEvent *event) override;
    void hideEvent(QHideEvent *event) override;

private:
    void loadResources();
    void loadSpritesheet();
    void advance(int elapsedMs);
    void onIdleReleaseTick();
    void releaseSpritesheet();

    core::RoomStageConfig m_stage;
    QPixmap m_background;   // 已缩放到窗口尺寸
    QPixmap m_sheet;        // 原始图集（裁格子时用）
    QString m_loadError;    // 资源缺失时的可读原因（只用于日志，不弹窗）

    core::RoomPoint m_feet {0.80, 0.930};

    bool m_dragging = false;
    QPointF m_dragOffsetPx; // 按下点相对「脚底像素点」的偏移
    bool m_hovering = false;

    QTimer *m_timer = nullptr;
    long long m_elapsedMs = 0;

    QTimer *m_idleReleaseTimer = nullptr; // EX13/O4：隐藏后的单次检查定时器（不可见期之外不运行）
    QElapsedTimer m_hiddenClock;          // 单调钟：累计不可见时长
    qint64 m_idleReleaseAfterMs = kIdleReleaseAfterMs;
};

} // namespace whalepet
