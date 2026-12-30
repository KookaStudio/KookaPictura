// The colour field and ramp shared by the Color Picker and the Color panel.

#include "color_picker_dialog.h"

#include "color_picker_math.h"
#include "icons.h"
#include "preferences.h"

#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QResizeEvent>

namespace pictura {

namespace {

/// Photoshop's field is 256x256 logical pixels.
constexpr int kPlaneSize = 256;
/// Width of the ramp's colour strip, excluding the arrow gutters.
constexpr int kRampWidth = 19;
/// Gutter either side of the strip, where the arrow markers are drawn.
constexpr int kRampGutter = 7;

// -- axis mapping -----------------------------------------------------------
//
//   axis   ramp          field X       field Y (top -> bottom)
//   ----   -----------   -----------   ---------------------
//   H      hue           saturation    brightness  100 -> 0
//   S      saturation    hue           brightness  100 -> 0
//   B      brightness    hue           saturation  100 -> 0
//   R      red           blue          green       255 -> 0
//   G      green         blue          red         255 -> 0
//   B      blue          red           green       255 -> 0

QColor planeColorAt(ColorAxis axis, int h, int s, int v, double x, double y)
{
    const auto to255 = [](double t) { return int(qBound(0.0, t, 1.0) * 255.0 + 0.5); };
    const auto to359 = [](double t) { return int(qBound(0.0, t, 1.0) * 359.0 + 0.5); };
    const QColor base = QColor::fromHsv(h, s, v);

    switch (axis) {
    case ColorAxis::Hue:
        return QColor::fromHsv(h, to255(x), to255(1.0 - y));
    case ColorAxis::Saturation:
        return QColor::fromHsv(to359(x), s, to255(1.0 - y));
    case ColorAxis::Brightness:
        return QColor::fromHsv(to359(x), to255(1.0 - y), v);
    case ColorAxis::Red:
        return QColor(base.red(), to255(1.0 - y), to255(x));
    case ColorAxis::Green:
        return QColor(to255(1.0 - y), base.green(), to255(x));
    case ColorAxis::Blue:
        return QColor(to255(x), to255(1.0 - y), base.blue());
    }
    return base;
}

QPointF planePosFor(ColorAxis axis, int h, int s, int v)
{
    const QColor c = QColor::fromHsv(h, s, v);
    switch (axis) {
    case ColorAxis::Hue:
        return {s / 255.0, 1.0 - v / 255.0};
    case ColorAxis::Saturation:
        return {h / 359.0, 1.0 - v / 255.0};
    case ColorAxis::Brightness:
        return {h / 359.0, 1.0 - s / 255.0};
    case ColorAxis::Red:
        return {c.blue() / 255.0, 1.0 - c.green() / 255.0};
    case ColorAxis::Green:
        return {c.blue() / 255.0, 1.0 - c.red() / 255.0};
    case ColorAxis::Blue:
        return {c.red() / 255.0, 1.0 - c.green() / 255.0};
    }
    return {0.0, 0.0};
}

/// Colour along the ramp. `t` is 0 at the bottom, 1 at the top. The hue ramp
/// runs red -> magenta -> blue -> cyan -> green -> yellow -> red downward.
QColor rampColorAt(ColorAxis axis, int h, int s, int v, double t)
{
    const auto to255 = [](double x) { return int(qBound(0.0, x, 1.0) * 255.0 + 0.5); };
    const QColor c = QColor::fromHsv(h, s, v);

    switch (axis) {
    case ColorAxis::Hue:
        return QColor::fromHsv(int(qBound(0.0, t, 1.0) * 359.0 + 0.5), 255, 255);
    case ColorAxis::Saturation:
        return QColor::fromHsv(h, to255(t), v);
    case ColorAxis::Brightness:
        return QColor::fromHsv(h, s, to255(t));
    case ColorAxis::Red:
        return QColor(to255(t), c.green(), c.blue());
    case ColorAxis::Green:
        return QColor(c.red(), to255(t), c.blue());
    case ColorAxis::Blue:
        return QColor(c.red(), c.green(), to255(t));
    }
    return c;
}

double rampPosFor(ColorAxis axis, int h, int s, int v)
{
    const QColor c = QColor::fromHsv(h, s, v);
    switch (axis) {
    case ColorAxis::Hue:
        return h / 359.0;
    case ColorAxis::Saturation:
        return s / 255.0;
    case ColorAxis::Brightness:
        return v / 255.0;
    case ColorAxis::Red:
        return c.red() / 255.0;
    case ColorAxis::Green:
        return c.green() / 255.0;
    case ColorAxis::Blue:
        return c.blue() / 255.0;
    }
    return 0.0;
}

int planeCacheKey(ColorAxis axis, int h, int s, int v)
{
    const QColor c = QColor::fromHsv(h, s, v);
    switch (axis) {
    case ColorAxis::Hue:
        return h;
    case ColorAxis::Saturation:
        return s;
    case ColorAxis::Brightness:
        return v;
    case ColorAxis::Red:
        return c.red();
    case ColorAxis::Green:
        return c.green();
    case ColorAxis::Blue:
        return c.blue();
    }
    return 0;
}

/// Convert to HSV while keeping `h` when the colour is achromatic.
void drawPlaneMarker(QPainter& p, const QPointF& pos)
{
    p.setBrush(Qt::NoBrush);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setPen(QPen(QColor(0, 0, 0, 190), 1.0));
    p.drawEllipse(pos, 5.5, 5.5);
    p.setPen(QPen(QColor(255, 255, 255, 230), 1.5));
    p.drawEllipse(pos, 4.5, 4.5);
}

} // namespace

// ===========================================================================
// ColorPlane
// ===========================================================================

ColorPlane::ColorPlane(QWidget* parent)
    : QWidget(parent)
{
    // The field's pointer is the ring the field paints at the current colour,
    // not the platform crosshair ("target") cursor.
    const QCursor fieldCursor = pictura::cursor(QStringLiteral("cursor.colorPickerField"), 12, 12);
    setCursor(fieldCursor.pixmap().isNull() ? pictura::cursor(Qt::CrossCursor) : fieldCursor);
    // Flexible so the inline picker in the Color panel can shrink to the dock;
    // the dialog gives it its 256px sizeHint.
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(tr("Color field"));
    setMinimumSize(120, 120);
    setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
}

QSize ColorPlane::sizeHint() const
{
    return QSize(kPlaneSize, kPlaneSize);
}

void ColorPlane::setAxis(ColorAxis axis)
{
    if (m_axis == axis) {
        return;
    }
    m_axis = axis;
    update();
}

void ColorPlane::setHsv(int hue, int sat, int val)
{
    m_hue = hue;
    m_sat = sat;
    m_val = val;
    setAccessibleDescription(QColor::fromHsv(hue, sat, val).name());
    update();
}

void ColorPlane::setWebColorsOnly(bool webOnly)
{
    if (m_webOnly == webOnly) {
        return;
    }
    m_webOnly = webOnly;
    update();
}

void ColorPlane::setFrozen(bool frozen)
{
    m_frozen = frozen;
    update();
}

void ColorPlane::rebuildCache()
{
    if (m_frozen && !m_cache.isNull()) {
        return;
    }
    const int key = planeCacheKey(m_axis, m_hue, m_sat, m_val);
    if (!m_cache.isNull() && m_cacheAxis == m_axis && m_cacheValue == key
        && m_cacheWebOnly == m_webOnly && m_cache.size() == size()) {
        return;
    }

    m_cache = QImage(size(), QImage::Format_RGB32);
    const int w = width();
    const int h = height();
    if (w <= 0 || h <= 0) {
        return;
    }

    for (int y = 0; y < h; ++y) {
        auto* line = reinterpret_cast<QRgb*>(m_cache.scanLine(y));
        const double yn = h > 1 ? y / double(h - 1) : 0.0;
        for (int x = 0; x < w; ++x) {
            const double xn = w > 1 ? x / double(w - 1) : 0.0;
            QColor c = planeColorAt(m_axis, m_hue, m_sat, m_val, xn, yn);
            if (m_webOnly) {
                c = snapToWebColor(c);
            }
            line[x] = c.rgb();
        }
    }

    m_cacheAxis = m_axis;
    m_cacheValue = key;
    m_cacheWebOnly = m_webOnly;
}

void ColorPlane::paintEvent(QPaintEvent*)
{
    rebuildCache();

    QPainter p(this);
    p.drawImage(0, 0, m_cache);

    const QPointF pos = planePosFor(m_axis, m_hue, m_sat, m_val);
    drawPlaneMarker(p, QPointF(pos.x() * (width() - 1), pos.y() * (height() - 1)));

    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(QColor(0x2a, 0x2a, 0x2a));
    p.setBrush(Qt::NoBrush);
    p.drawRect(rect().adjusted(0, 0, -1, -1));
}

void ColorPlane::keyPressEvent(QKeyEvent* event)
{
    const QPointF pos = planePosFor(m_axis, m_hue, m_sat, m_val);
    QPoint point(qRound(pos.x() * (width() - 1)), qRound(pos.y() * (height() - 1)));
    const int step = event->modifiers().testFlag(Qt::ShiftModifier) ? 10 : 1;
    switch (event->key()) {
    case Qt::Key_Left: point.rx() -= step; break;
    case Qt::Key_Right: point.rx() += step; break;
    case Qt::Key_Up: point.ry() -= step; break;
    case Qt::Key_Down: point.ry() += step; break;
    default: return QWidget::keyPressEvent(event);
    }
    pickAt(point);
}

void ColorPlane::pickAt(const QPoint& pos)
{
    const double xn = width() > 1 ? qBound(0.0, pos.x() / double(width() - 1), 1.0) : 0.0;
    const double yn = height() > 1 ? qBound(0.0, pos.y() / double(height() - 1), 1.0) : 0.0;

    QColor c = planeColorAt(m_axis, m_hue, m_sat, m_val, xn, yn);
    if (m_webOnly) {
        c = snapToWebColor(c);
    }

    int h = m_hue;
    int s = m_sat;
    int v = m_val;
    toHsvPreservingHue(c, h, s, v);
    emit picked(h, s, v);
}

void ColorPlane::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        emit dragging(true);
    }
    pickAt(event->pos());
}

