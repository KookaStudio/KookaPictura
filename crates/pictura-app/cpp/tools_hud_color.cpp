#include "tools.h"

#include "api/paint_bridge.h"
#include "hud_color_picker.h"
#include "image_view.h"
#include "image_view_compare.h"

#include <QtGui/QContextMenuEvent>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>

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
        canvas.installEventFilter(this);
    }

    void cancel() { hide(); }

private:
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
            preview(origin_);
            show();
            raise();
            return true;
        }
        case QEvent::MouseMove:
            if (isHidden()) return false;
            if (!static_cast<QMouseEvent*>(event)->buttons().testFlag(Qt::RightButton)) {
                cancel();
                return false;
            }
            preview(static_cast<QMouseEvent*>(event)->position());
            return true;
        case QEvent::MouseButtonRelease: {
            const auto& mouse = *static_cast<QMouseEvent*>(event);
            // A cancelled drag still owns its release until the next right press.
            if (isHidden()) return suppressMenu_ && mouse.button() == Qt::RightButton;
            if (mouse.button() != Qt::RightButton) return true;
            preview(mouse.position());
            hide();
            tools_.outlinePointerWidgetPos_ = point_;
            tools_.outlinePointerInside_ = canvas_.rect().contains(point_.toPoint());
            tools_.outlineModifiers_ = mouse.modifiers();
            tools_.paint_->setSize(diameter_);
            if (adjustable_) tools_.paint_->setHardness(hardness_);
            tools_.refreshCursor(mouse.modifiers());
            tools_.refreshBrushOutline();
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

    void preview(QPointF point)
    {
        point_ = point;
        const QPoint delta = (point - origin_).toPoint();
        diameter_ = std::clamp(startSize_ + delta.x(), 1, 5000);
        hardness_ = std::clamp(startHardness_ + delta.y(), 0, 100);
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
        painter.translate(point_);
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

        QString label = tr("%1 px").arg(diameter_);
        if (adjustable_) label += tr("   %1%").arg(hardness_);
        QRect box = painter.fontMetrics().boundingRect(label).adjusted(-8, -5, 8, 5);
        box.moveTopLeft(point_.toPoint() + QPoint(16, 16));
        if (box.right() >= width()) box.moveRight(qRound(point_.x()) - 16);
        if (box.bottom() >= height()) box.moveBottom(qRound(point_.y()) - 16);
        painter.setPen(Qt::NoPen);
        painter.setBrush(QColor(30, 30, 30, 225));
        painter.drawRoundedRect(box, 4, 4);
        painter.setPen(Qt::white);
        painter.drawText(box, Qt::AlignCenter, label);
    }

    ImageView& canvas_;
    ToolController& tools_;
    QPointF origin_, point_;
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
    const int x = qRound(point.x());
    const int y = qRound(point.y());
    if (x < 0 || y < 0 || x >= document->document_width() || y >= document->document_height()) {
        return {};
    }
    const auto options = eyedropper_->get();
    const quint32 color = sample_argb_scoped(*document, x, y, options.sampleSize, options.scope);
    return color != 0 ? QColor::fromRgb(color) : QColor();
}

} // namespace pictura
