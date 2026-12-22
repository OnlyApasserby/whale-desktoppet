#include "view/WhaleRoomWindow.h"

#include "core/SpriteClip.h"

#include <QDebug>
#include <QHideEvent>
#include <QMouseEvent>
#include <QPainter>
#include <QShowEvent>
#include <QTimer>

namespace whalepet {
namespace {

// 待机动画：素材 manifest.json 的 idle 行（第 0 行，6 帧）
const int kIdleDurationsMs[] = {280, 110, 110, 140, 140, 320};

const char *const kBackgroundPath = ":/room/bedroom.webp";
const char *const kSheetPath = ":/room/jinglan-spritesheet.png";

// 帧推进节拍（40ms ≈ 25fps，与 PoseView 空闲档一致；不是常驻动画，窗口隐藏即停表）
constexpr int kFrameTickMs = 40;

} // namespace

WhaleRoomWindow::WhaleRoomWindow(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle(QStringLiteral("鲸鱼娘的房间"));
    setModal(false);
    setFixedSize(windowWidth(), windowHeight());
    setMouseTracking(true);
    // 顶层窗口：不设父窗口的 QDialog 在关闭时隐藏而非销毁（由插件持有生命周期）
    setAttribute(Qt::WA_DeleteOnClose, false);

    loadResources();

    m_timer = new QTimer(this);
    m_timer->setInterval(kFrameTickMs);
    connect(m_timer, &QTimer::timeout, this, [this] { advance(kFrameTickMs); });

    // EX13/O4：图集空闲释放的检查定时器。**单次 + 只在隐藏期启动**，
    // 因此可见状态下它不产生任何唤醒（M16 口径不变）。
    m_idleReleaseTimer = new QTimer(this);
    m_idleReleaseTimer->setSingleShot(true);
    m_idleReleaseTimer->setInterval(kIdleCheckMs);
    connect(m_idleReleaseTimer, &QTimer::timeout, this, &WhaleRoomWindow::onIdleReleaseTick);

    m_feet = core::roomStageClampFeet(m_stage, m_feet);
}

void WhaleRoomWindow::loadResources()
{
    if (!m_background.load(QString::fromLatin1(kBackgroundPath))) {
        m_loadError = QStringLiteral("房间背景加载失败：%1").arg(QString::fromLatin1(kBackgroundPath));
        qWarning() << "[WhaleRoomWindow]" << m_loadError;
    } else {
        // 源图 2848×1490 → 窗口 960×502：只缩放一次，避免每帧重采样
        m_background = m_background.scaled(size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    }

    loadSpritesheet();
}

void WhaleRoomWindow::loadSpritesheet()
{
    // EX13/O4：可重复调用 —— 空闲释放后再次打开房间时由 showEvent 触发重载。
    // 失败时把 m_sheet 置空（保持「未加载」语义，下次 show 会再试），并留下可读原因。
    if (!m_sheet.load(QString::fromLatin1(kSheetPath))) {
        m_loadError = QStringLiteral("角色图集加载失败：%1").arg(QString::fromLatin1(kSheetPath));
        qWarning() << "[WhaleRoomWindow]" << m_loadError;
        m_sheet = QPixmap();
    }
}

qint64 WhaleRoomWindow::approxResidentBytes() const
{
    // ARGB32 理论下限（w*h*4），与 PoseLibrary::residentBytes 同一口径。
    qint64 total = 0;
    if (!m_background.isNull()) {
        total += static_cast<qint64>(m_background.width()) * m_background.height() * 4;
    }
    if (!m_sheet.isNull()) {
        total += static_cast<qint64>(m_sheet.width()) * m_sheet.height() * 4;
    }
    return total;
}

void WhaleRoomWindow::setIdleReleaseAfterMs(qint64 ms)
{
    if (ms >= 0) {
        m_idleReleaseAfterMs = ms;
    }
}

QRectF WhaleRoomWindow::characterRect() const
{
    const core::RoomRect r = core::roomStageCharacterRect(m_stage, m_feet);
    return QRectF(r.x * width(), r.y * height(), r.w * width(), r.h * height());
}

void WhaleRoomWindow::setFeetNormalized(const QPointF &feet)
{
    core::RoomPoint p;
    p.x = feet.x();
    p.y = feet.y();
    m_feet = core::roomStageClampFeet(m_stage, p);
    update();
}

int WhaleRoomWindow::currentFrameColumn() const
{
    core::SpriteClip clip;
    clip.row = 0;
    clip.firstFrame = 0;
    clip.frameCount = 6;
    clip.durationsMs = kIdleDurationsMs;
    return core::spriteClipColumn(clip, m_elapsedMs);
}

void WhaleRoomWindow::advance(int elapsedMs)
{
    m_elapsedMs += elapsedMs;
    update();
}

void WhaleRoomWindow::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);
    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    if (!m_background.isNull()) {
        painter.drawPixmap(rect(), m_background);
    }

    if (m_sheet.isNull()) {
        return;
    }

