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

    /// Select the row whose path matches and sync the controls; false when no
    /// such row exists. Test seam for the selection -> Properties wiring.
    bool selectRowForTest(const QString& path);
    /// Synthesize a left click on `path`'s row name, as a user would.
    bool clickRowForTest(const QString& path);
    /// Consume the in-place visibility patch recorded by
    /// `layerVisibilityChanged`. True once when the rows already match the
    /// document, so the frame's debounced pass can skip this panel's rebuild.
    bool consumeVisibilityPatch();
    int refreshCountForTest() const { return refreshCount_; }
    bool patternActionEnabledForTest() const;

    /// True while `refresh()` rebuilds the rows. The frame folds a
    /// `selectionChanged` emitted from inside a refresh into the debounced
    /// pass instead of recomputing the command registry synchronously.
    bool refreshInProgress() const { return refreshing_; }

    // Self-test hooks (M39). Read the projected model and menus, drive solo and
    // inline rename, and expose the Panel Options values without synthetic
    // mouse/key input.
    bool rowHasMaskForTest(const QString& path) const;
    bool rowHasAdjustmentForTest(const QString& path) const;
    bool rowClippingForTest(const QString& path) const;
    bool rowClipBaseForTest(const QString& path) const;
    bool rowExpandableForTest(const QString& path) const;
    QString rowToolTipForTest(const QString& path) const;
    bool beginRenameForTest(const QString& path);
    /// Open the inline editor on `path` for a test and return the editor the
    /// view registered for it, or null when it opened none.
    QLineEdit* openRenameEditorForTest(const QString& path);
    /// Drop every inline editor the tree still holds and leave the view out of
    /// its editing state, so the next programmatic edit is not ignored.
    void clearStaleEditorsForTest();
    QObject* itemDelegateForTest() const;
    void toggleSoloForTest(const QString& path);
    int thumbSizeIndexForTest() const;
    int thumbContentsForTest() const;
    bool expandNewEffectsForTest() const;
    bool addCopyOnDuplicateForTest() const;
    bool useDefaultMasksOnFillForTest() const;
    void setOptionsForTest(int size, int contents, bool expand);
    void setOptionFlagsForTest(bool addCopy, bool useDefaultMasks);
    QStringList rowMenuTextsForTest(const QString& kind = QStringLiteral("pixel"));
    bool rowMenuEnabledForTest(const QString& kind, const QString& text);
    QString rowMenuToolTipForTest(const QString& kind, const QString& text);
    QStringList shapeRowMenuTextsForTest();
    bool shapeRowMenuEnabledForTest(const QString& text);
    QStringList smartRowMenuTextsForTest();
    // The Smart Filters group row and filter row context menus.
    QStringList smartFiltersGroupMenuTextsForTest(const QString& path);
    QStringList smartFilterRowMenuTextsForTest(const QString& path);
    bool smartFilterMenuEnabledForTest(const QString& path, const QString& text);
    bool triggerSmartFilterMenuActionForTest(const QString& path, const QString& text);    // Lock-strip toggles by flag: 0 transparency, 1 pixels, 2 position, 3 all.
    bool lockToggleEnabledForTest(int flag) const;
    bool lockToggleCheckedForTest(int flag) const;
    QStringList colorLabelTextsForTest();
    int lockButtonCountForTest() const;
    int opacityPercentForTest() const;
    int fillPercentForTest() const;
    // wpx_blend_row: the blend combo and opacity field rects in panel-local
    // coordinates (shared parent), for the control-row proportion check.
    QRect blendControlRectForTest() const;
    QRect opacityControlRectForTest() const;
    // The opacity field's own size hint: the layout pins it to this when it
    // carries no stretch, so a width above it proves it shares the row's slack.
    int opacitySizeHintWidthForTest() const;
    void setOpacityPercentForTest(int pct);
    void setFillPercentForTest(int pct);
    bool headerOrderOkForTest() const;
    bool opacityLabelPresentForTest() const;
    bool fillLabelPresentForTest() const;
    bool hasPanelMenuButtonForTest() const;
    bool filterToggleOnForTest() const;
    bool filterToggleHasIconForTest() const;
    int eyeLeftForTest(const QString& path) const;
    bool chevronClickExpandsForTest(const QString& path);
    bool clickListToggleForTest(const QString& path);
    // The paths a drag started on `path` would carry, without running QDrag.
    QStringList dragPathsForSyntheticForTest(const QString& path);
    QString opacityLabelTextForTest() const;
    bool opacitySuffixPresentForTest() const;
    bool opacitySuffixInsideEditForTest() const;
    bool opacityValueFitsForTest() const;
    int dragOpacitySliderForTest(int fromX1000, int toX1000);
    int lockBadgeLeftForTest(const QString& path) const;
    // Press the lock badge of `path`'s row; false when the row shows none.
    bool clickLockBadgeForTest(const QString& path);
    // The row's thumbnail as painted (a T card for a type layer); null if hidden.
    QImage rowThumbnailForTest(const QString& path) const;
    bool rowCheckStateForTest(const QString& path) const;
    bool lockIconsPresentForTest() const;
    bool treeDragEnabledForTest() const;
    bool moveForTest(const QString& path, const QString& target, int mode);
    bool canMoveForTest(const QString& path, const QString& target, int mode);
    bool dropOnStripButtonForTest(const QString& buttonName, const QStringList& paths);

    // Batch 1 hooks: drag flags, the label-filled visibility column, the
    // disabled edit triggers, and a synthesized double-click at the name or the
    // eye rect.
    bool layerDragFlagsForTest(const QString& path) const;
    QColor rowGutterColorForTest(const QString& path, int x = 1) const;
    bool editTriggersDisabledForTest() const;
    bool doubleClickAtForTest(const QString& path, bool atName);

    // Batch 2 hooks: drag-and-drop capability and resolved drop modes, a
    // synthesized drop, a thumbnail Ctrl-click, and the inline-editor state.
    bool layerRowDragSupportedForTest() const;
    bool dropIndicatorShownForTest() const;
    int dragMoveModeAtForTest(const QString& source, const QString& hover, bool above);
    bool dropAtForTest(const QString& source, const QString& hover, bool above,
                       Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    bool dropIntoForTest(const QString& source, const QString& hover,
                         Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    // Drop the effect drag of `dragged` (a `/@fx` path) on the centre of the
    // row at `hover`, `Alt` held when `alt`. True when the tree accepted it.
    bool dropEffectForTest(const QString& dragged, const QString& hover, bool alt);
    // Deliver `mime` as a drag dropped on the centre of the row at `hover`
    // with `modifiers` held. True when the tree accepted the drop.
    bool dropMimeForTest(const QMimeData* mime, const QString& hover,
                         Qt::KeyboardModifiers modifiers);
    // Press on the row at `path` and move the mouse past the drag distance, as
    // a user does; the drag that starts is dropped on the row at `hover` (`Alt`
    // when `alt`). Returns the drag's banner text (empty when no effect drag
    // started); `dropped` reports whether the drop was accepted.
    QString mouseDragEffectForTest(const QString& path, const QString& hover, bool alt,
                                   bool* dropped);
    // The colour of the row at `path` just right of the eye gutter, painted with
    // the pointer over it when `hovered`.
    QColor rowHoverColorForTest(const QString& path, bool hovered) const;
    // Start a mouse drag on the row at `path` and drop nothing: the banner
    // window's texts as the drop action goes Move, Copy, Move (empty when no
    // banner window shows). `largestImage` grows to every image the drag itself
    // attaches to the pointer: its cursors and its drag pixmap.
    QStringList effectDragBannerTextsForTest(const QString& path, QSize* largestImage);
    // Hover the effect at `dragged` over the row at `hover`: the path of the row
    // the drop outline frames (empty when the row refuses the drop).
    QString effectDropOutlineForTest(const QString& dragged, const QString& hover, bool alt);
    bool ctrlClickThumbnailForTest(const QString& path);
    bool inlineEditorOpenForTest() const;

    // Round-3 hooks: root drop capability, drag cursor, the rename band, the
    // Background conversion dialog, row roles/typography, and painted geometry.
    bool rootDropEnabledForTest() const;
    void beginDragCursorForTest();
    void endDragCursorForTest();
    QCursor dragCursorForTest() const;
    bool doubleClickChevronForTest(const QString& path);
    void setBackgroundConvertForTest(bool accept, const QString& name, int color);
    bool lockNestingHiddenForTest() const;
    bool rowLinkedForTest(const QString& path) const;
    bool rowMaskLinkedForTest(const QString& path) const;
    bool rowMaskDisabledForTest(const QString& path) const;
    // Click the link glyph / Shift-click the mask thumbnail of `path`'s row as a
    // user would; false when the row shows no mask.
    bool clickLinkGlyphForTest(const QString& path);
    bool shiftClickMaskThumbnailForTest(const QString& path);
    // Whether the row's mask is the view's mask edit target, and plain-clicking
    // its mask or layer thumbnail as a user would (test seam).
    bool rowMaskTargetForTest(const QString& path) const;
    bool clickMaskThumbnailForTest(const QString& path);
    // Alt-click the mask thumbnail of `path`'s row as a user would (the mask
    // solo toggle); false when the row shows no mask.
    bool altClickMaskThumbnailForTest(const QString& path);
    // Ctrl-click the mask thumbnail: load its coverage as a selection.
    bool ctrlClickMaskThumbnailForTest(const QString& path);
    // Ctrl-prefixed combine clicks on the mask thumbnail.
    bool ctrlShiftClickMaskThumbnailForTest(const QString& path);
    bool ctrlAltClickMaskThumbnailForTest(const QString& path);
    bool ctrlShiftAltClickMaskThumbnailForTest(const QString& path);
    // Alt+Shift-click the mask thumbnail (the rubylith overlay toggle); false
    // when the row shows no mask.
    bool altShiftClickMaskThumbnailForTest(const QString& path);
    bool clickLayerThumbnailForTest(const QString& path);
    // The row's active edit target (0 image, 1 raster mask, 2 vector mask).
    int rowActiveThumbForTest(const QString& path) const;
    // The Opacity field's leading label alignment and its text's right edge.
    int opacityLabelAlignmentForTest() const;
    int opacityLabelRightForTest() const;
    // The chain glyph slot of `path`'s row, and the side the glyph is drawn at.
    QRect rowLinkGlyphRectForTest(const QString& path) const;
    int linkIconSideForTest() const;
    // The linked-layer chain badge's rect at the row's right edge; empty when
    // the row is unlinked.
    QRect rowLinkBadgeRectForTest(const QString& path) const;
    bool rowHasVectorMaskForTest(const QString& path) const;
    bool rowVectorMaskLinkedForTest(const QString& path) const;
    bool rowVectorMaskDisabledForTest(const QString& path) const;
    // Click the vector link glyph / Shift-click the vector thumbnail of
    // `path`'s row as a user would; false when the row shows no vector mask.
    bool clickVectorLinkGlyphForTest(const QString& path);
    bool clickVectorMaskThumbnailForTest(const QString& path,
                                         Qt::KeyboardModifiers modifiers = Qt::NoModifier);
    bool shiftClickVectorMaskThumbnailForTest(const QString& path)
    {
        return clickVectorMaskThumbnailForTest(path, Qt::ShiftModifier);
    }
    bool rowPlacedForTest(const QString& path) const;
    bool rowShapeForTest(const QString& path) const;
    bool rowWarpedForTest(const QString& path) const;
    bool rowMissingFontForTest(const QString& path) const;
    bool rowSmartObjectForTest(const QString& path) const;
    // Alt-click the line under `path`'s row, as a user would.
    void altClickBelowRowForTest(const QString& path);
    // Click the eye of a synthetic Smart Filters row (the group header or a
    // filter child); false when the path has no live row.
    bool clickSmartFilterEyeForTest(const QString& path);
    bool rowNameItalicForTest(const QString& path) const;
    bool rowNameUnderlineForTest(const QString& path) const;
    int rowHeightForTest() const;
    QImage rowImageForTest(const QString& path, qreal dpr = 1.0,
                           bool livePalette = false) const;
    QRect rowThumbRectForTest(const QString& path) const;
    QRect rowEyeRectForTest(const QString& path) const;
    QRect rowNameRectForTest(const QString& path) const;
    // The name text the row paints (already right-elided to its band).
    QString rowNameTextForTest(const QString& path) const;
    // The row's rect in viewport coordinates, resolved through the panel's own
    // proxy mapping (so a test clicks the same row the panel would toggle).
    QRect rowViewportRectForTest(const QString& path) const;

    // Follow-up cosmetics hooks: the centred eye gutter, its separator, and the
    // custom drop indicator kind after a synthesized hover (0 above, 1 below,
    // 2 centre). The kind is 0 none, 1 sibling line, 2 drop-into outline.
    bool eyeGutterCentredForTest(const QString& path) const;
    bool eyeSeparatorPresentForTest(const QString& path) const;
    int dropIndicatorForTest(const QString& source, const QString& hover, int where);
    void expandForTest(const QString& path);

    // Filter self-test hooks (lfs_*). Each builds a LayerFilter over the current
    // one, updates the bar, and applies it to the proxy.
    QStringList visiblePathsForTest() const;
    void setFilterNameForTest(const QString& name, bool enabled);
    void setFilterKindForTest(const QStringList& kinds, bool enabled);
    void setFilterModeForTest(const QString& key, bool enabled);
    void setFilterColorForTest(int label, bool enabled);
    void setFilterAttributeForTest(const QString& attr, bool enabled);
    int filterDimensionForTest() const;
    // Isolation-mode hook: release one row from the isolated set.
    void releaseIsolationForTest(const QString& path);
    void setFilterEnabledForTest(bool on);

    // Layer-style panel hooks: the fx badge projection, the row menu with a real
    // path, the Effect filter dimension, and an Alt-click on the fx region.
    bool rowHasStyleForTest(const QString& path) const;
    QRect rowFxRectForTest(const QString& path) const;
    void altClickRowFxForTest(const QString& path);
    bool rowHasBlendIfForTest(const QString& path) const;
    QRect rowBlendIfRectForTest(const QString& path) const;
    QStringList rowMenuTextsForPathForTest(const QString& path);
    QStringList rowMenuCommandIdsForPathForTest(const QString& path);
    QStringList rowMenuCommandIdsForTest(const QString& kind);
    // The actions inside a row-menu submenu (e.g. "Add Layer Mask").
    QStringList rowMenuSubmenuTextsForPathForTest(const QString& path, const QString& submenuText);
    bool rowMenuSubmenuItemEnabledForPathForTest(const QString& path, const QString& submenuText,
                                                 const QString& itemText);
    int rowMenuSeparatorCountForPathForTest(const QString& path);
    bool rowMenuHasAdjacentSeparatorsForPathForTest(const QString& path);
    QString rowMenuToolTipForPathForTest(const QString& path, const QString& text);
    bool rowMenuShowsToolTipsForPathForTest(const QString& path);
    bool doubleClickThumbnailForTest(const QString& path);
    bool doubleClickMaskForTest(const QString& path);
    bool rowMenuEnabledForPathForTest(const QString& path, const QString& text);
    // Build the row menu and trigger the action with `text`.
    bool triggerRowMenuActionForPathForTest(const QString& path, const QString& text);
    // The model row for a path, refreshed once if the row is not yet in the
    // model. Null when the path still names no row.
    const LayerRowNode* menuRowForTest(const QString& path);
    // Layer-effects rows: the synthetic row's kind/name/eye, a click on its
    // eye, its expansion, the CS6 layer-style menu, and a double-click on the
    // fx badge or a row's centre.
    QString rowKindForTest(const QString& path) const;
    QString rowNameForTest(const QString& path) const;
    bool rowVisibleForTest(const QString& path) const;
    bool rowExistsForTest(const QString& path) const;
    bool rowExpandedForTest(const QString& path) const;
    bool clickRowEyeForTest(const QString& path);
    QStringList layerStyleMenuTextsForTest(const QString& path);
    bool layerStyleMenuEnabledForTest(const QString& path, const QString& text);
    bool triggerLayerStyleMenuActionForTest(const QString& path, const QString& text);
    bool doubleClickFxBadgeForTest(const QString& path);
    bool doubleClickRowCenterForTest(const QString& path);
    // Double-click just right of the rendered name label, in the empty row band.
    bool doubleClickRightOfNameForTest(const QString& path);
    // The mask-thumbnail context menu: its item texts/enabled states, and a
    // direct run of one command by its action id (test seam).
    QStringList maskMenuTextsForPathForTest(const QString& path);
    bool maskMenuEnabledForPathForTest(const QString& path, const QString& text);
    bool performMaskActionForTest(const QString& id, const QString& path);
    bool performRowActionForTest(const QString& id, const QString& path);
    void setFilterEffectForTest(const QString& effect, bool enabled);

    // The mask button (layers_panel_mask_menu.cpp).
    QString maskButtonToolTipForTest() const;
    bool maskButtonEnabledForTest() const;
    void clickMaskButtonForTest();
    // Alt-click the mask button as a user would (the button reads the process
    // global modifier, which a synthetic click cannot set).
    void altClickMaskButtonForTest();
    // Run the fx strip button's action with an explicit Alt state (same reason).
    void clickFxButtonForTest(bool alt);
    bool deleteButtonEnabledForTest() const;
    void clickDeleteButtonForTest();
    // The texts of the menu a right-click on `path`'s vector-mask thumbnail opens.
    QStringList vectorMenuTextsForTest(const QString& path);
    // Drive the panel's modal dialogs (Refine Mask, Mask Options): the driver
    // edits the dialog and returns whether it was accepted. Empty restores
    // `runDialog`.
    void setDialogDriverForTest(std::function<bool(QDialog&)> driver);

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
    // Synthesize a left-click with `mods` on `path`'s mask thumbnail.
    bool clickMaskThumbWithModifiersForTest(const QString& path, Qt::KeyboardModifiers mods);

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
