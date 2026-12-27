#include "color_range_bar.h"

#include "theme.h"

#include <QtCore/QtMath>
#include <QtGui/QColor>
#include <QtGui/QLinearGradient>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPaintEvent>
#include <QtGui/QPolygonF>

#include <algorithm>

namespace pictura {

ColorRangeBar::ColorRangeBar(QWidget* parent)
    : QWidget(parent)
{
    setAccessibleName(tr("Hue range"));
    setFixedHeight(44);
    setMinimumWidth(220);
}

QSize ColorRangeBar::sizeHint() const
{
    return {280, 44};
}

void ColorRangeBar::setHueShift(int degrees)
{
    hueShift_ = degrees;
    update();
}

void ColorRangeBar::setBand(const QVector<int>& band)
{
    band_ = band.size() == 4 ? band : QVector<int>();
    describeBand();
    update();
}

void ColorRangeBar::setEditable(bool editable)
{
    editable_ = editable;
    setFocusPolicy(editable ? Qt::StrongFocus : Qt::NoFocus);
    if (!editable_) {
        drag_ = Drag::None;
    }
    update();
}

int ColorRangeBar::wrap(int degree)
{
    return ((degree % 360) + 360) % 360;
}

int ColorRangeBar::rel(int from, int to)
{
    return wrap(to - from);
}

void ColorRangeBar::spans(const QVector<int>& band, int& left, int& width, int& right)
{
    left = rel(band[0], band[1]);
    width = rel(band[1], band[2]);
    right = rel(band[2], band[3]);
}

QVector<int> ColorRangeBar::fromSpans(int a, int left, int width, int right)
{
    return {wrap(a), wrap(a + left), wrap(a + left + width), wrap(a + left + width + right)};
}

int ColorRangeBar::degreeAt(int x) const
{
    const int span = qMax(1, width() - 1);
    return std::clamp(qRound(double(x) * 360.0 / span), 0, 359);
}

int ColorRangeBar::xForDegree(int degree) const
{
    const int span = qMax(1, width() - 1);
    return qRound(double(wrap(degree)) * span / 360.0);
}

int ColorRangeBar::hitHandle(int x) const
{
    if (band_.size() != 4) {
        return -1;
    }
    int best = -1;
    int bestDistance = 7;
    for (int i = 0; i < 4; ++i) {
        const int distance = qAbs(x - xForDegree(band_[i]));
        if (distance < bestDistance) {
            bestDistance = distance;
            best = i;
        }
    }
    if (best >= 0) {
        return best;
    }
    int left = 0, width = 0, right = 0;
    spans(band_, left, width, right);
    const int pos = rel(band_[0], degreeAt(x));
    if (pos < left) {
        return 1;
    }
    if (pos <= left + width) {
        return 4;
    }
    if (pos < left + width + right) {
        return 2;
    }
    return -1;
}

void ColorRangeBar::paintBar(QPainter& p, int y, int height, int shift)
{
    const int w = width();
    QLinearGradient grad(0, 0, w, 0);
    constexpr int kStops = 7;
    for (int i = 0; i <= kStops; ++i) {
        const qreal pos = qreal(i) / kStops;
        int hue = int(pos * 360.0 + shift) % 360;
        if (hue < 0) {
            hue += 360;
        }
        grad.setColorAt(pos, QColor::fromHsv(hue, 255, 255));
    }
    p.fillRect(0, y, w, height, grad);
    p.setPen(QPen(Theme::tokenColor(QStringLiteral("border-input")), 1));
    p.drawRect(0, y, w - 1, height - 1);
}

void ColorRangeBar::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing, true);
    paintBar(p, 0, 14, 0);
    paintBar(p, 16, 14, hueShift_);
    if (band_.size() != 4) {
        return;
    }
    QColor ink = Theme::tokenColor(QStringLiteral("content-body"));
    ink.setAlpha(180);
    QColor outline = Theme::tokenColor(QStringLiteral("surface"));
    outline.setAlpha(220);
    const QColor handle = Theme::tokenColor(
        editable_ ? QStringLiteral("content-body") : QStringLiteral("content-disabled"));
    for (int i = 0; i < 4; ++i) {
        const int x = xForDegree(band_[i]);
        if (hasFocus() && keyboardHandle_ == i + 1) {
            p.setBrush(Qt::NoBrush);
            p.setPen(QPen(handle, 2));
            p.drawRect(x - 6, 31, 12, 12);
        }
        p.setPen(QPen(ink, 1));
        p.drawLine(x, 0, x, 30);
        p.setPen(QPen(outline, 1));
        p.drawLine(x, 0, x, 30);
        p.setBrush(handle);
        p.setPen(QPen(outline, 1));
        if (i == 0 || i == 3) {
            QPolygonF triangle;
            triangle << QPointF(x, 32) << QPointF(x - 4, 42) << QPointF(x + 4, 42);
            p.drawPolygon(triangle);
        } else {
            p.drawRect(x - 2, 32, 4, 10);
        }
    }
}

