#pragma once

// PoseView：立绘渲染 + 程序化动效（docs/PRESENTATION.md §2）。
//
// 前提：92 张立绘已统一为 256x256（VP8X），画布尺寸完全一致。
// 因此控件尺寸**固定**为 kPetWindowSize，切换姿态不再触发窗口 resize；
// 所有动效只作用在「内容层」（缩放 / 旋转 / 位移 / 透明度），不会出现窗口抖动或残影。
//
// 另一条独立的显示通道：**桌面贴边**（docs/PRESENTATION.md §3.1）。窗口贴合屏幕某条边框时，
// 立绘换成该方向的「探头」立绘，并把可见内容贴齐对应边框；状态机的常规姿态照常记录、暂不显示，
// 离开边框后立即恢复。

#include "common/PetVisuals.h"
#include "core/DesktopEdge.h"
#include "core/PetTypes.h"

#include <QElapsedTimer>
#include <QHash>
#include <QPixmap>
#include <QPointF>
#include <QRectF>
#include <QString>
#include <QVector>
#include <QWidget>

class QEnterEvent;
class QTimer;

namespace whalepet {

class PoseLibrary;

class PoseView : public QWidget {
    Q_OBJECT
public:
    explicit PoseView(QWidget *parent = nullptr);

    // 注入立绘库（惰性预载）；缺省时退化为「按需即时加载单张」
    void setLibrary(PoseLibrary *library);

    // 无过渡直接落图：首帧、兜底、单测用
    bool setPoseImmediate(const QString &poseKey);
    // 带「下压 → 换图 → 弹起」过渡遮断的姿态切换
    // 同一姿态重复调用不会重启动画（状态机每 tick 都会推同一个 pose）
    bool setPose(const QString &poseKey);

    QString poseName() const { return m_poseName; }   // 当前目标（请求）姿态
    bool hasPose() const { return !m_render.isNull(); }
    const QPixmap &pixmap() const { return m_render; }

    // ---- 交互 ----
    // 分区命中：仅内容矩形内有效，按高度比例划分 头 / 肚 / 尾（见 PetVisuals.h）
    core::Zone zoneAt(const QPoint &widgetPos) const;
    bool containsContent(const QPoint &widgetPos) const;

    // 拖拽：摇摆目标按累计水平位移插值；松手按瞬时速度做惯性滑行 + 旋转回正
    void beginDrag();
    void dragMove(const QPoint &deltaFromPress);
    void endDrag(const QPointF &velocityPxPerSec);
    // 单击即时反馈：快速缩放回弹 + 位移
    void clickFeedback();

    // EX9：悬停微反应。光标进入**立绘内容区**时轻微抬起（kHoverLift），离开平滑回落；
    // 不换立绘、不发声、不计交互。透明留白由调用方（本类的 enterEvent）过滤。
    void setHovered(bool hovered);
    bool hovered() const { return m_hoverTargetLift > 0.0; }
    // 诊断/单测：当前悬停缩放系数（1.0 = 无悬停）
    qreal hoverScaleFactor() const;

    // 特效（由 Presenter 依语义结果触发；自带 500ms 强制间隔，见 kFxMinGapMs）
    void playFx(core::Fx fx);

    // ---- 随机闪现（EX6，docs/PRESENTATION.md §3.2）----
    // 启动一次「消失 → 位移 → 出现」：中点缩到最小且**完全透明**，窗口位移由宿主在
    // flashMidpointReached() 里执行（帧进度驱动，不靠开始时机隐式决定）。
    // 与 setPose 的过渡遮断互不干扰：闪现不改变姿态，也不抢占 m_poseName。
    void startFlash();
    bool flashActive() const { return m_flashStartMs >= 0; }

