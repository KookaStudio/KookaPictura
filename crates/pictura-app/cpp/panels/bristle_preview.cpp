#include "bristle_preview.h"

#include "theme.h"

#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>

#include <algorithm>
#include <cmath>

namespace pictura {

namespace {

constexpr double kOpeningYaw = 25.0;
constexpr double kOpeningPitch = 15.0;
constexpr double kDegreesPerPixel = 1.0;
constexpr double kKeyStep = 10.0;
constexpr std::size_t kFloatsPerStrand = 8;

} // namespace

BristlePreview::BristlePreview(QWidget* parent)
    : QWidget(parent)
    , yaw_(kOpeningYaw)
    , pitch_(kOpeningPitch)
{
    setObjectName(QStringLiteral("brushBristlePreview"));
    setAccessibleName(tr("Bristle brush preview"));
    setToolTip(tr("Drag to turn the brush; double-click to reset the view"));
    setFocusPolicy(Qt::StrongFocus);
    setCursor(Qt::OpenHandCursor);
    setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Fixed);
}

QSize BristlePreview::sizeHint() const
{
    return {Theme::scaled(120), Theme::scaled(110)};
}

void BristlePreview::setTip(const PaintTip& tip)
{
    tip_ = tip;
    update();
}

void BristlePreview::setView(double yaw, double pitch)
{
    yaw = std::fmod(yaw, 360.0);
    if (yaw < 0.0) {
        yaw += 360.0;
    }
    pitch = std::clamp(pitch, -90.0, 90.0);
    if (yaw != yaw_ || pitch != pitch_) {
        yaw_ = yaw;
        pitch_ = pitch;
        update();
    }
}

void BristlePreview::keyPressEvent(QKeyEvent* event)
{
    switch (event->key()) {
    case Qt::Key_Left:
        setView(yaw_ - kKeyStep, pitch_);
        break;
    case Qt::Key_Right:
        setView(yaw_ + kKeyStep, pitch_);
        break;
    case Qt::Key_Up:
        setView(yaw_, pitch_ + kKeyStep);
        break;
    case Qt::Key_Down:
        setView(yaw_, pitch_ - kKeyStep);
        break;
    case Qt::Key_Home:
        setView(kOpeningYaw, kOpeningPitch);
        break;
    default:
        QWidget::keyPressEvent(event);
    }
}

void BristlePreview::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    dragging_ = true;
    last_ = event->position();
    setCursor(Qt::ClosedHandCursor);
}

void BristlePreview::mouseMoveEvent(QMouseEvent* event)
{
    if (!dragging_) {
        return;
    }
    const QPointF moved = event->position() - last_;
    last_ = event->position();
    setView(yaw_ + moved.x() * kDegreesPerPixel, pitch_ - moved.y() * kDegreesPerPixel);
}

void BristlePreview::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton && dragging_) {
        dragging_ = false;
        setCursor(Qt::OpenHandCursor);
    }
}

void BristlePreview::mouseDoubleClickEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        setView(kOpeningYaw, kOpeningPitch);
    }
}

void BristlePreview::paintEvent(QPaintEvent*)
{
    if (!tip_) {
        return;
    }
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    QColor ink = Theme::tokenColor(QStringLiteral("icon"));
    if (!ink.isValid()) {
        ink = palette().color(QPalette::WindowText);
    }
    const double scale = std::min(width(), height()) * 0.5 - 2.0;
    const QPointF centre = QRectF(rect()).center();
    const ::rust::Vec<float> strands = bristle_preview(*tip_, yaw_, pitch_);
    for (std::size_t i = 0; i + kFloatsPerStrand <= strands.size(); i += kFloatsPerStrand) {
        const auto at = [&](std::size_t k) {
            return centre + QPointF(strands[i + k], strands[i + k + 1]) * scale;
        };
        QPainterPath path(at(0));
        path.quadTo(at(2), at(4));
        // The back of the head fades, so the turn reads as depth.
        ink.setAlphaF(0.35f + 0.65f * strands[i + 7]);
        painter.setPen(QPen(ink, std::max(1.0, strands[i + 6] * 2.0 * scale), Qt::SolidLine,
                            Qt::RoundCap));
        painter.drawPath(path);
    }
    if (hasFocus()) {
        painter.setBrush(Qt::NoBrush);
        painter.setPen(palette().color(QPalette::Highlight));
        painter.drawRect(rect().adjusted(0, 0, -1, -1));
    }
}

} // namespace pictura

#include "moc_bristle_preview.cpp"