void ColorRangeBar::mousePressEvent(QMouseEvent* event)
{
    if (!editable_ || band_.size() != 4 || event->button() != Qt::LeftButton) {
        QWidget::mousePressEvent(event);
        return;
    }
    pressDegree_ = degreeAt(int(event->position().x()));
    pressBand_ = band_;
    const bool ctrl = event->modifiers().testFlag(Qt::ControlModifier)
        || event->modifiers().testFlag(Qt::MetaModifier);
    if (ctrl) {
        drag_ = Drag::Recenter;
    } else {
        switch (hitHandle(int(event->position().x()))) {
        case 0: drag_ = Drag::OuterLeft; break;
        case 1: drag_ = Drag::InnerLeft; break;
        case 2: drag_ = Drag::InnerRight; break;
        case 3: drag_ = Drag::OuterRight; break;
        case 4: drag_ = Drag::Move; break;
        default: drag_ = Drag::None; return;
        }
    }
    emit gestureStarted();
    event->accept();
}

void ColorRangeBar::applyDrag(int x)
{
    if (band_.size() != 4 || pressBand_.size() != 4) {
        return;
    }
    adjustBand(drag_, pressBand_, pressDegree_, degreeAt(x));
}

void ColorRangeBar::describeBand()
{
    if (band_.size() != 4) {
        setAccessibleDescription({});
        return;
    }
    const auto selected = keyboardHandle_ == 0 ? tr("Whole band")
        : tr("Handle %1, %2 degrees").arg(keyboardHandle_).arg(band_[keyboardHandle_ - 1]);
    setAccessibleDescription(tr("%1. Hue %2 to %3 degrees. Up and Down select a handle.")
        .arg(selected).arg(band_[1]).arg(band_[2]));
}

void ColorRangeBar::adjustBand(Drag mode, const QVector<int>& initial, int start, int current)
{
    int left = 0, width = 0, right = 0;
    spans(initial, left, width, right);
    int delta = current - start;
    if (delta > 180) {
        delta -= 360;
    } else if (delta < -180) {
        delta += 360;
    }
    // A band must leave at least one degree unclaimed: the codec rejects a
    // full 360-degree span because its end point wraps onto the start.
    constexpr int kMaxSpan = 359;
    QVector<int> next = initial;
    switch (mode) {
    case Drag::Move:
        for (int& v : next) {
            v = wrap(v + delta);
        }
        break;
    case Drag::Recenter: {
        const int mid = wrap(initial[0] + left + width / 2);
        int shift = wrap(current - mid);
        if (shift > 180) {
            shift -= 360;
        }
        for (int& v : next) {
            v = wrap(v + shift);
        }
        break;
    }
    case Drag::OuterLeft: {
        const int maxLeft = std::max(0, kMaxSpan - width - right);
        const int newLeft = std::clamp(left - delta, 0, maxLeft);
        next = fromSpans(initial[1] - newLeft, newLeft, width, right);
        break;
    }
    case Drag::OuterRight: {
        const int maxRight = std::max(0, kMaxSpan - left - width);
        const int newRight = std::clamp(right + delta, 0, maxRight);
        next = fromSpans(initial[0], left, width, newRight);
        break;
    }
    case Drag::InnerLeft: {
        const int maxWidth = std::max(0, kMaxSpan - left - right);
        const int newWidth = std::clamp(width + delta, 0, maxWidth);
        const int b = wrap(initial[2] - newWidth);
        next = fromSpans(b - left, left, newWidth, right);
        break;
    }
    case Drag::InnerRight: {
        const int maxWidth = std::max(0, kMaxSpan - left - right);
        const int newWidth = std::clamp(width + delta, 0, maxWidth);
        next = fromSpans(initial[0], left, newWidth, right);
        break;
    }
    case Drag::None:
        return;
    }
    if (next != band_) {
        band_ = next;
        describeBand();
        emit bandChanged(band_);
        update();
    }
}

void ColorRangeBar::mouseMoveEvent(QMouseEvent* event)
{
    if (drag_ != Drag::None) {
        applyDrag(int(event->position().x()));
        event->accept();
        return;
    }
    QWidget::mouseMoveEvent(event);
}

void ColorRangeBar::mouseReleaseEvent(QMouseEvent* event)
{
    if (drag_ != Drag::None && event->button() == Qt::LeftButton) {
        drag_ = Drag::None;
        emit gestureEnded();
        event->accept();
        return;
    }
    QWidget::mouseReleaseEvent(event);
}

} // namespace pictura

#include "moc_color_range_bar.cpp"