    // 从图集裁出当前帧（第 0 行 = 待机），再缩放到目标矩形
    const int column = currentFrameColumn();
    const int cw = cellWidth();
    const int ch = cellHeight();
    const QRect source(column * cw, 0, cw, ch);
    if (!m_sheet.rect().contains(source)) {
        return;
    }
    painter.drawPixmap(characterRect(), m_sheet, source);
}

void WhaleRoomWindow::mousePressEvent(QMouseEvent *event)
{
    if (event->button() != Qt::LeftButton) {
        QDialog::mousePressEvent(event);
        return;
    }

    const QPointF pos = event->position();
    if (!characterRect().contains(pos)) {
        QDialog::mousePressEvent(event);
        return;
    }

    m_dragging = true;
    const QPointF feetPx(m_feet.x * width(), m_feet.y * height());
    m_dragOffsetPx = pos - feetPx;
    setCursor(Qt::ClosedHandCursor);
    event->accept();
}

void WhaleRoomWindow::mouseMoveEvent(QMouseEvent *event)
{
    const QPointF pos = event->position();

    if (!m_dragging) {
        const bool hit = characterRect().contains(pos);
        if (hit != m_hovering) {
            m_hovering = hit;
            setCursor(hit ? Qt::OpenHandCursor : Qt::ArrowCursor);
        }
        QDialog::mouseMoveEvent(event);
        return;
    }

    // 期望脚底点 = 当前光标 - 按下时的偏移；随后由 core 夹进可行走梯形
    const QPointF feetPx = pos - m_dragOffsetPx;
    core::RoomPoint desired;
    desired.x = feetPx.x() / static_cast<double>(width());
    desired.y = feetPx.y() / static_cast<double>(height());
    m_feet = core::roomStageClampFeet(m_stage, desired);
    update();
    event->accept();
}

void WhaleRoomWindow::mouseReleaseEvent(QMouseEvent *event)
{
    if (m_dragging && event->button() == Qt::LeftButton) {
        m_dragging = false;
        setCursor(m_hovering ? Qt::OpenHandCursor : Qt::ArrowCursor);
        event->accept();
        return;
    }
    QDialog::mouseReleaseEvent(event);
}

void WhaleRoomWindow::showEvent(QShowEvent *event)
{
    QDialog::showEvent(event);
    // EX13/O4：重开时若图集已被空闲释放，先重载再绘制（否则 paintEvent 只画背景）。
    if (m_sheet.isNull()) {
        loadSpritesheet();
    }
    if (m_idleReleaseTimer != nullptr) {
        m_idleReleaseTimer->stop(); // 可见期间不需要检查
    }
    m_feet = core::roomStageClampFeet(m_stage, m_feet);
    if (m_timer != nullptr && !m_timer->isActive()) {
        m_timer->start();
    }
    update();
}

void WhaleRoomWindow::hideEvent(QHideEvent *event)
{
    // 隐藏即停表：窗口不可见时不做无谓重绘（保护空闲 CPU 基线）
    if (m_timer != nullptr) {
        m_timer->stop();
    }
    m_dragging = false;
    // EX13/O4：开始累计不可见时长，并启动单次检查定时器。
    // 不可见期间只有这一处低频唤醒（默认 10s 一次检查，满 5 分钟才释放）。
    m_hiddenClock.start();
    if (m_idleReleaseTimer != nullptr) {
        m_idleReleaseTimer->start(kIdleCheckMs);
    }
    QDialog::hideEvent(event);
}

void WhaleRoomWindow::onIdleReleaseTick()
{
    if (isVisible()) {
        return; // 已重新打开：不再需要释放
    }
    const qint64 hiddenMs = m_hiddenClock.isValid() ? m_hiddenClock.elapsed() : 0;
    if (hiddenMs < m_idleReleaseAfterMs) {
        // 未到阈值：按剩余时间续排（仍是单次定时器，不引入常驻节拍）
        const qint64 remain = m_idleReleaseAfterMs - hiddenMs;
        m_idleReleaseTimer->start(static_cast<int>(qMin<qint64>(remain, kIdleCheckMs)));
        return;
    }
    // 清扫延后到下一轮事件循环：不在定时器回调里同步做释放
    QTimer::singleShot(0, this, [this] { releaseSpritesheet(); });
}

void WhaleRoomWindow::runIdleReleaseCheckNow()
{
    // 单测入口：跳过定时器直接判定一次（阈值由 setIdleReleaseAfterMs 注入）。
    if (isVisible()) {
        return;
    }
    const qint64 hiddenMs = m_hiddenClock.isValid() ? m_hiddenClock.elapsed() : 0;
    if (hiddenMs >= m_idleReleaseAfterMs) {
        releaseSpritesheet();
    }
}

void WhaleRoomWindow::releaseSpritesheet()
{
    if (m_sheet.isNull()) {
        return;
    }
    m_sheet = QPixmap();
    qInfo() << "[WhaleRoomWindow] 空闲释放角色图集（1536×2288，≈14 MiB）；下次打开时重新加载";
    update();
}

} // namespace whalepet
