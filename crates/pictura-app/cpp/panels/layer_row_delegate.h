#pragma once

#include <QtGui/QColor>
#include <QtWidgets/QApplication>
#include <QtWidgets/QStyledItemDelegate>

namespace pictura {

class LayerRowDelegate : public QStyledItemDelegate {
public:
    explicit LayerRowDelegate(QObject* parent = nullptr);

    int thumbnailSize() const { return thumbnailSize_; }
    void setThumbnailSize(int size) { thumbnailSize_ = qMax(0, size); }

    // Fixed eye gutter and per-level content indent, in row-local pixels.
    static constexpr int kEyeColumn = 30;
    static constexpr int kContentPad = 6;
    static constexpr int kIndent = 14;
    static constexpr int kChevronWidth = 16;
    // The gap between the thumbnail (or clip glyph) and the name text.
    static constexpr int kNameGap = 8;
    // The gap either side of a chain glyph between two thumbnails.
    static constexpr int kThumbLinkGap = 2;

    /// True when `index` is a synthetic Smart Filters/effects row.
    static bool isSyntheticRow(const QModelIndex& index);

    /// The nearest non-synthetic ancestor (the owning layer) of a synthetic row.
    QModelIndex owningLayer(const QModelIndex& index) const;

    /// The narrow synthetic eye column: glyph width plus a small pad.
    int syntheticEyeColumnWidth(int rowHeight) const;

    /// The synthetic row's depth below its group header.
    int nestedLevel(const QModelIndex& index) const;

    /// The nested eye column: image-thumbnail right edge plus one step per child.
    QRect nestedEyeColumn(const QRect& itemRect, const QModelIndex& index) const;

    /// The fixed gutter for a layer row; the nested column for a synthetic row.
    QRect eyeColumnRect(const QRect& itemRect, const QModelIndex& index) const;

    /// True when `pos` (row-local) lands in `index`'s visibility-toggle column.
    bool eyeColumnContains(const QRect& itemRect, const QModelIndex& index,
                           const QPoint& pos) const;

    /// The eye glyph's hit-target, centred in the index's visibility column.
    QRect eyeRect(const QRect& itemRect, const QModelIndex& index) const;

    /// The eye's fixed-gutter rect for a layer row (test/hook use).
    QRect eyeRect(const QRect& itemRect) const;

    /// The eye glyph's tint for `label`: a dark tint on bright fills and a
    /// light tint on dark fills, so the glyph stays legible.
    static QColor labelGlyphTint(const QColor& label);

    /// Side of the lock badge: 80% of the old two-thirds-thumbnail side, so it
    /// reads as a badge rather than a second thumbnail.
    int lockBadgeSide() const;

    /// The fx badge's side: 20% smaller than the row thumbnail's badge.
    int fxBadgeSide() const;

    /// The clipping-mask glyph's side: 20% smaller than the old thumb-8 glyph.
    int clipGlyphSide() const;

    /// The lock badge's rect at a row's right edge (as painted).
    QRect lockRect(const QRect& itemRect) const;

    /// The nominal thumbnail side (0 when thumbnails are off).
    int thumbSize() const { return qMax(0, thumbnailSize_); }

    /// The folder glyph's side for a group row: about three quarters of the row
    /// thumbnail, so a folder reads close to a layer thumbnail in size.
    int groupIconSide() const { return qMax(8, (thumbSize() * 3) / 4); }

    /// The vertical inset of the thumbnail slot inside the row.
    static constexpr int kThumbVerticalPad = 2;

    /// The thumbnail slot at `left`: `thumb` wide and the row's full height
    /// (minus a small vertical pad), so a tall document's thumbnail fills the
    /// row vertically rather than floating in a square box.
    QRect thumbSlot(const QRect& itemRect, int left) const;

    /// The square box left of the right-edge badges where the image thumbnail
    /// sits, mirroring paint()'s left-to-right content walk.
    QRect imageThumbBox(const QRect& itemRect, const QModelIndex& index) const;

    /// The x just past the image thumbnail's square slot.
    int imageSlotRight(const QRect& itemRect, const QModelIndex& index) const;

    /// Whether a row paints the fx badge: a layer whose style carries at least
    /// one effect, but never a shape row (its own badge owns the thumbnail
    /// corner). A layer with no style — an adjustment or fill row in
    /// particular — and a layer whose effects are all gone draw no badge, so
    /// the badge and the row's Effects group always appear together.
    bool showsFx(const QModelIndex& index) const;

    /// The fx badge's rect at a row's right edge, immediately left of the lock
    /// badge; empty when the row paints no fx badge.
    QRect fxRect(const QRect& itemRect, const QModelIndex& index) const;

    /// Whether the row draws a lock badge.
    bool showsLockBadge(const QModelIndex& index) const;

