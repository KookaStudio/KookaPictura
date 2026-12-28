#include "accessibility.h"
#include <QtGui/QKeyEvent>
#include "panel_column.h"

#include "panel_column_internal.h"

#include "icons.h"
#include "panel_group.h"
#include "theme.h"

#include <QtCore/QEvent>
#include <QtCore/QJsonObject>
#include <QtCore/QMetaObject>
#include <QtCore/QRect>
#include <QtCore/QSize>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QCursor>
#include <QtGui/QFontMetrics>
#include <QtGui/QGuiApplication>
#include <QtGui/QHideEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPaintEvent>
#include <QtGui/QPalette>
#include <QtGui/QResizeEvent>
#include <QtGui/QScreen>
#include <QtGui/QShowEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QBoxLayout>
#include <QtWidgets/QFrame>
#include <QtWidgets/QGraphicsOpacityEffect>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenu>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

namespace {

bool gForceChildOverlayForTest = false;

// A small bottom-right grip that resizes its owning `PanelFloat`. Unlike
// `QSizeGrip` it never touches the top-level window (the main window); it only
// grows or shrinks the overlay, clamped to the overlay's minimum size.
class PanelResizeGrip : public QWidget {
public:
    explicit PanelResizeGrip(PanelFloat* overlay)
        : QWidget(overlay), overlay_(overlay)
    {
        setFocusPolicy(Qt::TabFocus);
        accessibility::setPaintedRole(this, QAccessible::Grip);
        setAccessibleName(tr("Resize floating panel"));
        setObjectName(QStringLiteral("panelFloatSizeGrip"));
        setAttribute(Qt::WA_StyledBackground, true);
        setCursor(pictura::cursor(Qt::SizeFDiagCursor));
        setFixedSize(14, 14);
        setToolTip(QObject::tr("Resize"));
    }
    QSize sizeHint() const override { return QSize(14, 14); }

protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        if (!accessibility::resizeGrip(this, event))
            QWidget::keyPressEvent(event);
    }

    void paintEvent(QPaintEvent*) override
    {
        // The classic diagonal grip lines, mirroring the native QSizeGrip.
        QPainter painter(this);
        painter.setPen(palette().color(QPalette::WindowText));
        for (int i = 0; i < 3; ++i) {
            const int offset = 3 + i * 4;
            painter.drawLine(width() - offset, height() - 2, width() - 2, height() - offset);
        }
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        if (event->button() != Qt::LeftButton) {
            return;
        }
        pressGlobal_ = event->globalPosition().toPoint();
        startSize_ = overlay_->size();
        event->accept();
    }

    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (!(event->buttons() & Qt::LeftButton)) {
            return;
        }
        const QPoint delta = event->globalPosition().toPoint() - pressGlobal_;
        const QSize next = (startSize_ + QSize(delta.x(), delta.y()))
                               .expandedTo(overlay_->minimumSize());
        overlay_->resize(next);
        event->accept();
    }

    void mouseReleaseEvent(QMouseEvent* event) override { event->accept(); }

private:
    PanelFloat* overlay_;
    QPoint pressGlobal_;
    QSize startSize_;
};

class PanelEdgeGrip : public QWidget {
public:
    explicit PanelEdgeGrip(PanelFlyout* flyout)
        : QWidget(flyout), flyout_(flyout)
    {
        setFocusPolicy(Qt::TabFocus);
        accessibility::setPaintedRole(this, QAccessible::Grip);
        setAccessibleName(tr("Resize panel edge"));
        setAttribute(Qt::WA_NoSystemBackground, true);
    }
    void setEdges(Qt::Edges edges)
    {
        edges_ = edges;
        const auto shape = !edges.testFlag(Qt::BottomEdge) ? Qt::SizeHorCursor
            : edges.testFlag(Qt::LeftEdge) ? Qt::SizeBDiagCursor
            : edges.testFlag(Qt::RightEdge) ? Qt::SizeFDiagCursor : Qt::SizeVerCursor;
        setCursor(pictura::cursor(shape));
    }

protected:
    void keyPressEvent(QKeyEvent* event) override
    {
        if (!accessibility::resizeGrip(this, event))
            QWidget::keyPressEvent(event);
    }

    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;

private:
    PanelFlyout* flyout_;
    Qt::Edges edges_;
    bool dragging_ = false;
    QPoint pressGlobal_;
    QRect startGeom_;
};

} // namespace

