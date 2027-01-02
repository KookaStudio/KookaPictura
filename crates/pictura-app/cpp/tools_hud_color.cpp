#include "tools.h"

#include "api/paint_bridge.h"
#include "brush_pointer_wayland.h"
#include "hud_color_picker.h"
#include "image_view.h"
#include "image_view_compare.h"

#include <QtGui/QContextMenuEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QApplication>
#include <QtWidgets/QLabel>

#include <algorithm>

namespace pictura {

class BrushSizeHud final : public QWidget {
public:
    BrushSizeHud(ImageView& canvas, ToolController& tools)
        : QWidget(&canvas), canvas_(canvas), tools_(tools)
    {
        setObjectName(QStringLiteral("brushSizeHud"));
        setAttribute(Qt::WA_TransparentForMouseEvents);
        hide();
        readout_.setObjectName(QStringLiteral("brushSizeReadout"));
        readout_.setTextFormat(Qt::RichText);
        readout_.setStyleSheet(QStringLiteral(
            "background: rgba(20,20,20,220); color: white; border-radius: 4px;"
            "padding: 4px 8px; font-size: 11px;"));
        connect(&tools_, &ToolController::paintSettingsChanged, this, [this] {
            if (!isHidden()) updateReadout();
        });
        canvas.installEventFilter(this);
    }

    void cancel()
    {
        if (!isHidden()) finish(QGuiApplication::queryKeyboardModifiers());
    }

private:
    void finish(Qt::KeyboardModifiers mods)
    {
        qApp->removeEventFilter(&altRelease_);
        const bool restore = recenter_;
        recenter_ = false;
        if (restore && QCursor::pos() != anchor_) QCursor::setPos(anchor_);
#ifdef PICTURA_BRUSH_WAYLAND
        wayland_.release();
#endif
        hide();
        tools_.outlinePointerWidgetPos_ = origin_;
        tools_.outlinePointerInside_ = canvas_.rect().contains(origin_.toPoint());
        tools_.outlineModifiers_ = mods;
        tools_.refreshCursor(mods);
        tools_.refreshBrushOutline();
    }

    // Alt release can reach the frame or activate the menu bar and steal focus.
    // Intercept it for this window only while the canvas owns the drag.
    class AltReleaseFilter final : public QObject {
    public:
        explicit AltReleaseFilter(BrushSizeHud& hud) : hud_(hud) {}

        bool eventFilter(QObject* watched, QEvent* event) override
        {
            if (event->type() != QEvent::KeyRelease) return false;
            const auto* key = static_cast<QKeyEvent*>(event);
            if (key->key() != Qt::Key_Alt) return false;
            const auto* target = qobject_cast<QWidget*>(watched);
            if (!target || target->window() != hud_.canvas_.window()) return false;
            hud_.tools_.handleModifiers(int(key->modifiers()) & ~int(Qt::AltModifier));
            event->accept();
            return true;
        }

    private:
        BrushSizeHud& hud_;
    } altRelease_{*this};

