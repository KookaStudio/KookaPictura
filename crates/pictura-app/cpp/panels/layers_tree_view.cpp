#include "layers_tree_view.h"

#include "icons.h"
#include "layer_drag_mime.h"
#include "layers_panel_model.h"

#include <QtGui/QDragEnterEvent>
#include <QtGui/QDragLeaveEvent>
#include <QtGui/QDragMoveEvent>
#include <QtGui/QDropEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QApplication>

namespace pictura {

LayersTreeView::LayersTreeView(QWidget* parent)
    : QTreeView(parent)
{
    setDragEnabled(true);
    setAcceptDrops(true);
    // The view draws the CS6 drop indicator itself; Qt's stock primitive is
    // off so only the custom line/outline shows.
    setDropIndicatorShown(false);
    setDragDropMode(QAbstractItemView::DragDrop);
    setDefaultDropAction(Qt::MoveAction);
    // Hover tracking feeds State_MouseOver to the effect rows' highlight.
    viewport()->setAttribute(Qt::WA_Hover);
}

void LayersTreeView::setDragPathsProvider(std::function<QStringList()> provider)
{
    dragPaths_ = std::move(provider);
}

void LayersTreeView::setPathResolver(std::function<QString(const QModelIndex&)> resolver)
{
    pathForIndex_ = std::move(resolver);
}

void LayersTreeView::setDropHandler(std::function<bool(const QString&, const QString&, int, bool)> handler)
{
    dropHandler_ = std::move(handler);
}

void LayersTreeView::setDropValidator(std::function<bool(const QString&, const QString&, int, bool)> validator)
{
    dropValidator_ = std::move(validator);
}

bool LayersTreeView::isOwnLayerDrag(const QMimeData* mime) const
{
    return mime->hasFormat(kLayerMimeType) && layerDragSource(mime) == dragSource_;
}

void LayersTreeView::setEffectDropHandlers(std::function<bool(const QString&, const QString&, bool)> validator,
                                           std::function<bool(const QString&, const QString&, bool)> handler)
{
    effectDropValidator_ = std::move(validator);
    effectDropHandler_ = std::move(handler);
}

bool LayersTreeView::isOwnEffectDrag(const QMimeData* mime) const
{
    return mime->hasFormat(kLayerEffectMimeType) && layerDragSource(mime) == dragSource_;
}

void LayersTreeView::enterDragCursor()
{
    dragCursor_ = viewport()->cursor();
    viewport()->setCursor(pictura::cursor(Qt::ClosedHandCursor));
}

void LayersTreeView::setDragRunnerForTest(std::function<Qt::DropAction(QDrag*)> runner)
{
    dragRunner_ = std::move(runner);
}

int LayersTreeView::dropIndicatorKindForTest() const
{
    if (dropMode_ < 0 || dropRect_.isEmpty()) {
        return 0;
    }
    return dropMode_ == 2 ? 2 : 1;
}

int LayersTreeView::dropModeAtForTest(const QPoint& pos) const
{
    int mode = 0;
    dropTargetFor(pos, &mode);
    return mode;
}

void LayersTreeView::paintEvent(QPaintEvent* event)
{
    QTreeView::paintEvent(event);
    if (dropMode_ < 0 || dropRect_.isEmpty()) {
        return;
    }
    QPainter painter(viewport());
    painter.setPen(QPen(QColor(0x33, 0x99, 0xDD), 1));
    painter.setBrush(Qt::NoBrush);
    if (dropMode_ == 2) {
        painter.drawRect(dropRect_.adjusted(0, 0, -1, -1));
    } else {
        const int y = dropMode_ == 0 ? dropRect_.top() : dropRect_.bottom();
        painter.drawLine(dropRect_.left(), y, dropRect_.right(), y);
    }
}

void LayersTreeView::mousePressEvent(QMouseEvent* event)
{
    const QModelIndex index = indexAt(event->position().toPoint());
    pressedSyntheticPath_.clear();
    if (event->button() == Qt::LeftButton && index.isValid()
        && index.data(SyntheticRole).toBool() && pathForIndex_) {
        pressedSyntheticPath_ = pathForIndex_(index);
        pressedSyntheticText_ = index.data(Qt::DisplayRole).toString();
        pressPos_ = event->position().toPoint();
    }
    QTreeView::mousePressEvent(event);
    if (event->button() != Qt::LeftButton || !index.isValid()
        || !index.data(SyntheticRole).toBool()) {
        return;
    }
    const QModelIndex layer = owningLayerIndex(index);
    if (layer.isValid()) {
        // Set current before selecting: the panel's writeTarget() ignores a
        // selection change while the current row is still synthetic, and a
        // second select on the already-selected layer emits nothing.
        // A synthetic row is display-only, so the press makes its owning
        // layer the single selection; modifiers are not propagated.
        selectionModel()->setCurrentIndex(
            layer, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
    }
}

void LayersTreeView::mouseMoveEvent(QMouseEvent* event)
{
    if (pressedSyntheticPath_.contains(QLatin1String("/@fx"))
        && event->buttons().testFlag(Qt::LeftButton)) {
        if ((event->position().toPoint() - pressPos_).manhattanLength()
            >= QApplication::startDragDistance()) {
            startDrag(Qt::MoveAction | Qt::CopyAction);
        }
        return;
    }
    QTreeView::mouseMoveEvent(event);
}

void LayersTreeView::mouseReleaseEvent(QMouseEvent* event)
{
    QTreeView::mouseReleaseEvent(event);
    if (event->button() == Qt::LeftButton) {
        pressedSyntheticPath_.clear();
    }
}

void LayersTreeView::startDrag(Qt::DropActions)
{
    QStringList paths = dragPathsForStart();
    if (paths.isEmpty()) {
        pressedSyntheticPath_.clear();
        return;
    }
    auto* drag = new QDrag(this);
    std::unique_ptr<QWidget> bannerWindow;
    if (paths.first().contains(QLatin1String("/@fx"))) {
        drag->setMimeData(makeEffectDragMime(dragSource_, paths.first()));
        const auto banner = [this](const char* action) {
            return QCoreApplication::translate("LayersPanel", action)
                .arg(pressedSyntheticText_);
        };
        const QString move = banner(QT_TRANSLATE_NOOP("LayersPanel", "Move %1"));
        const QString copy = banner(QT_TRANSLATE_NOOP("LayersPanel", "Copy %1"));
        const qreal ratio = devicePixelRatioF();
        const bool altHeld =
            QGuiApplication::queryKeyboardModifiers().testFlag(Qt::AltModifier);
        const QString start = altHeld ? copy : move;
        const QString platform = QGuiApplication::platformName();
        if (platform == QLatin1String("wayland") || platform == QLatin1String("cocoa")) {
            // ponytail: Wayland does not let an application place a window at
            // the pointer, so the banner is the drag pixmap here (and on
            // macOS) and keeps its starting text.
            drag->setPixmap(effectDragBanner(start, font(), palette(), ratio));
            drag->setHotSpot(QPoint(-12, -12));
        } else {
            bannerWindow = showEffectDragBanner(drag, this, start, move, copy);
        }
        drag->setProperty("bannerText", start);
    } else {
        drag->setMimeData(makeLayerDragMime(dragSource_, paths));
    }
    enterDragCursor();
    // Copy is offered for a drop on another document's tab or canvas.
    if (dragRunner_) {
        dragRunner_(drag);
        drag->deleteLater();
    } else {
        drag->exec(Qt::MoveAction | Qt::CopyAction, Qt::MoveAction);
    }
    bannerWindow.reset();
    leaveDragCursor();
    pressedSyntheticPath_.clear();
}

void LayersTreeView::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->mimeData()->hasFormat(kLayerEffectMimeType)) {
        if (!isOwnEffectDrag(event->mimeData())) {
            event->ignore();
            return;
        }
        setState(QAbstractItemView::DraggingState);
        event->acceptProposedAction();
        return;
    }
    if (event->mimeData()->hasFormat(kLayerMimeType) && !isOwnLayerDrag(event->mimeData())) {
        event->ignore();
        return;
    }
    if (event->mimeData()->hasFormat(kLayerMimeType)) {
        // Enter the dragging state so the drop indicator paints (the base
        // implementation would do this, but we handle the drag ourselves).
        setState(QAbstractItemView::DraggingState);
        event->acceptProposedAction();
    } else {
        QTreeView::dragEnterEvent(event);
    }
}