void ColorPlane::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        emit dragging(false);
    }
}

// A hidden widget may never see the release.
void ColorPlane::hideEvent(QHideEvent* event)
{
    emit dragging(false);
    QWidget::hideEvent(event);
}

void ColorPlane::mouseMoveEvent(QMouseEvent* event)
{
    if (event->buttons() & Qt::LeftButton) {
        pickAt(event->pos());
    }
}

void ColorPlane::resizeEvent(QResizeEvent*)
{
    m_cache = QImage();
}

// ===========================================================================
// ColorRamp
// ===========================================================================

ColorRamp::ColorRamp(QWidget* parent)
    : QWidget(parent)
{
    setCursor(pictura::cursor(Qt::SizeVerCursor));
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(tr("Color ramp"));
    setMinimumWidth(kRampWidth + kRampGutter * 2);
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Expanding);
}

QSize ColorRamp::sizeHint() const
{
    return QSize(kRampWidth + kRampGutter * 2, kPlaneSize);
}

QRect ColorRamp::stripRect() const
{
    return QRect(kRampGutter, 0, kRampWidth, height());
}

void ColorRamp::setAxis(ColorAxis axis)
{
    if (m_axis == axis) {
        return;
    }
    m_axis = axis;
    update();
}

void ColorRamp::setHsv(int hue, int sat, int val)
{
    m_hue = hue;
    m_sat = sat;
    m_val = val;
    setAccessibleDescription(QColor::fromHsv(hue, sat, val).name());
    update();
}