    bool eventFilter(QObject*, QEvent* event) override
    {
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonDblClick: {
            const auto& mouse = *static_cast<QMouseEvent*>(event);
            if (!isHidden()) return true;
            if (mouse.button() != Qt::RightButton) return false;
            suppressMenu_ = false;
            if (mouse.buttons() != Qt::RightButton || mouse.modifiers() != Qt::AltModifier
                || (tools_.active_ != ToolId::Brush && tools_.active_ != ToolId::Pencil)
                || (tools_.hudColorPicker_ && tools_.hudColorPicker_->isVisible())
                || !tools_.canvasHudAvailable()) {
                return false;
            }
            suppressMenu_ = true;
            origin_ = mouse.position();
            const auto& paint = *tools_.paint_;
            startSize_ = paint.size();
            startHardness_ = paint.hardness();
            adjustable_ = tools_.active_ == ToolId::Brush && !paint.aliased()
                && paint.supportsHardness();
            tools_.outlinePointerInside_ = false;
            canvas_.clearBrushOutline();
            setGeometry(canvas_.rect());
            offset_ = {};
            anchor_ = mouse.globalPosition().toPoint();
            const auto platform = QGuiApplication::platformName();
            recenter_ = mouse.spontaneous() && (platform == QStringLiteral("xcb")
                || platform == QStringLiteral("windows") || platform == QStringLiteral("cocoa"));
#ifdef PICTURA_BRUSH_WAYLAND
            if (mouse.spontaneous() && platform.startsWith(QStringLiteral("wayland"))) {
                auto* window = canvas_.window();
                wayland_.begin(window->windowHandle(), canvas_.mapTo(window, origin_),
                               [this](QPointF step) {
                                   offset_ += step;
                                   preview();
                               });
            }
#endif
            preview();
            qApp->installEventFilter(&altRelease_);
            show();
            raise();
            tools_.refreshCursor(mouse.modifiers());
            return true;
        }
        case QEvent::MouseMove:
            if (isHidden()) return false;
            if (!static_cast<QMouseEvent*>(event)->buttons().testFlag(Qt::RightButton)) {
                cancel();
                return false;
            }
            movePointer(*static_cast<QMouseEvent*>(event));
            return true;
        case QEvent::MouseButtonRelease: {
            const auto& mouse = *static_cast<QMouseEvent*>(event);
            // A cancelled drag still owns its release until the next right press.
            if (isHidden()) return suppressMenu_ && mouse.button() == Qt::RightButton;
            if (mouse.button() != Qt::RightButton) return true;
            movePointer(mouse);
            tools_.paint_->setSize(diameter_);
            if (adjustable_) tools_.paint_->setHardness(hardness_);
            finish(mouse.modifiers());
            return true;
        }
        case QEvent::ContextMenu:
            // Platforms deliver a mouse menu on either press or release.
            return suppressMenu_
                && static_cast<QContextMenuEvent*>(event)->reason() == QContextMenuEvent::Mouse;
        case QEvent::ShortcutOverride:
        case QEvent::KeyPress:
            if (!isHidden() && static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
                event->accept();
                if (event->type() == QEvent::KeyPress) cancel();
                return true;
            }
            break;
        case QEvent::Hide:
        case QEvent::FocusOut:
        case QEvent::WindowDeactivate:
        case QEvent::UngrabMouse:
            cancel();
            break;
        case QEvent::Resize:
            if (!isHidden()) setGeometry(canvas_.rect());
            break;
        case QEvent::Wheel:
            return !isHidden();
        default:
            break;
        }
        return false;
    }

    void movePointer(const QMouseEvent& mouse)
    {
#ifdef PICTURA_BRUSH_WAYLAND
        if (wayland_.locked()) return;
#endif
        if (recenter_) {
            // Queued mouse events can predate our last warp. Read the actual
            // displacement once and ignore the warp's own zero-motion event.
            const QPoint step = QCursor::pos() - anchor_;
            if (step.isNull()) return;
            offset_ += step;
            QCursor::setPos(anchor_);
        } else {
            offset_ = mouse.position() - origin_;
        }
        preview();
    }

    void preview()
    {
        const QPoint delta = offset_.toPoint();
        diameter_ = std::clamp(startSize_ + delta.x(), 1, 5000);
        hardness_ = adjustable_ ? std::clamp(startHardness_ + delta.y(), 0, 100) : startHardness_;
        updateReadout();
        update();
    }

    void paintEvent(QPaintEvent*) override
    {
        QPainter painter(this);
        painter.setRenderHint(QPainter::Antialiasing);
        const qreal radius = std::max(0.5, diameter_ * canvas_.zoom() / 2.0);
        const QColor red(242, 40, 35, 155);
        QRadialGradient tip(QPointF(), 1.0);
        tip.setColorAt(0, red);
        if (adjustable_ && hardness_ < 100) {
            tip.setColorAt(hardness_ / 100.0, red);
            tip.setColorAt(1, QColor(242, 40, 35, 0));
        } else {
            tip.setColorAt(1, red);
        }
        painter.save();
        painter.translate(origin_);
        painter.rotate(canvas_.rotation());
        painter.scale(canvas_.pixelAspectScale(), 1);
        painter.rotate(tools_.paint_->angle());
        // TipParams treats zero roundness as a circular tip.
        const int roundness = tools_.paint_->roundness();
        painter.scale(radius, radius * (roundness == 0 ? 1.0 : roundness / 100.0));
        painter.setBrush(tip);
        painter.setPen(QPen(Qt::white, 0));
        painter.drawEllipse(QPointF(), 1, 1);
        painter.restore();
    }

