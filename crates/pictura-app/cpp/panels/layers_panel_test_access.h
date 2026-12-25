#pragma once

#include "layers_panel.h"

namespace pictura {

class LayersPanelTestAccess {
public:
    explicit LayersPanelTestAccess(LayersPanel& panel) : panel_(panel) {}

    /// Select the row whose path matches and sync the controls; false when no
    /// such row exists. Test seam for the selection -> Properties wiring.
    bool selectRowForTest(const QString& path);
    /// Synthesize a left click on `path`'s row name, as a user would.
    bool clickRowForTest(const QString& path);
    int refreshCountForTest() const { return panel_.refreshCount_; }
    bool patternActionEnabledForTest() const;

    // Read the projected model and menus, drive solo and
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
    bool triggerSmartFilterMenuActionForTest(const QString& path, const QString& text);
    // Lock-strip toggles by flag: 0 transparency, 1 pixels, 2 position, 3 all.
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

private:
    LayersPanel& panel_;

    // Synthesize a left-click with `mods` on `path`'s mask thumbnail.
    bool clickMaskThumbWithModifiersForTest(const QString& path, Qt::KeyboardModifiers mods);
};

inline LayersPanelTestAccess layersTest(LayersPanel& panel)
{
    return LayersPanelTestAccess(panel);
}

} // namespace pictura