void ColorRamp::setWebColorsOnly(bool webOnly)
{
    if (m_webOnly == webOnly) {
        return;
    }
    m_webOnly = webOnly;
    update();
}

void ColorRamp::setFrozen(bool frozen)
{
    m_frozen = frozen;
    update();
}

void ColorRamp::rebuildCache()
{
    if (m_frozen && !m_cache.isNull()) {
        return;
    }
    const bool valid = !m_cache.isNull() && m_cacheAxis == m_axis
        && m_cacheWebOnly == m_webOnly && m_cache.height() == height()
        && (m_axis == ColorAxis::Hue
            || (m_cacheHue == m_hue && m_cacheSat == m_sat && m_cacheVal == m_val));
    if (valid) {
        return;
    }

    const QRect strip = stripRect();
    if (strip.width() <= 0 || strip.height() <= 0) {
        return;
    }
    m_cache = QImage(strip.size(), QImage::Format_RGB32);

    for (int y = 0; y < strip.height(); ++y) {
        const double t = strip.height() > 1 ? 1.0 - y / double(strip.height() - 1) : 0.0;
        QColor c = rampColorAt(m_axis, m_hue, m_sat, m_val, t);
        if (m_webOnly) {
            c = snapToWebColor(c);
        }
        auto* line = reinterpret_cast<QRgb*>(m_cache.scanLine(y));
        for (int x = 0; x < strip.width(); ++x) {
            line[x] = c.rgb();
        }
    }

    m_cacheAxis = m_axis;
    m_cacheHue = m_hue;
    m_cacheSat = m_sat;
    m_cacheVal = m_val;
    m_cacheWebOnly = m_webOnly;
}

