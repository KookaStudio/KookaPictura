#include "hud_color_picker.h"

#include "image_view.h"
#include "preferences.h"
#include "tools.h"

#include <QtGui/QContextMenuEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QApplication>

#include <cmath>

namespace pictura {
namespace {

constexpr int margin = 10;
constexpr int stripWidth = 24;
constexpr int pickerWidth = 234;
constexpr int pickerHeight = 156;
constexpr qreal tau = 6.283185307179586;

bool matchesGesture(const QMouseEvent& event)
{
    const auto mods = event.modifiers();
    if (event.button() == Qt::RightButton && mods == (Qt::ShiftModifier | Qt::AltModifier)) {
        return true;
    }
#ifdef Q_OS_MACOS
    if ((event.button() == Qt::LeftButton || event.button() == Qt::RightButton)
        && mods == (Qt::ControlModifier | Qt::AltModifier | Qt::MetaModifier)) {
        return true;
    }
#endif
    return false;
}

float fraction(qreal value, int first, int extent)
{
    return static_cast<float>(qBound<qreal>(0, (value - first) / qMax(1, extent - 1), 1));
}

void paintHueStops(QGradient& gradient)
{
    for (int step = 0; step <= 6; ++step) {
        const float fraction = float(step) / 6.0f;
        gradient.setColorAt(fraction, QColor::fromHsvF(step == 6 ? 0.0f : fraction, 1, 1));
    }
}

void marker(QPainter& painter, const QPointF& position)
{
    painter.setBrush(Qt::NoBrush);
    painter.setPen(QPen(Qt::black, 2));
    painter.drawEllipse(position, 5, 5);
    painter.setPen(QPen(Qt::white, 1));
    painter.drawEllipse(position, 4, 4);
}

} // namespace

HudColorPicker::HudColorPicker(ImageView& canvas, ToolController& tools)
    : QWidget(&canvas)
    , canvas_(canvas)
    , tools_(tools)
{
    setObjectName(QStringLiteral("hudColorPicker"));
    setFocusPolicy(Qt::NoFocus);
    setAttribute(Qt::WA_TransparentForMouseEvents);
    canvas_.installEventFilter(this);
    hide();
}

HudColorPicker::~HudColorPicker()
{
    if (active_ && qApp) {
        qApp->removeEventFilter(this);
    }
}

void HudColorPicker::cancel()
{
    end(false);
}

bool HudColorPicker::start(const QMouseEvent& event)
{
    if (!matchesGesture(event) || event.buttons() != event.button()
        || !tools_.hudColorPickerAvailable()) {
        return false;
    }

    const QSize size = QSize(pickerWidth, pickerHeight).boundedTo(canvas_.size());
    if (size.width() < 90 || size.height() < 68) {
        return false;
    }
    const QPointF point = canvas_.mapFromGlobal(event.globalPosition());
    const QPoint anchor = point.toPoint();
    const QPoint topLeft(
        qBound(0, anchor.x() - margin, canvas_.width() - size.width()),
        qBound(0, anchor.y() - margin, canvas_.height() - size.height()));
    setGeometry(QRect(topLeft, size));
    wheel_ = loadPreferences().hudColorPicker == 1;
    button_ = event.button();
    lastPoint_ = point;
    hue_ = 0.0f;
    readColor(tools_.foreground());
    lastAxis_ = Axis::Shade;
    spaceHeld_ = false;
    altReady_ = false;
    suppressContextMenu_ = true;
    active_ = true;
    qApp->installEventFilter(this);
    show();
    raise();
    return true;
}

QRect HudColorPicker::hueRect() const
{
    const int diameter = qMin(width() / 3, height() - 2 * margin);
    const int w = wheel_ ? diameter : stripWidth;
    const int h = wheel_ ? diameter : height() - 2 * margin;
    return QRect(width() - margin - w, (height() - h) / 2, w, h);
}

QRect HudColorPicker::shadeRect() const
{
    return QRect(margin, margin, hueRect().left() - 2 * margin, height() - 2 * margin);
}

void HudColorPicker::readColor(const QColor& color)
{
    float hue = 0.0f;
    color.getHsvF(&hue, &saturation_, &brightness_, &alpha_);
    if (hue >= 0.0f) {
        hue_ = hue;
    }
    candidate_ = color;
}

void HudColorPicker::updateCandidate(const QPointF& point, Qt::KeyboardModifiers mods)
{
    if (!mods.testFlag(Qt::AltModifier)) {
        altReady_ = true;
    } else if (altReady_) {
        const QColor sampled = tools_.sampleHudColor(canvas_.widgetToImage(point));
        if (sampled.isValid()) {
            readColor(sampled);
            lastPoint_ = point;
            update();
        }
        return;
    }
    if (point == lastPoint_) {
        return;
    }
    lastPoint_ = point;

    const QPointF local = point - pos();
    const QRect shade = shadeRect();
    const QRect hue = hueRect();
    const QPointF delta = local - QRectF(hue).center();
    const qreal radius = hue.width() / 2.0;
    const bool overHue = wheel_
        ? std::hypot(delta.x(), delta.y()) <= radius && !delta.isNull()
        : QRectF(hue).contains(local);
    if (overHue && (!spaceHeld_ || lockedAxis_ != Axis::Hue)) {
        if (wheel_) {
            const qreal angle = std::atan2(-delta.y(), delta.x()) / tau;
            hue_ = static_cast<float>(angle < 0.0 ? angle + 1.0 : angle);
        } else {
            hue_ = fraction(local.y(), hue.top(), hue.height());
        }
        if (hue_ >= 1.0f) {
            hue_ = wheel_ ? 0.0f : 0.999f;
        }
        lastAxis_ = Axis::Hue;
    } else if (QRectF(shade).contains(local) && (!spaceHeld_ || lockedAxis_ != Axis::Shade)) {
        saturation_ = fraction(local.x(), shade.left(), shade.width());
        brightness_ = 1.0f - fraction(local.y(), shade.top(), shade.height());
        lastAxis_ = Axis::Shade;
    } else {
        return;
    }
    candidate_ = QColor::fromHsvF(hue_, saturation_, brightness_, alpha_);
    update();
}

void HudColorPicker::end(bool commit)
{
    if (!active_) {
        return;
    }
    active_ = false;
    qApp->removeEventFilter(this);
    hide();
    if (commit && candidate_.rgba() != tools_.foreground().rgba()) {
        tools_.setForeground(candidate_);
    }
}

bool HudColorPicker::routeKey(QKeyEvent& event)
{
    const int key = event.key();
    if (key != Qt::Key_Space && key != Qt::Key_Escape && key != Qt::Key_Alt) {
        return false;
    }
    if (event.type() == QEvent::KeyPress && !event.isAutoRepeat()) {
        if (key == Qt::Key_Space) {
            if (!spaceHeld_) {
                lockedAxis_ = lastAxis_;
                spaceHeld_ = true;
            }
        } else if (key == Qt::Key_Escape) {
            cancel();
        }
    } else if (event.type() == QEvent::KeyRelease && !event.isAutoRepeat()) {
        if (key == Qt::Key_Space) {
            spaceHeld_ = false;
        } else if (key == Qt::Key_Alt) {
            altReady_ = true;
        }
    }
    event.accept();
    return true;
}

bool HudColorPicker::eventFilter(QObject* watched, QEvent* event)
{
    const auto* widget = qobject_cast<const QWidget*>(watched);
    const bool sameWindow = widget && widget->window() == canvas_.window();
    const bool canvasTarget = watched == &canvas_;
    if (active_ && sameWindow) {
        switch (event->type()) {
        case QEvent::ShortcutOverride:
        case QEvent::KeyPress:
        case QEvent::KeyRelease:
            return routeKey(*static_cast<QKeyEvent*>(event));
        case QEvent::WindowDeactivate:
            cancel();
            return false;
        default:
            break;
        }
    }
    if (!canvasTarget && !(active_ && sameWindow)) {
        return false;
    }
    switch (event->type()) {
    case QEvent::MouseButtonDblClick:
    case QEvent::MouseButtonPress: {
        if (active_) {
            event->accept();
            return true;
        }
        button_ = Qt::NoButton;
        suppressContextMenu_ = false;
        if (canvasTarget && start(*static_cast<QMouseEvent*>(event))) {
            event->accept();
            return true;
        }
        break;
    }
    case QEvent::MouseMove: {
        if (!active_) {
            break;
        }
        auto& mouse = *static_cast<QMouseEvent*>(event);
        if (mouse.buttons().testFlag(button_)) {
            updateCandidate(canvas_.mapFromGlobal(mouse.globalPosition()), mouse.modifiers());
        } else {
            cancel();
        }
        event->accept();
        return true;
    }
    case QEvent::MouseButtonRelease: {
        auto& mouse = *static_cast<QMouseEvent*>(event);
        if (button_ != Qt::NoButton && mouse.button() == button_) {
            if (active_) {
                updateCandidate(canvas_.mapFromGlobal(mouse.globalPosition()), mouse.modifiers());
            }
            button_ = Qt::NoButton;
            end(true);
            event->accept();
            return true;
        }
        if (active_) {
            event->accept();
            return true;
        }
        break;
    }
    case QEvent::Wheel:
        if (active_) {
            event->accept();
            return true;
        }
        break;
    case QEvent::ContextMenu:
        if (active_ || (suppressContextMenu_
                       && static_cast<QContextMenuEvent*>(event)->reason() == QContextMenuEvent::Mouse)) {
            event->accept();
            return true;
        }
        break;
    case QEvent::FocusOut:
    case QEvent::UngrabMouse:
    case QEvent::Hide:
        if (canvasTarget) {
            cancel();
        }
        break;
    default:
        break;
    }
    return false;
}

void HudColorPicker::paintEvent(QPaintEvent*)
{
    QPainter painter(this);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(palette().color(QPalette::Mid));
    painter.setBrush(palette().color(QPalette::Window));
    painter.drawRoundedRect(rect().adjusted(0, 0, -1, -1), 6, 6);

    const QRect field = shadeRect();
    QLinearGradient saturation(field.topLeft(), field.topRight());
    saturation.setColorAt(0, Qt::white);
    saturation.setColorAt(1, QColor::fromHsvF(hue_, 1, 1));
    painter.fillRect(field, saturation);
    QLinearGradient value(field.topLeft(), field.bottomLeft());
    value.setColorAt(0, Qt::transparent);
    value.setColorAt(1, Qt::black);
    painter.fillRect(field, value);
    marker(painter, QPointF(field.left() + saturation_ * (field.width() - 1),
                            field.top() + (1.0f - brightness_) * (field.height() - 1)));

    const QRect hue = hueRect();
    if (wheel_) {
        const QPointF center = QRectF(hue).center();
        QConicalGradient gradient(center, 0);
        paintHueStops(gradient);
        painter.setBrush(gradient);
        painter.setPen(Qt::NoPen);
        painter.drawEllipse(QRectF(hue));
        const qreal angle = hue_ * tau;
        const qreal radius = hue.width() / 2.0 - 7;
        marker(painter, center + radius * QPointF(std::cos(angle), -std::sin(angle)));
    } else {
        QLinearGradient gradient(hue.topLeft(), hue.bottomLeft());
        paintHueStops(gradient);
        painter.fillRect(hue, gradient);
        marker(painter, QPointF(hue.center().x(), hue.top() + hue_ * (hue.height() - 1)));
    }
}

} // namespace pictura

#include "moc_hud_color_picker.cpp"