bool PanelFloat::overlayUsesTopLevel()
{
    if (gForceChildOverlayForTest) {
        return false;
    }
    return !QGuiApplication::platformName().contains(QStringLiteral("wayland"),
                                                     Qt::CaseInsensitive);
}

void PanelFloat::setForceChildOverlayForTest(bool force)
{
    gForceChildOverlayForTest = force;
}

bool PanelFloat::childOverlayForcedForTest()
{
    return gForceChildOverlayForTest;
}

PanelFlyout::PanelFlyout(QWidget* parent)
    : QWidget(parent)
{
    // The flyout is a persistent overlay, not a popup: outside presses must not
    // dismiss it. Mirror PanelFloat's platform-adaptive hosting so the top-level
    // window can be positioned freely and the child overlay stays in the frame.
    if (PanelFloat::overlayUsesTopLevel()) {
        setWindowFlags(Qt::Tool | Qt::FramelessWindowHint);
    } else {
        setWindowFlags(Qt::Widget);
    }
    setAttribute(Qt::WA_StyledBackground, true);
    // A panel flyout is a widget-column presentation; use the same width floor
    // as a docked column.
    setMinimumWidth(PanelFloat::kFloatMinWidth);
    resizeGrip_ = new PanelEdgeGrip(this);
    resizeGrip_->setObjectName(QStringLiteral("panelIconFlyoutResizeGrip"));
    bottomGrip_ = new PanelEdgeGrip(this);
    cornerGrip_ = new PanelEdgeGrip(this);
    setResizeEdge(true);
}

void PanelFlyout::setResizeEdge(bool left)
{
    resizeLeft_ = left;
    const auto side = left ? Qt::LeftEdge : Qt::RightEdge;
    static_cast<PanelEdgeGrip*>(resizeGrip_)->setEdges(side);
    static_cast<PanelEdgeGrip*>(bottomGrip_)->setEdges(Qt::BottomEdge);
    static_cast<PanelEdgeGrip*>(cornerGrip_)->setEdges(side | Qt::BottomEdge);
    updateResizeGrip();
}

void PanelFlyout::updateResizeGrip()
{
    if (!resizeGrip_) {
        return;
    }
    constexpr int side = 4;
    constexpr int corner = 12;
    const int bottom = height() - kBottomGripHeight;
    resizeGrip_->setGeometry(resizeLeft_ ? 0 : width() - side, 0, side, bottom);
    bottomGrip_->setGeometry(0, bottom, width(), kBottomGripHeight);
    cornerGrip_->setGeometry(resizeLeft_ ? 0 : width() - corner, bottom, corner, kBottomGripHeight);
    for (auto* grip : {resizeGrip_, bottomGrip_, cornerGrip_}) {
        grip->show();
        grip->raise();
    }
}

void PanelFlyout::watchRailButton(PanelColumn* column, QWidget* button)
{
    for (const auto& widget : anchorWidgets_) {
        if (widget) {
            widget->removeEventFilter(this);
        }
    }
    anchorWidgets_.clear();
    rail_ = button ? column : nullptr;
    // Moving a splitter pane or the shell changes the button's screen
    // coordinates without delivering a move event to the button itself.
    for (QWidget* widget = button; widget; widget = widget->parentWidget()) {
        widget->installEventFilter(this);
        anchorWidgets_.append(widget);
        if (widget->isWindow()) {
            break;
        }
    }
    if (rail_) {
        schedulePlacement();
    }
}

bool PanelFlyout::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::Move || event->type() == QEvent::Resize
        || event->type() == QEvent::LayoutRequest) {
        schedulePlacement();
    }
    return QWidget::eventFilter(watched, event);
}

void PanelFlyout::schedulePlacement()
{
    if (placementPending_) {
        return;
    }
    // A splitter change can move several ancestors in the same layout pass.
    placementPending_ = true;
    QTimer::singleShot(0, this, [this]() {
        placementPending_ = false;
        if (rail_ && isVisible()) {
            rail_->reclampFlyout();
        }
    });
}

void PanelFlyout::hideEvent(QHideEvent* event)
{
    watchRailButton(nullptr, nullptr);
    QWidget::hideEvent(event);
    if (onHidden) {
        onHidden();
    }
}

void PanelFlyout::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    updateResizeGrip();
}