    // ---- 桌面贴边（docs/PRESENTATION.md §3.1）----
    // 由 PetWindow 判定「窗口贴合了屏幕的哪条边框」后下发：
    //   - None：不贴边，按常规居中方式绘制当前姿态；
    //   - Left / Right：换成对应方向的探头立绘，并把立绘的
    //     **可见内容**贴齐窗口的同侧边框（透明留白不参与贴合，否则会与边框留出空档）。
    // 2026-11-14 起不再支持上下边框：那张「倒向探头」素材无法承载交互反馈，
    // 上下方向回到常规绘制路径（点击回弹 / 悬停 / 换姿态全部照常）。
    // 切换是**立即**的（不走过渡遮断）。贴边期间：
    //   - 状态机下发的姿态照常记录（写入 m_poseName / m_render），只是暂不显示，
    //     因此离开边框后立绘立即回到「此刻应有的姿态」，不会停留在探头图；
    //   - **拖动立绘不生效**（见 setPose）：鼠标拖到边框附近时保持探头立绘，
    //     不会被拖动中的 pick-up 替换。
    void setEdgeAttachment(core::DesktopEdge edge);
    core::DesktopEdge edgeAttachment() const { return m_edge; }

    // 诊断/单测：当前存活粒子数
    int particleCount() const { return m_particles.size(); }

    // ---- EX12：帧定时器唤醒统计（A2 的取证手段，指标 M16）----
    // 用途：把「40ms 空闲档 = 25 次/秒唤醒」从推测变成可测数字，
    // 也用于验证「窗口隐藏时停表」确实生效（隐藏期间 frames 不再增长）。
    struct FrameStats {
        quint64 frames = 0;       // onFrame 执行次数
        quint64 activeFrames = 0; // 处于 16ms 动效档的帧数
        quint64 idleFrames = 0;   // 处于 40ms 空闲档的帧数
        qint64 lastGapUs = 0;     // 相邻两帧的实际间隔
        qint64 maxGapUs = 0;
    };
    const FrameStats &frameStats() const { return m_frameStats; }
    void resetFrameStats() { m_frameStats = FrameStats{}; }
    bool frameTimerActive() const;

    // ---- P6 设置项 ----
    // 立绘显示边长（逻辑像素，SETTINGS.md pose_size）；变更立即 resize 画布并按新尺寸重采样当前立绘。
    void setDisplaySize(int px);
    int displaySize() const { return m_displaySize; }

    // particles_enabled：关闭后不再生成新粒子，并清空存量（现有动效立即消失）
    void setParticlesEnabled(bool enabled);
    bool particlesEnabled() const { return m_particlesEnabled; }

    // drag_inertia：关闭后松手不做惯性滑行
    void setDragInertiaEnabled(bool enabled);
    bool dragInertiaEnabled() const { return m_dragInertiaEnabled; }

    static constexpr int kMinDisplaySize = 96;
    static constexpr int kMaxDisplaySize = 320;

    QSize sizeHint() const override;
    QSize minimumSizeHint() const override;

signals:
    // 闪现进度过半（画面最不可见的那一帧；每帧轮询、单次闪现只发一次）：宿主在此刻 move()。
    void flashMidpointReached();

protected:
    void paintEvent(QPaintEvent *event) override;
    // EX9：悬停判定（进入时只认立绘内容区，透明留白不触发微反应）
    void enterEvent(QEnterEvent *event) override;
    void leaveEvent(QEvent *event) override;
    // EX12（A2）：隐藏时停表——不可见期间的重绘是纯浪费（对齐 docs/ROOM.md 的 RoomStage 做法）
    void hideEvent(QHideEvent *event) override;
    void showEvent(QShowEvent *event) override;

private:
    struct Particle {
        QPointF pos;
        QPointF vel;        // px/ms
        qreal size = 6.0;
        qreal rot = 0.0;
        qreal rotVel = 0.0; // 度/ms
        int ageMs = 0;
        int lifeMs = 900;
        core::Fx kind = core::Fx::None;
    };

    // 内容几何：固定居中基准矩形（不含任何动效），命中与绘制共用
    QRectF baseContentRect() const;

    // 把 pose 解析并预缩放为可绘制位图；成功时写入 out（不改动当前画面）
    bool resolvePixmap(const QString &poseKey, QPixmap &out);
    void applyPixmap(const QString &poseKey);
    void startTransition(const QString &poseKey);

