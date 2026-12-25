#pragma once

#include "adjustment_target.h"

#include <QtGui/QCursor>

#include <QtCore/QElapsedTimer>
#include <QtCore/QHash>
#include <QtCore/QJsonObject>
#include <QtCore/QList>
#include <QtCore/QObject>
#include <QtCore/QPoint>
#include <QtCore/QPointer>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVector>
#include <QtGui/QImage>
#include <QtWidgets/QWidget>

#include <functional>

class QAction;
class QComboBox;
class QColor;
class QDialog;
class QEvent;
class QImage;
class QLineEdit;
class QMenu;
class QMimeData;
class QModelIndex;
class QRect;
class QTimer;
class QToolButton;
class QTreeView;

namespace pictura {

/// A display-only path below a real layer: the Smart Filters group/rows
/// (`/@sf`) or the layer-effects group/rows (`/@fx`). Such a row is never the
/// document's layer target.
inline bool isSyntheticRowPath(const QString& path)
{
    return path.contains(QLatin1String("/@sf")) || path.contains(QLatin1String("/@fx"));
}

struct AdjustmentKind;
class ChannelsPanel;
class ColorState;
class LayerFilterBar;
class LayerRowDelegate;
struct LayerFilter;
struct LayerRowNode;
namespace layers_api {
struct Snapshot;
}
class LayersFilterProxyModel;
class LayerRowModel;
class LayersTreeView;
class PercentField;
class PictureView;
class CommandRegistry;

class LayersPanel : public QWidget {
    Q_OBJECT

public:
    explicit LayersPanel(ColorState* colors = nullptr, QWidget* parent = nullptr);

    void setView(PictureView* view);
    // Styles-panel drags (#512): a style dropped on a row that can carry one
    // is applied to that layer; `Shift` at the drop adds its effects.
    void installStyleDrops();
    void setChannelsPanel(ChannelsPanel* channels);
    void updateSelectiveColorAvailability();
    void refresh();
    bool filterOpacityShortcut(QWidget* source, QEvent* event);
    void clearOpacityShortcut();

    /// While a transform is pending the layer list stays selectable but the
    /// panel's editing controls are disabled. A change of the active layer
    /// resolves the pending transform first through the resolver the frame
    /// installs with `setPendingTransformResolver`.
    void setTransformPending(bool pending);
    void setPendingTransformResolver(std::function<bool()> resolver);

    /// Bottom-first top-level index of the selected row, or -1 when nothing is
    /// selected or the selected row is nested below a group.
    int currentLayer() const;

    /// Frozen path of the selected row, or empty when nothing is selected.
    QString currentPath() const;

    /// Frozen paths of every selected row (empty when nothing is selected).
    QStringList selectedPaths() const;
    // The document target, even when a filter hides its rows.
    QStringList targetLayerPaths() const;

    /// Whether the current selection can be merged through the
    /// context-sensitive Merge Down / Merge Layers command.
    bool canMergeSelection() const;

    /// Replace the panel selection with `paths`, making `current` the current
    /// row (falling back to the first when `current` is not among them).
    void selectPaths(const QStringList& paths, const QString& current);

    /// Enter isolation mode: filter the panel to the selected layers (the
    /// Selected dimension) and scope Move Auto-Select to them.
    void enterIsolation();
    /// Leave isolation mode: turn the layer filter off.
    void releaseIsolation();
    /// Whether the Selected filter is currently isolating the selection.
    bool isolationActive() const;

    /// Consume the in-place visibility patch recorded by
    /// `layerVisibilityChanged`. True once when the rows already match the
    /// document, so the frame's debounced pass can skip this panel's rebuild.
    bool consumeVisibilityPatch();

    /// True while `refresh()` rebuilds the rows. The frame folds a
    /// `selectionChanged` emitted from inside a refresh into the debounced
    /// pass instead of recomputing the command registry synchronously.
    bool refreshInProgress() const { return refreshing_; }

    // Phase D: run a wired Layers per-widget menu entry by its action id.
    // Returns false for ids this panel does not own.
    bool performPanelMenuAction(const QString& actionId);

    // Create an adjustment layer of `kind` when the document and channel state
    // allow it, through the New Layer dialog when `showNewLayerDialog`.
    bool createAdjustment(const QString& kind, bool showNewLayerDialog);

    // The command table the row and flyout menus dispatch through.
    void setCommandRegistry(CommandRegistry* registry) { registry_ = registry; }
    CommandRegistry* commandRegistry() const { return registry_; }
    void recordLayerAction(const char* id, const QJsonObject& params = {});
    void createFillLayerAction(const char* commandId, const QString& kind);