    /// The effects-list toggle: independent of showsFx(), so shape rows keep it.
    bool hasEffectsToggle(const QModelIndex& index) const;

    /// Whether `index` draws the smart-filters list toggle.
    bool hasFiltersToggle(const QModelIndex& index) const;

    /// Whether `index` draws the single combined list toggle.
    bool hasListToggle(const QModelIndex& index) const;

    /// The horizontal space the combined list toggle consumes.
    int listToggleAdvance(const QModelIndex& index) const;

    /// The single list toggle at the row's right edge, immediately left of the
    /// lock badge and right of the fx badge.
    QRect listToggleRect(const QRect& itemRect, const QModelIndex& index) const;

    /// Whether the combined list is open for `index`.
    static bool listOpen(const QModelIndex& index);

    /// Whether a row is a member of a link set (and so paints the chain badge).
    bool showsLink(const QModelIndex& index) const;

    /// The linked-layer chain badge's side: the same as the fx/lock badge.
    int linkBadgeSide() const;

    /// The horizontal space a row's link badge consumes at the right edge; zero
    /// when the row is unlinked or the asset is missing.
    int linkBadgeAdvance(const QModelIndex& index) const;

    /// The link badge's rect at a row's right edge, immediately left of the fx
    /// badge; empty when the row is unlinked or the asset is missing.
    QRect linkBadgeRect(const QRect& itemRect, const QModelIndex& index) const;

    static int blendIfChipWidth() { return 16; }

    /// The horizontal space a row's Blend If chip consumes at the right edge.
    int blendIfAdvance(const QModelIndex& index) const;

    /// The `Blend If` chip's rect at a row's right edge, immediately left of the
    /// fx/lock badges; empty when the row's Blend If is default or absent.
    QRect blendIfRect(const QRect& itemRect, const QModelIndex& index) const;

    /// The x where a row's content begins: the eye gutter plus the per-depth
    /// indent, plus the chevron slot only for expandable rows. Shared by
    /// thumbRect, nameRect, and paint() so the three never disagree.
    int contentLeft(const QRect& itemRect, const QModelIndex& index) const;

    /// The expand/collapse chevron's hit-target for `index`, in the reserved
    /// slot just before the row content.
    QRect chevronRect(const QRect& itemRect, const QModelIndex& index) const;

    /// Letterbox a thumbnail slot `box` to the document aspect, never more extreme than 3:1.
    QRect letterboxedThumb(const QRect& box, const QModelIndex& index) const;

    /// Whether a row paints an icon rather than a raster image: a type "T" card,
    /// an adjustment-kind icon, a content-less synthetic row (Smart Filters,
    /// layer effects), or a group's folder glyph. A fill row carries a raster
    /// preview and a pixel/background/shape row its own, so neither is icon-only.
    bool iconOnlyRow(const QModelIndex& index) const;

    /// Whether a row draws a 1:1 square card rather than a document-aspect
    /// letterboxed card: an icon-only row (type, adjustment icon, content-less
    /// synthetic row) or a fill row. A group is excluded so its slot and hit
    /// rectangle are unchanged.
    bool squareThumbCard(const QModelIndex& index) const;

    /// The image thumbnail's drawn card rect: a type card, an adjustment-kind
    /// icon, a fill preview, and a content-less synthetic row keep a square (1:1)
    /// card regardless of the document's aspect; every other non-group layer is
    /// letterboxed to the document. A group keeps its slot.
    QRect thumbnailCard(const QRect& box, const QModelIndex& index) const;

    /// The thumbnail's hit-target, mirroring the x/y math paint() lays out, as
    /// the drawn card (document-aspect for a regular layer, square for an icon or
    /// fill card). Empty when thumbnails are off.
    QRect thumbRect(const QRect& itemRect, const QModelIndex& index) const;

    /// The lower-right kind badge (shape / smart object) corner on a row's image
    /// thumbnail slot; empty when thumbnails are off. Shared by paint() and the
    /// tests so the painted and asserted corners agree.
    QRect kindBadgeRect(const QRect& itemRect, const QModelIndex& index) const;

    /// The right edge left for the mask thumbnail after the lock and fx badges,
    /// mirroring paint()'s walk so the mask and link rects agree with it.
    int badgesRight(const QRect& itemRect, const QModelIndex& index) const;

    /// Side of the link/chain glyph slot between two thumbnails.
    static int linkSide(int thumb) { return qMax(8, thumb / 2); }

    /// The link/chain glyph's hit-target immediately right of the image
    /// thumbnail (the mask link); empty when thumbnails are off or the row
    /// carries no raster mask.
    QRect linkGlyphRect(const QRect& itemRect, const QModelIndex& index) const;