    void updateReadout()
    {
        readout_.setText(QStringLiteral(
            "<table cellspacing='0' cellpadding='0'>"
            "<tr><td>%1&nbsp;&nbsp;</td><td align='right'>%2 px</td></tr>"
            "<tr><td>%3</td><td align='right'>%4%</td></tr>"
            "<tr><td>%5</td><td align='right'>%6%</td></tr></table>")
            .arg(tr("Diameter:")).arg(diameter_).arg(tr("Hardness:")).arg(hardness_)
            .arg(tr("Opacity:")).arg(tools_.paint_->opacity()));
        readout_.adjustSize();
        placeReadout();
    }

    void resizeEvent(QResizeEvent*) override { placeReadout(); }

    void placeReadout()
    {
        const QPoint anchor = origin_.toPoint();
        const int right = width() - readout_.width();
        const int bottom = height() - readout_.height();
        int x = anchor.x() + 16;
        int y = anchor.y() - 16 - readout_.height();
        if (x > right) x = anchor.x() - 16 - readout_.width();
        if (y < 0) y = anchor.y() + 16;
        readout_.move(std::clamp(x, 0, std::max(0, right)),
                      std::clamp(y, 0, std::max(0, bottom)));
    }

    QLabel readout_{this};
    ImageView& canvas_;
    ToolController& tools_;
    QPointF origin_, offset_;
    QPoint anchor_;
    bool recenter_ = false;
#ifdef PICTURA_BRUSH_WAYLAND
    BrushPointerWayland wayland_;
#endif
    int startSize_ = 0, startHardness_ = 0;
    int diameter_ = 0, hardness_ = 0;
    bool adjustable_ = false;
    bool suppressMenu_ = false;
};

ToolController::~ToolController()
{
    unbindCanvasHuds();
}

void ToolController::bindCanvasHuds()
{
    brushSizeHud_ = new BrushSizeHud(*canvas_, *this);
    hudColorPicker_ = new HudColorPicker(*canvas_, *this);
}

void ToolController::unbindCanvasHuds()
{
    delete brushSizeHud_.data();
    delete hudColorPicker_.data();
}

void ToolController::cancelCanvasHuds()
{
    if (brushSizeHud_) brushSizeHud_->cancel();
    if (hudColorPicker_) {
        hudColorPicker_->cancel();
    }
}

bool ToolController::brushSizeHudActive() const
{
    return brushSizeHud_ && !brushSizeHud_->isHidden();
}

bool ToolController::canvasHudAvailable() const
{
    const bool paintingTool = isBrushTool(active_) || active_ == ToolId::PaintBucket
        || active_ == ToolId::Gradient;
    PictureView* document = view();
    return paintingTool && canvas_ && document && document == boundView_
        && document->has_document() && !document->is_painting()
        && !dragging_ && !canvas_->isPanning() && !canvas_->quickCompare()->active()
        && !transformSessionActive() && !puppetWarpActive() && !temporarySampling_
        && !canvasBrush_ && !canvasSampler_;
}

QColor ToolController::sampleHudColor(const QPointF& point) const
{
    PictureView* document = view();
    if (!document || document != boundView_) {
        return {};
    }
    const QPoint pixel = pixelAt(point);
    if (!QRect(0, 0, document->document_width(), document->document_height()).contains(pixel)) {
        return {};
    }
    const auto options = eyedropper_->get();
    const quint32 color = sample_argb_scoped(*document, pixel.x(), pixel.y(), options.sampleSize,
                                             options.scope);
    return color != 0 ? QColor::fromRgb(color) : QColor();
}

} // namespace pictura
