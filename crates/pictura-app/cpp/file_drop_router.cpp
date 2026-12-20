#include "file_drop_router.h"

#include "frame.h"
#include "frame_place.h"
#include "frame_transfer.h"
#include "channel_drag.h"
#include "document_window.h"
#include "image_view.h"
#include "move_drag.h"
#include "selection_drag.h"
#include "panels/layers_panel_internal.h"
#include "panels/styles_panel.h"

#include "api/layers_bridge.h"
#include "api/selection_bridge.h"
#include "api/engine_bridge.h"
#include "api/view_bridge.h"

#include <QtCore/QEvent>
#include <QtCore/QtMath>
#include <algorithm>
#include <cstddef>
#include <optional>
#include <utility>
#include <QtCore/QFileInfo>
#include <QtCore/QMimeData>
#include <QtCore/QTimer>
#include <QtCore/QUrl>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QDragMoveEvent>
#include <QtGui/QDropEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QTabBar>

namespace pictura {

FileDropRouter::FileDropRouter(PicturaMainWindow* frame)
    : QObject(frame), frame_(frame)
{
}

QStringList layerDragCopyPaths(const QStringList& target, const QString& dragged)
{
    if (dragged.isEmpty()) {
        return {};
    }
    if (!target.contains(dragged)) {
        return {dragged};
    }
    QStringList paths;
    for (const QString& path : target) {
        const bool covered = std::any_of(target.cbegin(), target.cend(), [&path](const QString& other) {
            return other != path && path.startsWith(other + QLatin1Char('/'));
        });
        if (!covered) {
            paths.append(path);
        }
    }
    return paths.isEmpty() ? QStringList{dragged} : paths;
}

QStringList FileDropRouter::localPaths(const QMimeData* mime)
{
    QStringList paths;
    if (!mime) {
        return paths;
    }
    for (const QUrl& url : mime->urls()) {
        if (!url.isLocalFile()) {
            continue;
        }
        const QString path = url.toLocalFile();
        if (QFileInfo(path).isFile()) {
            paths.append(path);
        }
    }
    return paths;
}

int FileDropRouter::otherDocumentTabAt(const QPoint& globalPos)
{
    for (QWidget* w = QApplication::widgetAt(globalPos); w; w = w->parentWidget()) {
        auto* bar = qobject_cast<QTabBar*>(w);
        if (bar && bar->objectName() == QLatin1String("documentTabBar")) {
            const int tab = bar->tabAt(bar->mapFromGlobal(globalPos));
            return tab != bar->currentIndex() ? tab : -1;
        }
    }
    return -1;
}

bool FileDropRouter::otherDocumentAt(const QPoint& globalPos, const PictureView* source,
                                     QWidget* within)
{
    auto* frame = qobject_cast<PicturaMainWindow*>(within ? within->window() : nullptr);
    if (!frame) {
        for (QWidget* top : QApplication::topLevelWidgets()) {
            if (auto* main = qobject_cast<PicturaMainWindow*>(top)) {
                frame = main;
                break;
            }
        }
    }
    for (QWidget* w = QApplication::widgetAt(globalPos); w; w = w->parentWidget()) {
        if (auto* bar = qobject_cast<QTabBar*>(w)) {
            const int tab = bar->tabAt(bar->mapFromGlobal(globalPos));
            if (tab >= 0 && tab != bar->currentIndex()) {
                return true;
            }
        }
        if (auto* canvas = qobject_cast<ImageView*>(w)) {
            if (!frame) {
                continue;
            }
            PictureView* target = frame->viewForCanvas(canvas);
            if (target && target != source) {
                return true;
            }
        }
    }
    return false;
}

bool FileDropRouter::isOpenView(const void* view) const
{
    if (!view || !frame_) {
        return false;
    }
    for (int i = 0; i < frame_->documentCount(); ++i) {
        if (static_cast<const void*>(frame_->viewAt(i)) == view) {
            return true;
        }
    }
    return false;
}

namespace {

// Where a drop of a Move-tool payload puts its copies: centred on a tab, under
// the pointer on a canvas (the grab point carried in `mime`), or by the Shift
// rule. A payload without a grab point (a Layers-panel drag) keeps positions.
std::pair<DropPlacement, QPoint> dropPlacement(QObject* watched, const QDropEvent* drop)
{
    const std::optional<QPointF> grab = moveGrab(drop->mimeData());
    if (!grab) {
        return {DropPlacement::Keep, QPoint()};
    }
    if (drop->modifiers().testFlag(Qt::ShiftModifier)) {
        return {DropPlacement::Shift, QPoint()};
    }
    auto* canvas = qobject_cast<ImageView*>(watched);
    if (!canvas) {
        return {DropPlacement::Centre, QPoint()};
    }
    const QPointF travel = canvas->widgetToImage(drop->position()) - *grab;
    return {DropPlacement::Offset, QPoint(qRound(travel.x()), qRound(travel.y()))};
}

} // namespace

bool FileDropRouter::routeLayerDrag(QObject* watched, QEvent* event)
{
    auto* drag = static_cast<QDropEvent*>(event);
    const QMimeData* mime = drag->mimeData();
    if (!mime->hasFormat(kLayerMimeType)) {
        return false;
    }
    if (!qobject_cast<QTabBar*>(watched) && !qobject_cast<ImageView*>(watched)) {
        return false;
    }
    const void* source = layerDragSource(mime);
    if (!isOpenView(source)) {
        showDropZone(nullptr);
        drag->ignore();
        return true;
    }
    // Hovering a tab brings its document forward, as CS6 does, so the drop can
    // land on its tab or its canvas. The source tab is activated too, so a drag
    // that returns to it targets nothing rather than the last-hovered document.
    // A canvas is its own document's, whichever document is active (#1770).
    PictureView* target = dragTarget(watched, event);
    // A target that refuses the source's mode shows no frame and takes no drop.
    if (!target || target == source
        || refusesTransfer(*frame_, *static_cast<const PictureView*>(source), *target)) {
        showDropZone(nullptr);
        drag->ignore();
        return true;
    }
    if (event->type() == QEvent::Drop) {
        const QStringList paths =
            QString::fromUtf8(mime->data(kLayerMimeType)).split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        const auto [placement, offset] = dropPlacement(watched, drag);
        // The frame expands the dragged row to the source document's target;
        // the payload still carries one path.
        if (paths.isEmpty()
            || !frame_->copyLayersFromDocument(source, paths.first(), target, placement,
                                               offset)) {
            showDropZone(nullptr);
            drag->ignore();
            return true;
        }
    }
    // The white frame marks where the drop lands until it is released.
    showDropZone(event->type() == QEvent::Drop ? nullptr : canvasOf(watched));
    drag->setDropAction(Qt::CopyAction);
    drag->accept();
    return true;
}

QString FileDropRouter::effectDropLayerAt(const PictureView& view, const QString& dragged,
                                          const QPoint& imagePoint, bool copy)
{
    const QString target = auto_select_layer(view, imagePoint.x(), imagePoint.y(), false);
    if (target.isEmpty()
        || !layer_effects_can_drop(view, owningLayerPath(dragged), draggedEffectKey(dragged),
                                   target, copy)) {
        return {};
    }
    return target;
}

bool FileDropRouter::routeEffectDrag(QObject* watched, QEvent* event)
{
    auto* drag = static_cast<QDropEvent*>(event);
    const QMimeData* mime = drag->mimeData();
    if (!mime->hasFormat(kLayerEffectMimeType)) {
        return false;
    }
    auto* canvas = qobject_cast<ImageView*>(watched);
    PictureView* view = canvas ? frame_->viewForCanvas(canvas) : nullptr;
    // Effects apply within their own document only; another document's
    // canvas or a tab takes no effect drop.
    if (!view || static_cast<const void*>(view) != layerDragSource(mime)) {
        drag->ignore();
        return true;
    }
    // Enter is always taken so moves keep arriving; each move and the drop
    // judge the layer under the pointer.
    if (event->type() == QEvent::DragEnter) {
        drag->acceptProposedAction();
        return true;
    }
    const QString dragged = QString::fromUtf8(mime->data(kLayerEffectMimeType));
    const bool copy = drag->modifiers().testFlag(Qt::AltModifier);
    const QPointF image = canvas->widgetToImage(drag->position());
    const QPoint point(qFloor(image.x()), qFloor(image.y()));
    const QString target = effectDropLayerAt(*view, dragged, point, copy);
    if (target.isEmpty()
        || (event->type() == QEvent::Drop
            && !layer_effects_drop(*view, owningLayerPath(dragged), draggedEffectKey(dragged),
                                   target, copy))) {
        drag->ignore();
        return true;
    }
    drag->setDropAction(copy ? Qt::CopyAction : Qt::MoveAction);
    drag->accept();
    return true;
}

bool FileDropRouter::routeStyleDrag(QObject* watched, QEvent* event)
{
    auto* drag = static_cast<QDropEvent*>(event);
    const QMimeData* mime = drag->mimeData();
    if (!mime->hasFormat(kStylePresetMimeType)) {
        return false;
    }
    auto* canvas = qobject_cast<ImageView*>(watched);
    PictureView* view = canvas ? frame_->viewForCanvas(canvas) : nullptr;
    if (!view || !view->has_document()) {
        drag->ignore();
        return true;
    }
    if (event->type() == QEvent::DragEnter) {
        drag->acceptProposedAction();
        return true;
    }
    const QPointF image = canvas->widgetToImage(drag->position());
    const QString target = auto_select_layer(*view, qFloor(image.x()), qFloor(image.y()), false);
    if (target.isEmpty() || !style_preset_can_apply(*view, target)
        || (event->type() == QEvent::Drop
            && applyStylePreset(*view, {target}, mime->data(kStylePresetMimeType),
                                drag->modifiers().testFlag(Qt::ShiftModifier))
                   == 0)) {
        drag->ignore();
        return true;
    }
    drag->setDropAction(Qt::CopyAction);
    drag->accept();
    return true;
}

bool FileDropRouter::routeSwatchDrag(QObject* watched, QEvent* event)
{
    auto* drag = static_cast<QDropEvent*>(event);
    auto* canvas = qobject_cast<ImageView*>(watched);
    if (!canvas || !drag->mimeData()->hasColor()) {
        return false;
    }
    PictureView* view = frame_->viewForCanvas(canvas);
    const QColor color = drag->mimeData()->colorData().value<QColor>();
    if (!view || !view->has_document() || !color.isValid()) {
        drag->ignore();
        return true;
    }
    if (event->type() != QEvent::DragEnter) {
        const QPointF image = canvas->widgetToImage(drag->position());
        const QRectF document(0, 0, view->document_width(), view->document_height());
        if (!document.contains(image)) {
            drag->ignore();
            return true;
        }
        if (event->type() == QEvent::Drop) {
            const QString target = auto_select_layer(*view, qFloor(image.x()), qFloor(image.y()), false);
            if (!apply_swatch_drop(*view, target, color.rgba())) {
                drag->ignore();
                return true;
            }
        }
    }
    drag->setDropAction(Qt::CopyAction);
    drag->accept();
    return true;
}

bool FileDropRouter::routeMovePixelsDrag(QObject* watched, QEvent* event)
{
    auto* drag = static_cast<QDropEvent*>(event);
    const QMimeData* mime = drag->mimeData();
    if (!mime->hasFormat(kMovePixelsMime)) {
        return false;
    }
    if (!qobject_cast<QTabBar*>(watched) && !qobject_cast<ImageView*>(watched)) {
        return false;
    }
    auto* source = static_cast<PictureView*>(const_cast<void*>(movePixelsSource(mime)));
    if (!isOpenView(source)) {
        showDropZone(nullptr);
        drag->ignore();
        return true;
    }
    PictureView* target = dragTarget(watched, event);
    // A target that refuses the source's mode shows no frame and takes no drop.
    if (!target || target == source
        || refusesTransfer(*frame_, *static_cast<const PictureView*>(source), *target)) {
        showDropZone(nullptr);
        drag->ignore();
        return true;
    }
    if (event->type() == QEvent::Drop) {
        const auto [placement, offset] = dropPlacement(watched, drag);
        if (!copySelectionFromDocument(*frame_, source, target, placement, offset)) {
            showDropZone(nullptr);
            drag->ignore();
            return true;
        }
    }
    // The white frame marks where the drop lands until it is released.
    showDropZone(event->type() == QEvent::Drop ? nullptr : canvasOf(watched));
    drag->setDropAction(Qt::CopyAction);
    drag->accept();
    return true;
}

PictureView* FileDropRouter::dragTarget(QObject* watched, QEvent* event)
{
    auto* drag = static_cast<QDropEvent*>(event);
    if (auto* bar = qobject_cast<QTabBar*>(watched)) {
        const int tab = bar->tabAt(drag->position().toPoint());
        if (tab < 0) {
            return nullptr;
        }
        frame_->setActiveDocumentIndex(tab);
        return frame_->activeView();
    }
    if (auto* canvas = qobject_cast<ImageView*>(watched)) {
        return frame_->viewForCanvas(canvas);
    }
    return nullptr;
}

bool FileDropRouter::routeChannelDrag(QObject* watched, QEvent* event)
{
    auto* drag = static_cast<QDropEvent*>(event);
    const QMimeData* mime = drag->mimeData();
    if (!mime->hasFormat(kChannelRowMime) || !mime->hasFormat(kChannelSourceMime)) {
        return false;
    }
    if (!qobject_cast<QTabBar*>(watched) && !qobject_cast<ImageView*>(watched)) {
        return false;
    }
    const ChannelDrag payload = channelDrag(mime);
    auto* source = qobject_cast<PictureView*>(payload.sourceGuard.data());
    if (!source || !isOpenView(source)) {
        drag->ignore();
        return true;
    }
    PictureView* target = dragTarget(watched, event);
    if (!target || source == target || !source->has_document()
        || !target->has_document()) {
        drag->ignore();
        return true;
    }
    if (event->type() == QEvent::Drop) {
        const QString sourceTarget = payload.alpha >= 0
            ? QStringLiteral("alpha:%1").arg(payload.alpha)
            : QStringLiteral("color:%1").arg(payload.row);
        const QString name = payload.name.isEmpty()
            ? tr("Alpha 1 copy")
            : tr("%1 copy").arg(payload.name);
        if (!transfer_duplicate_channel(*target, *source, sourceTarget, payload.mask, name,
                                        false)) {
            drag->ignore();
            return true;
        }
        frame_->activateView(target);
        frame_->refresh();
    }
    drag->setDropAction(Qt::CopyAction);
    drag->accept();
    return true;
}

bool FileDropRouter::routeSelectionDrag(QObject* watched, QEvent* event)
{
    auto* drag = static_cast<QDropEvent*>(event);
    const QMimeData* mime = drag->mimeData();
    if (!mime->hasFormat(kSelectionSourceMime)) {
        return false;
    }
    if (!qobject_cast<QTabBar*>(watched) && !qobject_cast<ImageView*>(watched)) {
        return false;
    }
    auto* source = static_cast<PictureView*>(const_cast<void*>(selectionDragSource(mime)));
    if (!isOpenView(source)) {
        drag->ignore();
        return true;
    }
    PictureView* target = dragTarget(watched, event);
    if (!target || source == target || !source->has_document()
        || !target->has_document()) {
        drag->ignore();
        return true;
    }
    if (event->type() == QEvent::Drop) {
        if (!transfer_load_selection(*target, *source, QString(), 0, false, true,
                                     QStringLiteral("new"))) {
            drag->ignore();
            return true;
        }
        frame_->activateView(target);
        frame_->refresh();
    }
    drag->setDropAction(Qt::CopyAction);
    drag->accept();
    return true;
}

ImageView* FileDropRouter::canvasOf(QObject* watched) const
{
    if (auto* canvas = qobject_cast<ImageView*>(watched)) {
        return canvas;
    }
    // A hovered tab has brought its document forward.
    return frame_->imageView();
}

void FileDropRouter::showDropZone(ImageView* canvas)
{
    if (dropZone_ && dropZone_ != canvas) {
        dropZone_->setDropZone(false);
    }
    dropZone_ = canvas;
    if (canvas) {
        canvas->setDropZone(true);
    }
}

bool FileDropRouter::eventFilter(QObject* watched, QEvent* event)
{
    if (event->type() == QEvent::DragLeave
        && (qobject_cast<ImageView*>(watched) || qobject_cast<QTabBar*>(watched))) {
        showDropZone(nullptr);
    }
    const bool dragEvent = event->type() == QEvent::DragEnter
        || event->type() == QEvent::DragMove || event->type() == QEvent::Drop;
    if (dragEvent
        && (routeLayerDrag(watched, event) || routeEffectDrag(watched, event)
            || routeStyleDrag(watched, event) || routeSwatchDrag(watched, event)
            || routeMovePixelsDrag(watched, event)
            || routeChannelDrag(watched, event) || routeSelectionDrag(watched, event))) {
        return true;
    }
    if (event->type() == QEvent::DragEnter || event->type() == QEvent::DragMove) {
        auto* drag = static_cast<QDragMoveEvent*>(event);
        if (localPaths(drag->mimeData()).isEmpty()) {
            return false;
        }
        drag->acceptProposedAction();
        return true;
    }
    if (event->type() != QEvent::Drop) {
        return QObject::eventFilter(watched, event);
    }

    auto* drop = static_cast<QDropEvent*>(event);
    const QStringList paths = localPaths(drop->mimeData());
    if (paths.isEmpty()) {
        return false;
    }

    PictureView* view = frame_->activeView();
    if (qobject_cast<ImageView*>(watched) != nullptr && view != nullptr) {
        // The File > Place sequence waits in nested loops for each transform
        // and shows modal prompts; run inside the drop handler it would hold
        // the platform drag, so it starts once the drop has returned.
        PicturaMainWindow* frame = frame_;
        QTimer::singleShot(0, frame, [frame, paths]() { placeDocuments(*frame, paths); });
        drop->acceptProposedAction();
        return true;
    }
    bool changed = false;
    for (const QString& path : paths) {
        // Start every path; `changed || start(...)` would short-circuit the
        // second and later files.
        const quint64 token = frame_->startOpenDocumentAtPath(path, true, true);
        changed = changed || token != 0;
    }
    if (changed) {
        frame_->refresh();
    }
    drop->acceptProposedAction();
    return true;
}

} // namespace pictura

#include "moc_file_drop_router.cpp"