void ColorRamp::paintEvent(QPaintEvent*)
{
    rebuildCache();

    QPainter p(this);
    const QRect strip = stripRect();
    p.drawImage(strip.topLeft(), m_cache);
    p.setPen(QColor(0x2a, 0x2a, 0x2a));
    p.setBrush(Qt::NoBrush);
    p.drawRect(strip.adjusted(0, 0, -1, -1));

    const double t = rampPosFor(m_axis, m_hue, m_sat, m_val);
    const double y = (1.0 - t) * (strip.height() - 1);

    p.setRenderHint(QPainter::Antialiasing, false);
    p.setPen(Qt::NoPen);
    p.setBrush(palette().color(QPalette::WindowText));

    const QPointF left[3] = {
        {0.0, y - 4.0},
        {double(kRampGutter) - 1.0, y},
        {0.0, y + 4.0},
    };
    p.drawPolygon(left, 3);

    const double rightEdge = width();
    const QPointF right[3] = {
        {rightEdge, y - 4.0},
        {rightEdge - kRampGutter + 1.0, y},
        {rightEdge, y + 4.0},
    };
    p.drawPolygon(right, 3);
}

void ColorRamp::keyPressEvent(QKeyEvent* event)
{
    if (event->key() != Qt::Key_Up && event->key() != Qt::Key_Down)
        return QWidget::keyPressEvent(event);
    const double value = rampPosFor(m_axis, m_hue, m_sat, m_val);
    const int step = event->modifiers().testFlag(Qt::ShiftModifier) ? 10 : 1;
    pickAt(QPoint(0, qRound((1.0 - value) * (height() - 1))
                     + (event->key() == Qt::Key_Up ? -step : step)));
}

void ColorRamp::pickAt(const QPoint& pos)
{
    const QRect strip = stripRect();
    const double t =
        strip.height() > 1 ? qBound(0.0, 1.0 - pos.y() / double(strip.height() - 1), 1.0) : 0.0;

    QColor c = rampColorAt(m_axis, m_hue, m_sat, m_val, t);
    if (m_webOnly) {
        c = snapToWebColor(c);
    }

    int h = m_hue;
    int s = m_sat;
    int v = m_val;
    if (m_axis == ColorAxis::Hue) {
        h = int(qBound(0.0, t, 1.0) * 359.0 + 0.5);
    } else {
        toHsvPreservingHue(c, h, s, v);
    }
    emit picked(h, s, v);
}

void ColorRamp::mousePressEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        emit dragging(true);
    }
    pickAt(event->pos());
}

void ColorRamp::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        emit dragging(false);
    }
}

// A hidden widget may never see the release.
void ColorRamp::hideEvent(QHideEvent* event)
{
    emit dragging(false);
    QWidget::hideEvent(event);
}

void ColorRamp::mouseMoveEvent(QMouseEvent* event)
{
    if (event->buttons() & Qt::LeftButton) {
        pickAt(event->pos());
    }
}

void ColorRamp::resizeEvent(QResizeEvent*)
{
    m_cache = QImage();
}

void linkColorSliders(ColorPlane* plane, ColorRamp* ramp)
{
    const auto freeze = [plane, ramp](bool active) {
        const bool frozen = active && !loadPreferences().dynamicColorSliders;
        plane->setFrozen(frozen);
        ramp->setFrozen(frozen);
    };
    QObject::connect(plane, &ColorPlane::dragging, ramp, freeze);
    QObject::connect(ramp, &ColorRamp::dragging, plane, freeze);
}

} // namespace pictura