    /// The mask thumbnail's hit-target, immediately right of the mask link;
    /// empty when thumbnails are off or the row carries no raster mask.
    QRect maskThumbRect(const QRect& itemRect, const QModelIndex& index) const;

    /// The x just past the mask thumbnail's square slot (or the image slot when
    /// the row carries no raster mask).
    int maskSlotRight(const QRect& itemRect, const QModelIndex& index) const;

    /// The vector link/chain glyph's hit-target immediately right of the mask
    /// thumbnail (or the image thumbnail without a raster mask); empty without a
    /// vector mask.
    QRect vectorLinkGlyphRect(const QRect& itemRect, const QModelIndex& index) const;

    /// The vector-mask thumbnail's hit-target, immediately right of the vector
    /// link; empty when thumbnails are off or the row carries no vector mask.
    QRect vectorMaskThumbRect(const QRect& itemRect, const QModelIndex& index) const;

    /// The x just past the last thumbnail slot (image, mask, or vector).
    int thumbsRight(const QRect& itemRect, const QModelIndex& index) const;

    /// The label band a row reserves for its name: from the rendered label's
    /// left edge to the right-edge cap left by the badges actually present.
    /// Shared by paint, the double-click hit target, and the inline editor.
    QRect nameBandRect(const QRect& itemRect, const QModelIndex& index) const;

    /// The rendered name label's rect: the middle-elided text width inside the
    /// available band, floored to a one-pixel hit target at the label's left.
    /// `drawnText` receives that same elided text, so paint never elides twice.
    QRect nameRect(const QRect& itemRect, const QModelIndex& index,
                   const QFont& baseFont = QApplication::font(),
                   QString* drawnText = nullptr) const;

    /// One named row height (floor 32 px) shared by sizeHint and centring; a
    /// Medium (24 px) thumbnail row lands at 36 px. A folder row is shorter.
    static constexpr int kRowHeightFloor = 32;
    static constexpr int kGroupRowShrink = 6;
    // A synthetic list row is sized by its text plus this padding, not by the
    // layer thumbnail, so the compact effect/filter list keeps breathing room.
    static constexpr int kSyntheticRowPad = 4;
    static constexpr int kSyntheticRowMin = 24;
    // The clipping glyph's gap before the thumbnail.
    static constexpr int kClipGap = 4;
    int rowHeight() const { return qMax(kRowHeightFloor, thumbnailSize_ + 12); }

    /// The row name's font: Background italic, linked/placed (and clip-base)
    /// underlined. Shared by paint and the self-test so one rule is asserted.
    QFont nameFont(const QFont& base, const QModelIndex& index) const;

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override;

    /// A plain line edit, not the base class's expanding one: the expanding
    /// editor resizes itself to its text after setEditorData and would undo the
    /// label-band geometry below.
    QWidget* createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                          const QModelIndex& index) const override;

    /// Confine the inline rename editor to the rendered label plus the name gap,
    /// capped at the label band. The base class uses the whole row, which hides
    /// the trailing lock/fx/list badges and makes a short name span the panel.
    void updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option,
                              const QModelIndex& index) const override;

    /// CS6 rename navigation. The view installs this delegate as the editor's
    /// event filter, whose base implementation commits `Tab`/`Shift+Tab` and
    /// closes the editor without moving. Handling the keys here lets the close
    /// hint move the editor to the adjacent visible row, with no wrap at the
    /// ends.
    bool eventFilter(QObject* object, QEvent* event) override;

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;

private:
    static bool singularActive(bool selected, const QWidget* widget, const QModelIndex& index);

    static void paintBrackets(QPainter* painter, const QRect& r);

    /// The CS6 disabled-mask mark: a red cross over the thumbnail.
    static void paintDisabledCross(QPainter* painter, const QRect& thumb, int side);

    static const QPixmap& checkerTile();

    /// Suppress a row's bottom rule while the next visible row continues the
    /// block. A layer row also requires its first synthetic row to be visible,
    /// so a filter that hides the list does not leave a missing boundary.
    bool continuesBlock(const QModelIndex& index, const QWidget* widget) const;

    static void paintListToggle(QPainter* painter, const QRect& rect, bool open);

    static void paintAsset(QPainter* painter, const QRect& rect, const QString& assetId,
                           const QColor& tint = QColor());

    /// The lower-right kind badge (shape / smart object): a base-filled corner
    /// with the icon rendered at the painter's device pixel ratio, so it stays
    /// crisp on a high-density display.
    static void paintKindBadge(QPainter* painter, const QRect& corner, const QString& assetId,
                               const QColor& base);

    /// The chain glyph between two thumbnails: the link/unlink icon rotated a
    /// quarter turn so it reads vertically between the side-by-side thumbnails.
    static QPixmap linkPixmap(bool linked, int side);

    int thumbnailSize_ = 24;
};

} // namespace pictura