PanelFloat::PanelFloat(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("panelFloat"));
    // Wayland ignores a client's `move()` of a top-level window, so an overlay
    // there must be an in-window child the parent can reposition. Everywhere
    // else it is a frameless `Qt::Tool` top-level parented to (transient for)
    // the main window: no title bar, no decorations, no taskbar entry, and it
    // may move anywhere on the screen. The parent keeps either kind above the
    // frame and hidden with it.
    if (overlayUsesTopLevel()) {
        setWindowFlags(Qt::Tool | Qt::FramelessWindowHint);
    } else {
        setWindowFlags(Qt::Widget);
    }
    setAttribute(Qt::WA_StyledBackground, true);
    setMinimumWidth(kFloatMinWidth);
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(1, 1, 1, 1);
    layout->setSpacing(0);
    // The grip resizes this overlay, never the main window.
    sizeGrip_ = new PanelResizeGrip(this);
}

void PanelFloat::setContent(QWidget* content)
{
    if (!content) {
        return;
    }
    content_ = content;
    if (auto* layout = qobject_cast<QBoxLayout*>(this->layout())) {
        layout->addWidget(content);
    }
}

void PanelFloat::setGroup(PanelGroup* group)
{
    group_ = group;
    if (group_) {
        setContent(group_);
        group_->setFloating(true);
        if (QToolButton* close = group_->floatCloseButton()) {
            QObject::connect(close, &QToolButton::clicked, this, [this]() {
                if (onClose) {
                    onClose();
                }
            });
        }
        QObject::connect(group_, &PanelGroup::collapsedToIconsChanged, this,
                         [this](bool) { syncToContent(); });
    }
}

void PanelFloat::setResizable(bool on)
{
    resizable_ = on;
    if (sizeGrip_) {
        sizeGrip_->setVisible(on);
    }
    if (on) {
        return;
    }
    // A non-resizable overlay takes the minimum its content needs. The tools
    // column drops the widget-column width floor so it can hug the tool grid.
    setMinimumWidth(0);
    setMinimumHeight(0);
    if (content_) {
        const int w = qMax(content_->minimumWidth(), content_->minimumSizeHint().width());
        const int h = qMax(content_->minimumHeight(), content_->minimumSizeHint().height());
        resize(qMax(1, w), qMax(1, h));
    }
}

void PanelFloat::syncToContent()
{
    if (group_) {
        if (group_->isCollapsedToIcons()) {
            // Icon mode hugs the icon row on both axes: hide the resize grip and
            // drop the normal-width floor, otherwise a body-wide residue is left
            // around the icons.
            if (sizeGrip_) {
                sizeGrip_->setVisible(false);
            }
            const int w = qMax(1, group_->sizeHint().width());
            const int h = qMax(group_->sizeHint().height(), kFloatIconMinHeight);
            setMinimumWidth(w);
            setMinimumHeight(h);
            resize(w, h);
            return;
        }
        // Expanded: restore the grip and the shared normal minimum width, keep a
        // top-bar + tab-bar height floor, and grow to fit the group.
        setMinimumWidth(kFloatMinWidth);
        setMinimumHeight(kFloatMinHeight);
        if (sizeGrip_) {
            sizeGrip_->setVisible(resizable_);
        }
        const int target = group_->sizeHint().height();
        if (target > height()) {
            resize(qMax(width(), kFloatMinWidth), target);
        }
        return;
    }
    // A whole-column overlay has no group; snap to the hosted column's content.
    auto* column = qobject_cast<PanelColumn*>(content_);
    if (!column) {
        return;
    }
    if (column->isToolsColumn()) {
        // A non-resizable tools overlay hugs its content: the 1<->2 column flip
        // changes the grid's width and height, so re-fit both axes. The re-fit
        // runs after the layout pass (deferred by the caller), so the hint is
        // the flipped arrangement's, not the previous mode's.
        if (content_->layout()) {
            content_->layout()->invalidate();
            content_->layout()->activate();
        }
        content_->updateGeometry();
        // The tools column wraps its content in a scroll area for the docked
        // frame; a floating overlay still hugs the full tool grid. The column's
        // size hint comes from that scroll area and is much shorter than the
        // grid, so use the tools requirement (title row + grip + full content)
        // for the height instead.
        const int w = qMax(content_->minimumWidth(), content_->minimumSizeHint().width());
        const int h = qMax(content_->minimumHeight(), column->toolsRequiredHeight());
        // Fix the size: a pinned height keeps a frame re-clamp from shrinking
        // the grid to the scroll host's hint, and a fixed width keeps the
        // window from being dragged wider. Cocoa makes a frameless window with
        // a size range user-resizable, which left an empty strip (#1784).
        setFixedSize(qMax(1, w), qMax(1, h));
        return;
    }
    if (!column->railMode()) {
        return;
    }
    setMinimumHeight(kFloatIconMinHeight);
    resize(qMax(kFloatMinWidth, column->minimumWidth()),
           qMax(column->minimumSizeHint().height(), kFloatIconMinHeight));
}