    // Adjustments panel "Add Mask by Default" preference (session-persisted).
    bool addMaskByDefault() const { return addMaskByDefault_; }
    void setAddMaskByDefault(bool on);

    // Open the New Layer / New Group / Group from Layers dialogs. The frame's
    // Layer > New menu and the panel's Alt-click route here; no-op without a view.
    void openNewLayerDialog();
    void openNewGroupDialog();

    // The row menu's immediate create and move commands, which act on the
    // current anchor rather than opening a dialog.
    void createLayerAtAnchor();
    void createGroupAtAnchor();
    void moveAnchor(int delta);
    void editAnchor();
    void refineMaskAtAnchor();
    void openMaskOptionsFromMenu();
    void deletePathFromFooter(const QString& path);
    void openGroupFromLayersDialog();

    /// Wrap the panel's selected layers in one group / splice selected groups
    /// into the parent. The Layer menu accelerator routes here too, so the
    /// keyboard path matches the panel and menu paths.
    void groupSelection();
    void ungroupSelection();
    // Duplicate the selected layers; Layer > Duplicate Layer routes here too.
    void duplicateSelection();
    // Delete the selected layers; Layer > Delete Layer routes here too.
    void deleteSelection();
    // Whether Move Layer Up/Down would change the current row (dry run).
    bool canMoveCurrent(int delta) const;

    // Whether a raster mask is the current mask edit target.
    bool maskEditing() const { return maskEditing_; }
    // Delete the current mask edit target's mask (no confirmation dialog). The
    // Delete key and the mask-thumbnail menu's Delete Layer Mask route here.
    void deleteActiveMask();
    void selectAdjustmentTarget(const QString& path, AdjustmentTarget target);

signals:
    void selectionChanged();
    void thumbnailActivated(const QString& path, AdjustmentTarget target);
    // The edit target moved between the active layer's pixels and its mask.
    void editTargetChanged(bool mask);
    // A smart-object contents command chosen from a row's context menu, to be
    // run by the frame on `path`: `edit`, `replace`, or `export`.
    void smartObjectContentsRequested(const QString& action, const QString& path);
    // A row-menu content edit (Edit Adjustment…), to be run by the frame's
    // Layer Content Options path on the now-current layer.
    void editContentRequested(const QString& path);
    // Edit Smart Filter… on a smart-filter row: reopen the filter's dialog on
    // the layer at `path`, for filter `index`.
    void smartFilterEditRequested(const QString& path, int index);
    // The rubylith overlay or its display options changed; the frame re-renders
    // the overlay.
    void maskDisplayChanged();

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    friend class LayersPanelTestAccess;