void LayersTreeView::dragLeaveEvent(QDragLeaveEvent* event)
{
    clearDropIndicator();
    QTreeView::dragLeaveEvent(event);
}

void LayersTreeView::dragMoveEvent(QDragMoveEvent* event)
{
    if (event->mimeData()->hasFormat(kLayerEffectMimeType)) {
        const QPoint pos = event->position().toPoint();
        const Qt::DropAction action = effectDropAction(event->modifiers());
        const QString target =
            effectDropTarget(event->mimeData(), pos, action == Qt::CopyAction);
        if (target.isEmpty()) {
            clearDropIndicator();
            event->ignore();
            return;
        }
        dropRect_ = visualRect(owningLayerIndex(indexAt(pos)));
        dropMode_ = 2;
        viewport()->update();
        event->setDropAction(action);
        event->accept();
        return;
    }
    if (event->mimeData()->hasFormat(kLayerMimeType) && !isOwnLayerDrag(event->mimeData())) {
        clearDropIndicator();
        event->ignore();
        return;
    }
    if (!event->mimeData()->hasFormat(kLayerMimeType) || !dropValidator_ || !pathForIndex_) {
        QTreeView::dragMoveEvent(event);
        return;
    }
    // Let Qt resolve the row under the cursor and its drop position first;
    // then veto invalid targets so the indicator only marks a legal drop.
    QTreeView::dragMoveEvent(event);
    int mode = 0;
    const QPoint pos = event->position().toPoint();
    const QString target = dropTargetFor(pos, &mode);
    const QStringList dragged =
        QString::fromUtf8(event->mimeData()->data(kLayerMimeType))
            .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    const bool copy = layerDropCopies(event->modifiers(), dragged);
    if (!dragged.isEmpty() && dropValidator_(dragged.first(), target, mode, copy)) {
        const QModelIndex index = indexAt(pos);
        dropRect_ = index.isValid() ? visualRect(index)
                                    : QRect(0, pos.y(), viewport()->width(), 1);
        dropMode_ = mode;
        viewport()->update();
        event->setDropAction(copy ? Qt::CopyAction : Qt::MoveAction);
        event->accept();
    } else {
        clearDropIndicator();
        event->ignore();
    }
}

