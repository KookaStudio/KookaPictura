#include "canvas_scrollbars.h"

#include "canvas_range.h"
#include "canvas_ruler.h"
#include "image_view.h"

#include <QtCore/QSignalBlocker>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QScrollBar>

#include <algorithm>
#include <cmath>

namespace pictura {

CanvasScrollBars::CanvasScrollBars(QWidget* parent)
    : QWidget(parent)
{
    setLayoutDirection(Qt::LeftToRight);
    grid_ = new QGridLayout(this);
    grid_->setContentsMargins(0, 0, 0, 0);
    grid_->setSpacing(0);
    // Rulers on row/column 0 (hidden until View > Rulers), the canvas at
    // (1, 1), the scrollbars on row/column 2.
    hruler_ = new CanvasRuler(Qt::Horizontal, this);
    vruler_ = new CanvasRuler(Qt::Vertical, this);
    rulerCorner_ = new QWidget(this);
    rulerCorner_->installEventFilter(this);
    rulerCorner_->setObjectName(QStringLiteral("canvasRulerCorner"));
    rulerCorner_->setAttribute(Qt::WA_StyledBackground, true);
    grid_->addWidget(rulerCorner_, 0, 0);
    grid_->addWidget(hruler_, 0, 1);
    grid_->addWidget(vruler_, 1, 0);
    for (CanvasRuler* ruler : {hruler_, vruler_}) {
        connect(ruler, &CanvasRuler::guideDropped, this, &CanvasScrollBars::guideDropped);
        connect(ruler, &CanvasRuler::unitChosen, this, &CanvasScrollBars::rulerUnitChosen);
        connect(ruler, &CanvasRuler::preferencesRequested, this,
                &CanvasScrollBars::rulerPreferencesRequested);
    }
    setRulersVisible(false);

    hbar_ = new QScrollBar(Qt::Horizontal, this);
    vbar_ = new QScrollBar(Qt::Vertical, this);
    grid_->addWidget(vbar_, 1, 2);
    grid_->addWidget(hbar_, 2, 0, 1, 2);
    // The empty corner where the two bars meet: styled to the scrollbar track so
    // the workspace colour does not show through the notch.
    corner_ = new QWidget(this);
    corner_->setObjectName(QStringLiteral("canvasScrollCorner"));
    corner_->setAttribute(Qt::WA_StyledBackground, true);
    grid_->addWidget(corner_, 2, 2);
    grid_->setColumnStretch(1, 1);
    grid_->setRowStretch(1, 1);
    hbar_->hide();
    vbar_->hide();

    connect(hbar_, &QScrollBar::valueChanged, this, [this](int value) {
        if (syncing_ || !view_) {
            return;
        }
        const OffsetRange range = offsetRangeFor(
            view_->displayDocumentSize(), view_->zoom(), QSizeF(view_->size()), view_->freePan(),
            kCanvasRevealMarginPx, view_->snapToWorkspace());
        view_->setOffset(QPointF(range.maxX - value, view_->offset().y()));
    });
    connect(vbar_, &QScrollBar::valueChanged, this, [this](int value) {
        if (syncing_ || !view_) {
            return;
        }
        const OffsetRange range = offsetRangeFor(
            view_->displayDocumentSize(), view_->zoom(), QSizeF(view_->size()), view_->freePan(),
            kCanvasRevealMarginPx, view_->snapToWorkspace());
        view_->setOffset(QPointF(view_->offset().x(), range.maxY - value));
    });
}

bool CanvasScrollBars::eventFilter(QObject* watched, QEvent* event)
{
    if (watched != rulerCorner_ || !view_) return QWidget::eventFilter(watched, event);
    if (event->type() == QEvent::MouseButtonPress) {
        auto* mouse = static_cast<QMouseEvent*>(event);
        if (mouse->button() == Qt::LeftButton) {
            originDragging_ = true;
            return true;
        }
    } else if (event->type() == QEvent::MouseButtonRelease && originDragging_) {
        originDragging_ = false;
        auto* mouse = static_cast<QMouseEvent*>(event);
        const QPointF local = view_->mapFromGlobal(mouse->globalPosition());
        if (view_->rect().contains(local.toPoint())) {
            const QPointF image = view_->widgetToImage(local);
            view_->setRulerOrigin(snap_ ? snap_(image, true) : image);
        }
        return true;
    } else if (event->type() == QEvent::MouseMove && originDragging_) {
        return true;
    }
    return QWidget::eventFilter(watched, event);
}

void CanvasScrollBars::setView(ImageView* view)
{
    if (view_ == view) {
        syncFromView();
        return;
    }
    if (view_) {
        disconnect(view_, nullptr, this, nullptr);
        view_->hide();
        grid_->removeWidget(view_);
    }
    view_ = view;
    if (view_) {
        view_->setParent(this);
        grid_->addWidget(view_, 1, 1);
        view_->show();
        view_->setMeasureUnit(RulerUnit(unit_), traditionalPoints_);
        view_->setPpiProvider(ppi_);
        connect(view_, &ImageView::viewChanged, this, [this]() { syncFromView(); });
        connect(view_, &ImageView::mouseMoved, this, [this](const QPointF& imagePos) {
            hruler_->setCursorPosition(imagePos);
            vruler_->setCursorPosition(imagePos);
        });
    }
    hruler_->setView(view_);
    vruler_->setView(view_);
    syncFromView();
}

void CanvasScrollBars::setRulerUnit(RulerUnit unit, bool traditionalPoints)
{
    for (CanvasRuler* ruler : {hruler_, vruler_}) {
        ruler->setUnit(unit);
        ruler->setTraditionalPoints(traditionalPoints);
    }
    unit_ = int(unit);
    traditionalPoints_ = traditionalPoints;
    if (view_) {
        view_->setMeasureUnit(unit, traditionalPoints);
    }
}

void CanvasScrollBars::setSnapProvider(const std::function<QPointF(const QPointF&, bool)>& snap)
{
    snap_ = snap;
    hruler_->setSnapProvider(snap);
    vruler_->setSnapProvider(snap);
}

void CanvasScrollBars::setPpiProvider(const std::function<double()>& ppi)
{
    hruler_->setPpiProvider(ppi);
    vruler_->setPpiProvider(ppi);
    ppi_ = ppi;
    if (view_) {
        view_->setPpiProvider(ppi);
    }
}

void CanvasScrollBars::setRulersVisible(bool on)
{
    hruler_->setVisible(on);
    vruler_->setVisible(on);
    rulerCorner_->setVisible(on);
}

void CanvasScrollBars::resizeEvent(QResizeEvent* event)
{
    syncFromView();
    QWidget::resizeEvent(event);
}

void CanvasScrollBars::syncFromView()
{
    if (!view_ || syncing_) {
        return;
    }
    syncing_ = true;
    hruler_->update();
    vruler_->update();

    const double zoom = view_->zoom();
    const QSizeF imageSize = view_->displayDocumentSize();
    // A workspace snap lock pins the canvas to the centre and offers no pan
    // range, so the bars and their corner hide; otherwise they stay visible even
    // when the document fits, since the canvas is pannable within the reveal
    // margin. The bars remain a projection of the shared range either way.
    const bool locked = view_->workspaceSnapLocked();
    hbar_->setVisible(!locked);
    vbar_->setVisible(!locked);
    corner_->setVisible(!locked);

    const OffsetRange range = offsetRangeFor(imageSize, zoom, QSizeF(view_->size()),
                                             view_->freePan(), kCanvasRevealMarginPx,
                                             view_->snapToWorkspace());
    {
        const QSignalBlocker blockH(hbar_);
        const QSignalBlocker blockV(vbar_);
        const int rangeX = int(std::lround(std::max(0.0, range.maxX - range.minX)));
        const int rangeY = int(std::lround(std::max(0.0, range.maxY - range.minY)));
        hbar_->setRange(0, rangeX);
        hbar_->setPageStep(std::max(1, view_->width()));
        hbar_->setSingleStep(std::max(1, view_->width() / 10));
        hbar_->setValue(int(std::lround(range.maxX - view_->offset().x())));
        vbar_->setRange(0, rangeY);
        vbar_->setPageStep(std::max(1, view_->height()));
        vbar_->setSingleStep(std::max(1, view_->height() / 10));
        vbar_->setValue(int(std::lround(range.maxY - view_->offset().y())));
    }

    syncing_ = false;
}

} // namespace pictura

#include "moc_canvas_scrollbars.cpp"