    void syncControls();
    // Connect the in-place visibility signal for `view`, disconnecting the
    // previous view's connection.
    void connectVisibility(PictureView* view);
    // Write the tree selection into the document target (user intent only).
    void writeTarget();
    // Make `path` the active path of the target, keeping the selected set when
    // the row is already in it. A right-click calls this before a row command.
    void makeRowAnchor(const QString& path);
    // Resolve a pending transform before a panel change: true when it is safe to
    // proceed (none pending, or the user applied/cancelled it), false when the
    // user cancelled the prompt and the change must not happen.
    bool resolvePendingTransform(bool retargeting = false);
    // Whether `pos` hits a row control (the eye, a thumbnail, a link glyph, the
    // lock badge, or the fx badge) rather than the plain row body.
    bool rowControlAt(const QModelIndex& index, const QPoint& pos) const;
    // Apply the document target to the tree without writing it back.
    void applyTargetSelection();
    void setTreeSelection(const QStringList& paths, const QString& current);
    // Remember the target the panel last saw, and project a refresh's target
    // (moving the current row only when the target itself moved).
    void rememberTarget();
    void projectTarget(const QString& selectedPath, bool wasEditing);
    void writeCurrentAnchor();
    QSet<QString> expandedPaths() const;
    void setExpandedPaths(const QSet<QString>& paths);
    void expandPath(const QString& path);
    void collapsePath(const QString& path);
    // The document's selected layer paths, independent of the filter proxy.
    QStringList targetPaths() const;
    struct PendingPreview {
        QStringList paths;
        QStringList namePaths;
        bool fill = false;
        int value = 0;
        bool valid = false;
        quint64 generation = 0;
    };
    void schedulePreview(bool fill, int value);
    void applyPendingPreview();
    void clearPendingPreview();
    void cancelPendingPreview();
    void reconcileGestureTarget();
    QStringList propertyPaths() const;
    QStringList namePathsFor(const QStringList& paths) const;
    QStringList gestureTargets() const;
    void syncEditTarget();
    // End a mask solo view whose layer is no longer the current one.
    void syncMaskSolo();
    void selectLayer(int index);
    void selectPath(const QString& path);
    void showContextMenu(const QPoint& pos);
    void populateVectorMaskMenu(QMenu& menu, const QString& path);
    // The sole selected path when that layer has both masks: the trash then
    // deletes its vector mask. Empty otherwise.
    QString trashVectorMaskPath() const;
    void openRefineMask(const QString& path);
    void openMaskOptions();
    bool runPanelDialog(QDialog& dialog);
    // The action strip is disabled without a document; the mask and trash
    // buttons also follow the active layer and the selection.
    void syncStripButtons();
    bool canCreateAdjustment(const QString& kind) const;
    void addAdjustmentMenuAction(QMenu* menu, const AdjustmentKind& entry);
    void addMaskFromButton(bool alt);
    // The trash: with both masks on the layer it deletes the vector mask after
    // a "Delete Vector Mask?" prompt; otherwise it deletes the selection.
    void deleteFromTrash();
    bool confirmDeleteVectorMask();
    void populateRowMenu(QMenu& menu, const QString& path, int color,
                         const LayerRowNode& row);
    void populateBackgroundMenu(QMenu& menu, const QString& path);
    // The Smart Filters group row and each smart-filter row.
    void populateSmartFiltersGroupMenu(QMenu& menu, const QString& path);
    void populateSmartFilterMenu(QMenu& menu, const QString& path);
    // A row drop: a Smart Filter row reorders its object's chain; any other
    // row moves the layer, or copies it when `copy` (layers_panel_menu.cpp).
    bool canDropRow(const QString& dragged, const QString& target, int mode, bool copy) const;
    bool dropRow(const QString& dragged, const QString& target, int mode, bool copy);
    // Effect drags (#692): whether the layer at `target` takes the dragged
    // `/@fx` path, and the drop itself (one history state).
    bool canDropEffect(const QString& dragged, const QString& target, bool copy) const;
    bool dropEffect(const QString& dragged, const QString& target, bool copy);
    // The synthetic layer-effects rows for `snap`'s styled layers. A layer that
    // first appears styled is appended to `autoExpand` unless `newDocument`.
    QVector<LayerRowNode> appendEffectRows(const layers_api::Snapshot& snap,
                                           QStringList& autoExpand, bool newDocument);
    // The CS6 layer-style menu on the fx badge and the effects rows.
    void populateLayerStyleMenu(QMenu& menu, const QString& path);
    // The effects rows' eye: the master switch on the group, the effect's own
    // enabled bit on an effect row, as one undoable state.
    void toggleEffectVisibility(const QModelIndex& index, const QString& kind);
    // The layer row's right-edge list toggle: open or close every synthetic
    // list the layer owns (effects, smart filters, or both).
    void toggleLists(const QString& path);
    // CS6's type-only rows (orientation, anti-aliasing, text kind, warp).
    void addTypeRows(QMenu& menu, const QString& path, bool& emitted);
    void showEyeMenu(const QPoint& pos, const QModelIndex& index);
    void showMaskThumbMenu(const QPoint& pos, const QModelIndex& index);
    void populateMaskMenu(QMenu& menu, const QString& path, const QModelIndex& index);
    bool performMaskAction(const QString& id, const QString& path);
    void addColorLabelActions(QMenu* menu, int currentLabel);
    void openPanelOptions();
    void persistOptions();
    void openLayerStyle(const QString& path, const QString& effect = QString());
    // The fx strip button's action: Alt toggles every layer's effects, else the
    // active layer's Blending Options.
    void applyFxButton(bool alt);
    void openBackgroundConversion(const QString& path);

    void applyFilter(const LayerFilter& filter);
    void releaseIsolationFor(const QString& path);
    void expandMatchingGroups();
    QModelIndex proxyIndexForPath(const QString& path) const;
    QString pathForProxyIndex(const QModelIndex& index) const;

    void addLayerAt(const QString& path);
    void addGroupAt(const QString& path);
    void moveCurrent(int delta);
    bool canMovePath(const QString& path, int delta) const;

    // The New Fill > Pattern action follows the document's pattern resources.
    void refreshPatternAction();

    void toggleSolo(const QString& path);
    void restoreSolo();
    void clearSolo();
    void endMaskSoloView();
    void setActiveThumb(const QString& path, int thumb);
    // Drop the panel-local selection of every row that is not the active one.
    void pruneThumbSelection();