void PanelFloat::setDragDimmed(bool dimmed)
{
    if (isWindow()) {
        setWindowOpacity(dimmed ? 0.6 : 1.0);
        return;
    }
    if (dimmed && !opacityEffect_) {
        opacityEffect_ = new QGraphicsOpacityEffect(this);
        opacityEffect_->setOpacity(0.6);
        setGraphicsEffect(opacityEffect_);
    } else if (!dimmed && opacityEffect_) {
        // Deletes the effect.
        setGraphicsEffect(nullptr);
        opacityEffect_ = nullptr;
    }
}

qreal PanelFloat::dragOpacityForTest() const
{
    if (isWindow()) {
        return windowOpacity();
    }
    return opacityEffect_ ? opacityEffect_->opacity() : 1.0;
}

void PanelFloat::showTabIndicator(PanelGroup* group, int index)
{
    QTabBar* bar = group ? group->tabBar() : nullptr;
    if (!bar) {
        return;
    }
    if (!indicator_) {
        // Same `#2a7fff` mark as the docked column's indicator, owned by the
        // float because the docked indicator cannot reach outside its viewport.
        indicator_ = new QWidget(this);
        indicator_->setObjectName(QStringLiteral("panelFloatDropIndicator"));
        indicator_->setAttribute(Qt::WA_TransparentForMouseEvents);
    }
    const int x = group->tabInsertionX(index);
    const QPoint origin = bar->mapTo(this, QPoint(x, 0));
    indicator_->setGeometry(QRect(origin.x() - 1, origin.y(), 3, bar->height()));
    indicator_->show();
    indicator_->raise();
}

void PanelFloat::hideTabIndicator()
{
    if (indicator_) {
        indicator_->hide();
    }
}

bool PanelFloat::event(QEvent* event)
{
    if (event->type() == QEvent::Move || event->type() == QEvent::Resize) {
        emit geometryChanged(QRect(mapToGlobal(QPoint()), size()));
    }
    if (event->type() == QEvent::ZOrderChange) {
        ++raiseCount_;
    }
    return QWidget::event(event);
}

void PanelFloat::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    if (!sizeGrip_) {
        return;
    }
    sizeGrip_->resize(sizeGrip_->sizeHint());
    sizeGrip_->move(width() - sizeGrip_->width() - 2, height() - sizeGrip_->height() - 2);
    sizeGrip_->raise();
}

void PanelEdgeGrip::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) {
        return;
    }
    dragging_ = true;
    pressGlobal_ = event->globalPosition().toPoint();
    startGeom_ = flyout_->geometry();
    event->accept();
}

void PanelEdgeGrip::mouseMoveEvent(QMouseEvent* event)
{
    if (!dragging_ || !(event->buttons() & Qt::LeftButton)) {
        return;
    }
    // Geometry is screen-relative for tool windows and parent-relative for
    // child overlays. Global deltas stay stable as the grip itself moves.
    const QRect bounds = flyout_->isWindow() ? flyout_->screen()->availableGeometry()
                                              : flyout_->parentWidget()->rect();
    const QPoint delta = event->globalPosition().toPoint() - pressGlobal_;
    const QSize minimum = flyout_->minimumSize().expandedTo(QSize(1, 1));
    QRect next = startGeom_;
    if (edges_.testFlag(Qt::LeftEdge)) {
        const int limit = startGeom_.right() - minimum.width() + 1;
        next.setLeft(qBound(qMin(bounds.left(), limit), startGeom_.left() + delta.x(), limit));
    } else if (edges_.testFlag(Qt::RightEdge)) {
        const int limit = startGeom_.left() + minimum.width() - 1;
        next.setRight(qBound(limit, startGeom_.right() + delta.x(), qMax(limit, bounds.right())));
    }
    if (edges_.testFlag(Qt::BottomEdge)) {
        // A child layout can report its content floor only through the hint.
        const int heightFloor = qMax(minimum.height(), flyout_->minimumSizeHint().height());
        const int limit = startGeom_.top() + heightFloor - 1;
        next.setBottom(qBound(limit, startGeom_.bottom() + delta.y(), qMax(limit, bounds.bottom())));
    }
    flyout_->setGeometry(next);
    event->accept();
}

void PanelEdgeGrip::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() == Qt::LeftButton) {
        dragging_ = false;
        event->accept();
    }
}

} // namespace pictura
