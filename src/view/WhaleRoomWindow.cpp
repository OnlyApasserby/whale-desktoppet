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

    if (!m_sheet.load(QString::fromLatin1(kSheetPath))) {
        m_loadError = QStringLiteral("角色图集加载失败：%1").arg(QString::fromLatin1(kSheetPath));
        qWarning() << "[WhaleRoomWindow]" << m_loadError;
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
    QDialog::hideEvent(event);
}

} // namespace whalepet
