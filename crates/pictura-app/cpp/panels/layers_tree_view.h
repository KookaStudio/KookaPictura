#pragma once

#include <QtCore/QMimeData>
#include <QtGui/QCursor>
#include <QtGui/QDrag>
#include <QtWidgets/QTreeView>

#include <functional>
#include <memory>

namespace pictura {

// The banner an effect drag shows beside the pointer, reading `text` (e.g.
// "Move Inner Shadow"); defined in layers_panel_effects.cpp.
QPixmap effectDragBanner(const QString& text, const QFont& font, const QPalette& palette,
                         qreal devicePixelRatio);
// Shows that banner as its own click-through window, which follows the pointer
// and reads `copy` or `move` as `drag`'s drop action changes (`start` while the
// drop is refused). It closes when the returned window is destroyed.
std::unique_ptr<QWidget> showEffectDragBanner(const QDrag* drag, const QWidget* source,
                                              const QString& start, const QString& move,
                                              const QString& copy);

// A QTreeView that draws no branch indicators (the row delegate owns the
// nesting indentation and the disclosure icon, so the eye stays anchored at the
// panel's left edge) and that owns a self-contained layer drag/drop gesture: a
// drag carries the current row's path and a drop resolves the row under the
// cursor to a target path plus a mode (0 above, 1 below, 2 into).
class LayersTreeView : public QTreeView {
public:
    explicit LayersTreeView(QWidget* parent = nullptr);

    void setDragPathsProvider(std::function<QStringList()> provider);
    void setPathResolver(std::function<QString(const QModelIndex&)> resolver);
    void setDropHandler(std::function<bool(const QString&, const QString&, int, bool)> handler);
    // Dry-run predicate consulted before a drop is highlighted or committed.
    // Returns true when the (dragged, target, mode) move is acceptable.
    void setDropValidator(std::function<bool(const QString&, const QString&, int, bool)> validator);
    // The document a drag starts from; a layer drag from another document is
    // not a drop on this tree (the frame copies it across instead).
    void setDragSource(const void* source) { dragSource_ = source; }
    bool isOwnLayerDrag(const QMimeData* mime) const;
    // Effect drags (#692): `validator(dragged, target, copy)` says whether the
    // layer at `target` takes the dragged `/@fx` path; `handler` (same
    // arguments) applies the drop.
    void setEffectDropHandlers(std::function<bool(const QString&, const QString&, bool)> validator,
                               std::function<bool(const QString&, const QString&, bool)> handler);
    bool isOwnEffectDrag(const QMimeData* mime) const;

    // Closed-hand cursor for the duration of a drag, restored when it ends.
    void enterDragCursor();
    void leaveDragCursor() { viewport()->setCursor(dragCursor_); }
    QCursor cursorForTest() const { return viewport()->cursor(); }
    // Self-test hook: the paths startDrag() would carry, without executing a
    // blocking QDrag. Empty for a synthetic row that must not drag.
    QStringList dragPathsForTest() const { return dragPathsForStart(); }
    // Test seam: runs a started QDrag in place of the blocking exec().
    void setDragRunnerForTest(std::function<Qt::DropAction(QDrag*)> runner);

    // Self-test hooks: state() is protected on QAbstractItemView, and a model
    // reset can leave the view in EditingState with no live editor, which wedges
    // the next edit.
    int editStateForTest() const { return static_cast<int>(state()); }
    void resetEditStateForTest() { setState(NoState); }
    int dropIndicatorForTest() const { return static_cast<int>(dropIndicatorPosition()); }
    /// Whether the custom CS6 indicator currently has a valid target.
    bool dropIndicatorShownForTest() const { return dropMode_ >= 0; }
    /// 0 = none, 1 = sibling line, 2 = drop-into outline.
    int dropIndicatorKindForTest() const;
    QRect dropRectForTest() const { return dropRect_; }
    int dropModeAtForTest(const QPoint& pos) const;

protected:
    void drawBranches(QPainter*, const QRect&, const QModelIndex&) const override {}

    // The CS6 drop indicator: a thin blue line at a sibling edge, or a thin
    // blue outline around a group row for a drop-into. Drawn over the base
    // paint so Qt's own primitive (disabled in the ctor) never competes.
    void paintEvent(QPaintEvent* event) override;

    void mousePressEvent(QMouseEvent* event) override;

    // An effect row or the Effects bar starts its own drag: Qt's would only
    // consider the selected (owning) layer, never the pressed synthetic row.
    void mouseMoveEvent(QMouseEvent* event) override;

    void mouseReleaseEvent(QMouseEvent* event) override;

    void startDrag(Qt::DropActions) override;

    void dragEnterEvent(QDragEnterEvent* event) override;

    void dragLeaveEvent(QDragLeaveEvent* event) override;

    void dragMoveEvent(QDragMoveEvent* event) override;

    void dropEvent(QDropEvent* event) override;

public:
    // `Alt` at the drop copies; otherwise an effect drag moves.
    static Qt::DropAction effectDropAction(Qt::KeyboardModifiers modifiers);

    // `Alt` at the drop copies a layer row; a Smart Filter row only reorders.
    static bool layerDropCopies(Qt::KeyboardModifiers modifiers, const QStringList& dragged);

    // The owning layer of the row under `pos` when it takes the effect drag in
    // `mime`; empty when the drag is foreign or the row refuses it.
    QString effectDropTarget(const QMimeData* mime, const QPoint& pos, bool copy) const;

private:
    // The layer row that `index` belongs to: itself unless it is synthetic.
    static QModelIndex owningLayerIndex(QModelIndex index);

    // The paths a drag would carry. A filter row (a /@sf/ child), an effect
    // row or the Effects bar (/@fx) drags itself; the Smart Filters header is
    // not draggable, so it returns empty instead of dragging the redirected
    // owning layer.
    QStringList dragPathsForStart() const;

    // Resolve the drop row under `pos` to a target path plus mode (0 above,
    // 1 below, 2 into an item); an invalid index is the empty-root target.
    QString dropTargetFor(const QPoint& pos, int* mode) const;

    // The stock indicator is disabled, and Qt leaves `dropIndicatorPosition`
    // stale then, so the bands are resolved here. Only a group accepts a drop
    // into, so it keeps a centre band between quarter-height edges; any other
    // row splits at its midpoint so the whole row is a sibling target.
    int dropPositionFor(const QPoint& pos, const QModelIndex& index) const;

    void clearDropIndicator();

    std::function<QStringList()> dragPaths_;
    std::function<QString(const QModelIndex&)> pathForIndex_;
    QString pressedSyntheticPath_;
    QString pressedSyntheticText_;
    QPoint pressPos_;
    std::function<Qt::DropAction(QDrag*)> dragRunner_;
    std::function<bool(const QString&, const QString&, int, bool)> dropHandler_;
    std::function<bool(const QString&, const QString&, int, bool)> dropValidator_;
    std::function<bool(const QString&, const QString&, bool)> effectDropValidator_;
    std::function<bool(const QString&, const QString&, bool)> effectDropHandler_;
    const void* dragSource_ = nullptr;
    QCursor dragCursor_;
    QRect dropRect_;
    int dropMode_ = -1;
};

} // namespace pictura