    void setupOpacityShortcut();
    bool canUseOpacityShortcut(const QWidget* source, bool fill) const;
    void finishOpacityShortcut(int nextDigit = -1);

    struct OpacityShortcut {
        QElapsedTimer elapsed;
        QPointer<QWidget> source;
        QStringList paths;
        quint64 generation = 0;
        int firstDigit = 0;
        bool fill = false;
        bool awaitingPress = false;
    } opacityShortcut_;
    QTimer* opacityShortcutTimer_ = nullptr;

    PictureView* view_ = nullptr;
    // The app's shared foreground/background colours; null when the panel was
    // built without them, in which case a fill falls back to black.
    ColorState* colors_ = nullptr;
    LayerRowModel* model_ = nullptr;
    LayersFilterProxyModel* proxy_ = nullptr;
    LayerFilterBar* filterBar_ = nullptr;
    LayerRowDelegate* delegate_ = nullptr;
    LayersTreeView* tree_ = nullptr;
    QComboBox* blend_ = nullptr;
    PercentField* opacity_ = nullptr;
    PercentField* fill_ = nullptr;
    QToolButton* lockTransparency_ = nullptr;
    QToolButton* lockPixels_ = nullptr;
    QToolButton* lockPosition_ = nullptr;
    QToolButton* lockNesting_ = nullptr;
    QToolButton* lockAll_ = nullptr;
    QToolButton* maskButton_ = nullptr;
    QToolButton* deleteButton_ = nullptr;
    // The seven action-strip buttons; the link button's icon and enabled state
    // follow the selection's link state in syncStripButtons.
    QToolButton* linkButton_ = nullptr;
    QList<QToolButton*> stripButtons_;
    QAction* patternFill_ = nullptr;
    std::function<bool(QDialog&)> dialogDriver_;
    QStringList rememberedTarget_;
    QString rememberedAnchor_;
    quint64 rememberedGeneration_ = 0;
    // Panel-local thumbnail selection per row path (ActiveThumbBit): one
    // content/raster-mask companion plus an optional vector mask.
    QHash<QString, int> activeThumbByPath_;
    // Whether the view's mask edit target was set at the last sync.
    bool maskEditing_ = false;
    // The isolated set captured when isolation was entered; the Selected filter
    // shows these paths until they are released.
    QSet<QString> isolatedPaths_;
    bool thumbEntireDocument_ = true;
    int thumbSizeIndex_ = 2;
    int thumbContents_ = 0;
    bool expandNewEffects_ = true;
    // Layer paths whose effects group has been shown; a layer newly appearing
    // here expands once, so a later user collapse is not overridden. Reset when
    // the document changes, so an opened document's effects stay collapsed.
    QSet<QString> styledPathsSeen_;
    // Layers whose combined effects/smart-filters list is open. A synthetic
    // group is included in the tree only while its layer is in this set.
    QSet<QString> listsExpanded_;
    // Filtered smart objects seen once, so a first sight opens its list without
    // overriding a later user close.
    QSet<QString> filteredPathsSeen_;
    quint64 styledGeneration_ = 0;
    bool addCopyOnDuplicate_ = true;
    bool useDefaultMasksOnFill_ = true;
    bool addMaskByDefault_ = true;
    CommandRegistry* registry_ = nullptr;
    ChannelsPanel* channels_ = nullptr;
    QAction* selectiveColorAction_ = nullptr;
    bool syncing_ = false;
    int refreshCount_ = 0;
    const PictureView* patternView_ = nullptr;
    quint64 patternGeneration_ = ~quint64(0);
    PendingPreview pendingPreview_;
    PendingPreview gesture_;
    QTimer* previewTimer_ = nullptr;
    bool refreshing_ = false;
    // A refresh is queued from `changed` and has not run yet.
    bool refreshQueued_ = false;
    bool applyingTarget_ = false;
    QMetaObject::Connection viewConnection_;
    QMetaObject::Connection visibilityConnection_;
    // The visibility signal patched the rows and the debounced pass has not
    // consumed that patch yet.
    bool visibilityPatched_ = false;
    // A modal transform is pending: the layer list stays selectable, the
    // editing controls are disabled, and a change of the active layer resolves
    // the transform first.
    bool transformPending_ = false;
    std::function<bool()> pendingTransformResolver_;

    // Test seam: skip the modal Background-conversion dialog and use this result.
    bool bgConvertArmed_ = false;
    bool bgConvertAccept_ = false;
    QString bgConvertName_;
    int bgConvertColor_ = 0;
};

} // namespace pictura
