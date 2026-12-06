#include "hud_color_picker.h"

#include "icons.h"
#include "image_view.h"
#include "preferences.h"
#include "tools.h"

#include <QtGui/QContextMenuEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QApplication>
#include <QtWidgets/QToolButton>

#include <cmath>

namespace pictura {
namespace {

constexpr int margin = 10;
constexpr int stripWidth = 24;
constexpr int pickerWidth = 234;
constexpr int pickerHeight = 178;
constexpr int controlSize = 22;
constexpr int controlTop = 4;
constexpr int fieldTop = controlTop + controlSize + 4;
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

bool consume(QEvent& event)
{
    event.accept();
    return true;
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
    setCursor(pictura::cursor(Qt::ArrowCursor));

    modeButton_ = new QToolButton(this);
    modeButton_->setObjectName(QStringLiteral("hudPickerMode"));
    modeButton_->setFixedSize(controlSize, controlSize);
    modeButton_->setIconSize(QSize(14, 14));
    modeButton_->setFocusPolicy(Qt::NoFocus);
    modeButton_->setAutoRaise(true);
    connect(modeButton_, &QToolButton::clicked, this, [this] {
        setMode(!wheel_);
        const auto before = loadPreferences();
        auto after = before;
        after.hudColorPicker = wheel_ ? 1 : 0;
        savePreferences(before, after);
    });
    connect(&tools_, &ToolController::colorsChanged, this, [this] {
        if (active_ && pointerUse_ != PointerUse::Picking) {
            readColor(tools_.foreground());
            update();
        }
    });
    qApp->installEventFilter(this);
    hide();
}

HudColorPicker::~HudColorPicker()
{
    if (qApp) {
        qApp->removeEventFilter(this);
    }
}

void HudColorPicker::cancel()
{
    if (!active_) {
        return;
    }
    if (pointerUse_ == PointerUse::Mode) {
        modeButton_->setDown(false);
    }
    // Keep ownership of any trailing release after the widget is hidden.
    if (pointerUse_ != PointerUse::None) {
        pointerUse_ = PointerUse::Dismissal;
    }
    active_ = false;
    hide();
}

bool HudColorPicker::start(const QMouseEvent& event)
{
    if (!tools_.hudColorPickerAvailable()) {
        return false;
    }
    const QSize size = QSize(pickerWidth, pickerHeight).boundedTo(canvas_.size());
    if (size.width() < 90 || size.height() < 68) {
        return false;
    }
    const QPoint anchor = canvas_.mapFromGlobal(event.globalPosition()).toPoint();
    const QPoint topLeft(
        qBound(0, anchor.x() - margin, canvas_.width() - size.width()),
        qBound(0, anchor.y() - margin, canvas_.height() - size.height()));
    setGeometry(QRect(topLeft, size));
    modeButton_->move(width() - margin - controlSize, controlTop);
    setMode(loadPreferences().hudColorPicker == 1);
    hue_ = 0.0f;
    readColor(tools_.foreground());
    lastAxis_ = Axis::Shade;
    spaceHeld_ = false;
    altReady_ = false;
    active_ = true;
    show();
    raise();
    return true;
}

void HudColorPicker::setMode(bool wheel)
{
    wheel_ = wheel;
    const QString action = wheel ? tr("Show Hue Strip") : tr("Show Hue Wheel");
    const QString glyph = wheel ? QStringLiteral("panel.columnsTwo")
                                : QStringLiteral("window.panels.color");
    modeButton_->setIcon(pictura::icon(glyph));
    modeButton_->setToolTip(action);
    modeButton_->setAccessibleName(action);
    update();
}

QRect HudColorPicker::hueRect() const
{
    const int available = height() - fieldTop - margin;
    const int diameter = qMin(width() / 3, available);
    const int w = wheel_ ? diameter : stripWidth;
    const int h = wheel_ ? diameter : available;
    return QRect(width() - margin - w, fieldTop + (available - h) / 2, w, h);
}

QRect HudColorPicker::shadeRect() const
{
    return QRect(margin, fieldTop, hueRect().left() - 2 * margin, height() - fieldTop - margin);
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
            update();
        }
        return;
    }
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

void HudColorPicker::commitCandidate()
{
    if (candidate_.rgba() != tools_.foreground().rgba()) {
        tools_.setForeground(candidate_);
    }
}

void HudColorPicker::clearPointer()
{
    if (pointerUse_ == PointerUse::Mode) {
        modeButton_->setDown(false);
    }
    pointerUse_ = PointerUse::None;
    button_ = Qt::NoButton;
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

bool HudColorPicker::routePress(bool canvasTarget, QMouseEvent& event)
{
    const auto button = event.button();
    if (button_ != Qt::NoButton && button != button_ && event.buttons().testFlag(button_)) {
        return consume(event);
    }
    clearPointer();
    if (button == Qt::RightButton) {
        suppressContextMenu_ = false;
    }
    if (canvasTarget && event.buttons() == button && matchesGesture(event)
        && (active_ || start(event))) {
        button_ = button;
        pointerUse_ = PointerUse::Opening;
        suppressContextMenu_ = button == Qt::RightButton;
        return consume(event);
    }
    if (!active_) {
        return false;
    }

    const QPointF local = mapFromGlobal(event.globalPosition());
    const bool inside = QRectF(rect()).contains(local);
    if (button == Qt::RightButton) {
        if (inside) {
            button_ = button;
            pointerUse_ = PointerUse::Dismissal;
            suppressContextMenu_ = true;
        }
        if (event.modifiers() == Qt::NoModifier) {
            cancel();
        }
        return inside ? consume(event) : false;
    }
    if (button != Qt::LeftButton) {
        return inside ? consume(event) : false;
    }

    button_ = button;
    if (!inside) {
        pointerUse_ = PointerUse::Dismissal;
        cancel();
    } else if (QRectF(modeButton_->geometry()).contains(local)) {
        pointerUse_ = PointerUse::Mode;
        modeButton_->setDown(true);
    } else {
        pointerUse_ = PointerUse::Picking;
        altReady_ = false;
        readColor(tools_.foreground());
        updateCandidate(canvas_.mapFromGlobal(event.globalPosition()), event.modifiers());
    }
    return consume(event);
}

bool HudColorPicker::routeMove(QMouseEvent& event)
{
    if (button_ != Qt::NoButton && event.buttons().testFlag(button_)) {
        if (active_ && pointerUse_ == PointerUse::Picking) {
            updateCandidate(canvas_.mapFromGlobal(event.globalPosition()), event.modifiers());
        } else if (pointerUse_ == PointerUse::Mode) {
            const QPointF local = modeButton_->mapFromGlobal(event.globalPosition());
            modeButton_->setDown(QRectF(modeButton_->rect()).contains(local));
        }
        return consume(event);
    }
    if (pointerUse_ == PointerUse::Picking) {
        readColor(tools_.foreground());
        update();
    }
    // A move with no held button can follow a release delivered elsewhere.
    if (pointerUse_ != PointerUse::None) {
        clearPointer();
    }
    if (active_ && QRectF(rect()).contains(mapFromGlobal(event.globalPosition()))) {
        return consume(event);
    }
    return false;
}

bool HudColorPicker::routeRelease(QMouseEvent& event)
{
    if (button_ == Qt::NoButton || event.button() != button_) {
        return active_ && QRectF(rect()).contains(mapFromGlobal(event.globalPosition()))
            ? consume(event) : false;
    }

    const bool mode = active_ && pointerUse_ == PointerUse::Mode;
    const bool pick = active_ && pointerUse_ == PointerUse::Picking;
    if (pick) {
        updateCandidate(canvas_.mapFromGlobal(event.globalPosition()), event.modifiers());
    }
    clearPointer();
    if (pick) {
        commitCandidate();
    } else if (mode && QRectF(modeButton_->rect()).contains(
                           modeButton_->mapFromGlobal(event.globalPosition()))) {
        modeButton_->click();
    }
    return consume(event);
}

bool HudColorPicker::eventFilter(QObject* watched, QEvent* event)
{
    const bool canvasTarget = watched == &canvas_;
    if (!canvasTarget && !active_ && button_ == Qt::NoButton && !suppressContextMenu_) {
        return false;
    }
    const auto* widget = qobject_cast<const QWidget*>(watched);
    if (!widget || widget->window() != canvas_.window()) {
        return false;
    }

    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonDblClick:
        return routePress(canvasTarget, *static_cast<QMouseEvent*>(event));
    case QEvent::MouseMove:
        return routeMove(*static_cast<QMouseEvent*>(event));
    case QEvent::MouseButtonRelease:
        return routeRelease(*static_cast<QMouseEvent*>(event));
    case QEvent::ShortcutOverride:
    case QEvent::KeyPress:
    case QEvent::KeyRelease:
        return active_ && routeKey(*static_cast<QKeyEvent*>(event));
    case QEvent::Wheel:
        if (active_ && (button_ != Qt::NoButton || widget == this || isAncestorOf(widget))) {
            return consume(*event);
        }
        break;
    case QEvent::ContextMenu:
        if ((active_ || suppressContextMenu_) && (canvasTarget || canvas_.isAncestorOf(widget))
            && static_cast<QContextMenuEvent*>(event)->reason() == QContextMenuEvent::Mouse) {
            return consume(*event);
        }
        break;
    case QEvent::WindowDeactivate:
        cancel();
        break;
    case QEvent::FocusOut:
    case QEvent::Hide:
        if (canvasTarget) {
            cancel();
        }
        break;
    case QEvent::UngrabMouse:
        if (button_ != Qt::NoButton && (canvasTarget || widget == this || isAncestorOf(widget))) {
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