    // ---- 桌面贴边 ----
    // 取原始（未缩放）立绘：先查立绘库，未就绪则按需即时加载并回填库缓存；
    // 加载一律经 PoseImageLoader 严格校验（后缀白名单 + 尺寸必须 256x256）；失败返回空图
    QPixmap loadSourcePixmap(const QString &poseKey) const;
    // 可见内容包围盒（按源图归一化到 0..1），带缓存；全透明/加载失败回落为整幅画布
    QRectF contentBBox(const QString &poseKey);
    // 换图 + 重算贴合位置（贴边方向变化 / 显示尺寸变化时调用）
    void refreshEdgePixmap();
    // 依据可见内容包围盒，算出贴边立绘在窗口坐标下的绘制矩形
    void layoutEdge();
    // 贴边绘制：仅保留呼吸缩放，且以**贴合边**为锚点，避免立绘离开边框
    void paintEdge(QPainter &painter, qint64 nowMs) const;
    QPointF edgeAnchor() const;

    void onFrame();
    void updateTimerInterval();
    bool dynamicsActive() const;

    void stepDragSway(qint64 dtMs);
    void stepGlide(qint64 dtMs);
    void stepParticles(qint64 dtMs);
    void spawnParticles(core::Fx fx);
    void removeParticlesOfKind(core::Fx fx);

    // 当前帧的内容变换（呼吸 × 过渡 × 点击反馈 + 位移 + 旋转）
    qreal frameScale(qint64 nowMs) const;
    // 当前帧的不透明度（仅闪现期间 < 1.0；中点恰好为 0，即「最不可见的那一帧」）
    qreal frameAlpha(qint64 nowMs) const;
    QPointF frameOffset(qint64 nowMs) const;
    qreal frameRotationDeg() const;

    void paintParticles(QPainter &painter) const;
    void paintShape(QPainter &painter, const Particle &p) const;

    PoseLibrary *m_library = nullptr;

    int m_displaySize = kPetDisplaySize; // 当前立绘显示边长（可经设置调整）
    bool m_particlesEnabled = true;      // 粒子/特效开关
    bool m_dragInertiaEnabled = true;    // 拖拽惯性开关

    QPixmap m_render;              // 已预缩放到 m_displaySize 的立绘（当前画面）
    QPixmap m_staged;              // 过渡中待换上的下一张（进度过半才生效）
    QString m_poseName;            // 目标姿态（状态机语义）
    QString m_displayedPose;       // 已真正换上的姿态

    FrameStats m_frameStats;

    QTimer *m_timer = nullptr;
    QElapsedTimer m_clock;
    qint64 m_lastFrameMs = 0;

    // 过渡遮断
    qint64 m_transitionStartMs = -1;
    qint64 m_transitionMs = kTransitionMs;

    // 点击反馈
    qint64 m_clickStartMs = -1;
    // EX9 悬停微反应：起点抬升量 → 目标抬升量的线性过渡
    qreal m_hoverFromLift = 0.0;
    qreal m_hoverTargetLift = 0.0;
    qint64 m_hoverStartMs = -1;

    // 随机闪现（EX6）：起始时刻 + 中点信号只发一次的标记
    qint64 m_flashStartMs = -1;
    bool m_flashMidpointEmitted = false;

    // 呼吸
    qint64 m_breathPhaseMs = 0;

    // 拖拽摇摆
    bool m_dragging = false;
    qreal m_swayDeg = 0.0;
    qreal m_swayTargetDeg = 0.0;

    // 松手惯性（sin 脉冲：滑出 → 弹回）
    QPointF m_glideDir;            // 单位方向
    qreal m_glideAmpPx = 0.0;      // 最大位移
    qint64 m_glideElapsedMs = 0;

    QVector<Particle> m_particles;
    qint64 m_lastFxMs = -1;   // 上次成功触发特效的时刻（m_clock 基准），用于强制最小间隔

    // ---- 桌面贴边 ----
    core::DesktopEdge m_edge = core::DesktopEdge::None; // 当前贴合边框（None = 不贴边）
    QString m_edgePose;          // 当前贴边姿态（缓存用）
    QPixmap m_edgeRender;        // 已按显示尺寸缩放的贴边立绘
    QRectF m_edgeRect;           // 贴边立绘在窗口坐标下的绘制矩形（含透明留白）
    QHash<QString, QRectF> m_contentBBoxCache; // pose → 可见内容包围盒（归一化）。
                                               // **不参与** PoseLibrary 的像素 LRU：条目是归一化
                                               // 矩形（与显示尺寸无关），实际最多 4 条（仅贴边
                                               // peek 族会走到），逐出收益可忽略、风险不值得。
};

} // namespace whalepet