void LayersTreeView::dropEvent(QDropEvent* event)
{
    clearDropIndicator();
    if (event->mimeData()->hasFormat(kLayerEffectMimeType)) {
        const Qt::DropAction action = effectDropAction(event->modifiers());
        const QString target = effectDropTarget(event->mimeData(), event->position().toPoint(),
                                                action == Qt::CopyAction);
        if (target.isEmpty()
            || !effectDropHandler_(QString::fromUtf8(event->mimeData()->data(kLayerEffectMimeType)),
                                   target, action == Qt::CopyAction)) {
            event->ignore();
            return;
        }
        event->setDropAction(action);
        event->accept();
        return;
    }
    if (event->mimeData()->hasFormat(kLayerMimeType) && !isOwnLayerDrag(event->mimeData())) {
        event->ignore();
        return;
    }
    if (!event->mimeData()->hasFormat(kLayerMimeType) || !dropHandler_ || !pathForIndex_) {
        QTreeView::dropEvent(event);
        return;
    }
    int mode = 0;
    const QString target = dropTargetFor(event->position().toPoint(), &mode);
    const QStringList dragged =
        QString::fromUtf8(event->mimeData()->data(kLayerMimeType))
            .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
    // ponytail: only the current row is dragged; a multi-row drag would need
    // path re-sequencing as each move shifts the survivors.
    const bool copy = layerDropCopies(event->modifiers(), dragged);
    if (dragged.isEmpty()
        || (dropValidator_ && !dropValidator_(dragged.first(), target, mode, copy))) {
        event->ignore();
        return;
    }
    dropHandler_(dragged.first(), target, mode, copy);
    event->setDropAction(copy ? Qt::CopyAction : Qt::MoveAction);
    event->accept();
}

Qt::DropAction LayersTreeView::effectDropAction(Qt::KeyboardModifiers modifiers)
{
    return modifiers.testFlag(Qt::AltModifier) ? Qt::CopyAction : Qt::MoveAction;
}

bool LayersTreeView::layerDropCopies(Qt::KeyboardModifiers modifiers, const QStringList& dragged)
{
    return modifiers.testFlag(Qt::AltModifier) && !dragged.isEmpty()
        && !dragged.first().contains(QLatin1String("/@sf/"));
}

QString LayersTreeView::effectDropTarget(const QMimeData* mime, const QPoint& pos, bool copy) const
{
    const QModelIndex index = indexAt(pos);
    if (!isOwnEffectDrag(mime) || !index.isValid() || !pathForIndex_ || !effectDropValidator_
        || !effectDropHandler_) {
        return {};
    }
    const QString target = owningLayerPath(pathForIndex_(index));
    const QString dragged = QString::fromUtf8(mime->data(kLayerEffectMimeType));
    return effectDropValidator_(dragged, target, copy) ? target : QString();
}

QModelIndex LayersTreeView::owningLayerIndex(QModelIndex index)
{
    while (index.isValid() && index.data(SyntheticRole).toBool()) {
        index = index.parent();
    }
    return index;
}

QStringList LayersTreeView::dragPathsForStart() const
{
    if (!pressedSyntheticPath_.isEmpty()) {
        if (!pressedSyntheticPath_.contains(QStringLiteral("/@sf/"))
            && !pressedSyntheticPath_.contains(QStringLiteral("/@fx"))) {
            return {};
        }
        return QStringList{pressedSyntheticPath_};
    }
    return dragPaths_ ? dragPaths_() : QStringList{};
}

QString LayersTreeView::dropTargetFor(const QPoint& pos, int* mode) const
{
    const QModelIndex index = indexAt(pos);
    *mode = dropPositionFor(pos, index);
    return index.isValid() ? pathForIndex_(index) : QString();
}

int LayersTreeView::dropPositionFor(const QPoint& pos, const QModelIndex& index) const
{
    if (!index.isValid()) {
        return 1;
    }
    const QRect rect = visualRect(index);
    const int offset = pos.y() - rect.top();
    if (index.data(KindRole).toString() != QLatin1String("group")) {
        return offset < rect.height() / 2 ? 0 : 1;
    }
    const int edge = qMax(2, rect.height() / 4);
    if (offset < edge) {
        return 0;
    }
    if (rect.bottom() - pos.y() < edge) {
        return 1;
    }
    return 2;
}

void LayersTreeView::clearDropIndicator()
{
    if (dropMode_ < 0 && dropRect_.isNull()) {
        return;
    }
    dropMode_ = -1;
    dropRect_ = QRect();
    viewport()->update();
}

} // namespace pictura
