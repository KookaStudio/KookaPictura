#pragma once

#include "layers_panel_model.h"

#include <QtGui/QFontMetrics>
#include <QtGui/QPainterPath>
#include <QtGui/QTransform>
#include <QtGui/qrgb.h>

namespace pictura {
/// A hand-built row for the kind-only row-menu test hooks.
LayerRowNode syntheticRow(const QString& kind, bool shape = false, bool smart = false);

class LayerRowDelegate : public QStyledItemDelegate {
public:
    explicit LayerRowDelegate(QObject* parent = nullptr)
        : QStyledItemDelegate(parent)
    {
    }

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
    static bool isSyntheticRow(const QModelIndex& index)
    {
        const QString kind = index.data(KindRole).toString();
        return kind.startsWith(QLatin1String("smart-filter"))
            || kind.startsWith(QLatin1String("layer-effect"));
    }

    /// The nearest non-synthetic ancestor (the owning layer) of a synthetic row.
    QModelIndex owningLayer(const QModelIndex& index) const
    {
        QModelIndex parent = index.parent();
        while (parent.isValid() && isSyntheticRow(parent)) {
            parent = parent.parent();
        }
        return parent;
    }

    /// The narrow synthetic eye column: glyph width plus a small pad.
    int syntheticEyeColumnWidth(int rowHeight) const
    {
        return qBound(12, rowHeight, 16) + 2;
    }

    /// The synthetic row's depth below its group header.
    int nestedLevel(const QModelIndex& index) const
    {
        const QModelIndex layer = owningLayer(index);
        if (!layer.isValid()) {
            return 0;
        }
        return qMax(0, index.data(DepthRole).toInt() - layer.data(DepthRole).toInt() - 1);
    }

    /// The nested eye column: image-thumbnail right edge plus one step per child.
    QRect nestedEyeColumn(const QRect& itemRect, const QModelIndex& index) const
    {
        const QModelIndex layer = owningLayer(index);
        if (!layer.isValid()) {
            return QRect(itemRect.left(), itemRect.top(), syntheticEyeColumnWidth(itemRect.height()),
                         itemRect.height());
        }
        const int left = imageSlotRight(itemRect, layer) + nestedLevel(index) * kIndent;
        return QRect(left, itemRect.top(), syntheticEyeColumnWidth(itemRect.height()),
                     itemRect.height());
    }

    /// The fixed gutter for a layer row; the nested column for a synthetic row.
    QRect eyeColumnRect(const QRect& itemRect, const QModelIndex& index) const
    {
        if (isSyntheticRow(index)) {
            return nestedEyeColumn(itemRect, index);
        }
        return QRect(itemRect.left(), itemRect.top(), kEyeColumn, itemRect.height());
    }

    /// True when `pos` (row-local) lands in `index`'s visibility-toggle column.
    bool eyeColumnContains(const QRect& itemRect, const QModelIndex& index,
                           const QPoint& pos) const
    {
        return eyeColumnRect(itemRect, index).contains(pos);
    }

    /// The eye glyph's hit-target, centred in the index's visibility column.
    QRect eyeRect(const QRect& itemRect, const QModelIndex& index) const
    {
        const QRect column = eyeColumnRect(itemRect, index);
        const int width = qBound(12, itemRect.height(), 16);
        return QRect(column.left() + (column.width() - width) / 2, itemRect.top(), width,
                     itemRect.height());
    }

    /// The eye's fixed-gutter rect for a layer row (test/hook use).
    QRect eyeRect(const QRect& itemRect) const
    {
        const int width = qBound(12, itemRect.height(), 16);
        return QRect(itemRect.left() + (kEyeColumn - width) / 2, itemRect.top(), width,
                     itemRect.height());
    }

    /// The eye glyph's tint for `label`: a dark tint on bright fills and a
    /// light tint on dark fills, so the glyph stays legible.
    static QColor labelGlyphTint(const QColor& label)
    {
        if (!label.isValid()) {
            return {};
        }
        // ponytail: fixed 85 qGray split, retune if the label sheet changes.
        return qGray(label.rgb()) >= 85 ? QColor(20, 20, 20) : QColor(240, 240, 240);
    }

    /// Side of the lock badge: 80% of the old two-thirds-thumbnail side, so it
    /// reads as a badge rather than a second thumbnail.
    int lockBadgeSide() const
    {
        const int thumb = qMax(0, thumbnailSize_);
        return qMax(8, qRound(thumb * (2.0 / 3.0) * 0.8));
    }

    /// The fx badge's side: 20% smaller than the row thumbnail's badge.
    int fxBadgeSide() const
    {
        const int base = qMax(12, thumbSize() > 0 ? thumbSize() : 16);
        return qMax(10, qRound(base * 0.8));
    }

    /// The clipping-mask glyph's side: 20% smaller than the old thumb-8 glyph.
    int clipGlyphSide() const
    {
        const int base = thumbSize() > 0 ? thumbSize() - 8 : 12;
        return qMax(8, qRound(base * 0.8));
    }

    /// The lock badge's rect at a row's right edge (as painted).
    QRect lockRect(const QRect& itemRect) const
    {
        const int side = lockBadgeSide();
        return QRect(itemRect.right() - 3 - side,
                     itemRect.top() + (itemRect.height() - side) / 2, side, side);
    }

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
    QRect thumbSlot(const QRect& itemRect, int left) const
    {
        const int thumb = qMax(0, thumbnailSize_);
        const int pad = qMin(kThumbVerticalPad, qMax(0, (itemRect.height() - thumb) / 2));
        return QRect(left, itemRect.top() + pad, thumb, qMax(1, itemRect.height() - 2 * pad));
    }

    /// The square box left of the right-edge badges where the image thumbnail
    /// sits, mirroring paint()'s left-to-right content walk.
    QRect imageThumbBox(const QRect& itemRect, const QModelIndex& index) const
    {
        int x = contentLeft(itemRect, index);
        if (index.data(ClippingRole).toBool()) {
            const int side = clipGlyphSide();
            if (!pictura::icon(QStringLiteral("layers.clipMask")).pixmap(side, side).isNull()) {
                x += side + kClipGap;
            }
        }
        return thumbSlot(itemRect, x);
    }

    /// The x just past the image thumbnail's square slot.
    int imageSlotRight(const QRect& itemRect, const QModelIndex& index) const
    {
        return imageThumbBox(itemRect, index).right() + 1;
    }

    /// Whether a row paints the fx badge: a layer whose style carries at least
    /// one effect, but never a shape row (its own badge owns the thumbnail
    /// corner). A layer with no style — an adjustment or fill row in
    /// particular — and a layer whose effects are all gone draw no badge, so
    /// the badge and the row's Effects group always appear together.
    bool showsFx(const QModelIndex& index) const
    {
        return !index.data(LayerRowShapeRole).toBool()
            && index.data(HasLayerStyleRole).toBool()
            && !index.data(StyleEffectsRole).toStringList().isEmpty();
    }

    /// The fx badge's rect at a row's right edge, immediately left of the lock
    /// badge; empty when the row paints no fx badge.
    QRect fxRect(const QRect& itemRect, const QModelIndex& index) const
    {
        if (!showsFx(index)) {
            return {};
        }
        const int badge = fxBadgeSide();
        if (pictura::icon(QStringLiteral("layers.fx")).pixmap(badge, badge).isNull()) {
            return {};
        }
        int right = itemRect.right() - 3;
        if (showsLockBadge(index)) {
            right -= lockBadgeSide() + 3;
        }
        right -= listToggleAdvance(index);
        return QRect(right - badge, itemRect.top() + (itemRect.height() - badge) / 2, badge,
                     badge);
    }

    /// Whether the row draws a lock badge.
    bool showsLockBadge(const QModelIndex& index) const
    {
        return index.data(LockBadgeRole).toInt() != 0
            && !pictura::icon(QStringLiteral("layers.lockAll"))
                    .pixmap(lockBadgeSide(), lockBadgeSide())
                    .isNull();
    }

    /// The effects-list toggle: independent of showsFx(), so shape rows keep it.
    bool hasEffectsToggle(const QModelIndex& index) const
    {
        return !isSyntheticRow(index) && index.data(HasLayerStyleRole).toBool()
            && !index.data(StyleEffectsRole).toStringList().isEmpty();
    }

    /// Whether `index` draws the smart-filters list toggle.
    bool hasFiltersToggle(const QModelIndex& index) const
    {
        return !isSyntheticRow(index) && index.data(HasSmartFiltersRole).toBool();
    }

    /// Whether `index` draws the single combined list toggle.
    bool hasListToggle(const QModelIndex& index) const
    {
        return !isSyntheticRow(index)
            && (hasEffectsToggle(index) || hasFiltersToggle(index));
    }

    /// The horizontal space the combined list toggle consumes.
    int listToggleAdvance(const QModelIndex& index) const
    {
        return hasListToggle(index) ? kChevronWidth + 3 : 0;
    }

    /// The single list toggle at the row's right edge, immediately left of the
    /// lock badge and right of the fx badge.
    QRect listToggleRect(const QRect& itemRect, const QModelIndex& index) const
    {
        if (!hasListToggle(index)) {
            return {};
        }
        const int side = qMin(kChevronWidth, itemRect.height());
        int right = itemRect.right() - 3;
        if (showsLockBadge(index)) {
            right -= lockBadgeSide() + 3;
        }
        return QRect(right - side, itemRect.top() + (itemRect.height() - side) / 2, side, side);
    }

    /// Whether the combined list is open for `index`.
    static bool listOpen(const QModelIndex& index)
    {
        return index.data(EffectsListOpenRole).toBool()
            || index.data(FiltersListOpenRole).toBool();
    }

    /// Whether a row is a member of a link set (and so paints the chain badge).
    bool showsLink(const QModelIndex& index) const
    {
        return index.data(LayerRowLinkedRole).toBool();
    }

    /// The linked-layer chain badge's side: the same as the fx/lock badge.
    int linkBadgeSide() const
    {
        const int thumb = qMax(0, thumbnailSize_);
        return qMax(12, thumb > 0 ? thumb : 16);
    }

    /// The horizontal space a row's link badge consumes at the right edge; zero
    /// when the row is unlinked or the asset is missing.
    int linkBadgeAdvance(const QModelIndex& index) const
    {
        if (!showsLink(index)) {
            return 0;
        }
        const int side = linkBadgeSide();
        return pictura::icon(QStringLiteral("layers.link2")).pixmap(side, side).isNull()
            ? 0
            : side + 3;
    }

    /// The link badge's rect at a row's right edge, immediately left of the fx
    /// badge; empty when the row is unlinked or the asset is missing.
    QRect linkBadgeRect(const QRect& itemRect, const QModelIndex& index) const
    {
        if (linkBadgeAdvance(index) == 0) {
            return {};
        }
        const int side = linkBadgeSide();
        const int badge = fxBadgeSide();
        int right = itemRect.right() - 3;
        if (showsLockBadge(index)) {
            right -= lockBadgeSide() + 3;
        }
        right -= listToggleAdvance(index);
        if (showsFx(index)
            && !pictura::icon(QStringLiteral("layers.fx")).pixmap(badge, badge).isNull()) {
            right -= badge + 3;
        }
        return QRect(right - side, itemRect.top() + (itemRect.height() - side) / 2, side, side);
    }

    static int blendIfChipWidth() { return 16; }

    /// The horizontal space a row's Blend If chip consumes at the right edge.
    int blendIfAdvance(const QModelIndex& index) const
    {
        return index.data(HasBlendIfRole).toBool() ? blendIfChipWidth() + 3 : 0;
    }

    /// The `Blend If` chip's rect at a row's right edge, immediately left of the
    /// fx/lock badges; empty when the row's Blend If is default or absent.
    QRect blendIfRect(const QRect& itemRect, const QModelIndex& index) const
    {
        if (!index.data(HasBlendIfRole).toBool()) {
            return {};
        }
        const int width = blendIfChipWidth();
        const int right = badgesRight(itemRect, index) + width + 3;
        const int height = qBound(12, itemRect.height() - 8, 18);
        return QRect(right - width, itemRect.top() + (itemRect.height() - height) / 2, width,
                     height);
    }

    /// The x where a row's content begins: the eye gutter plus the per-depth
    /// indent, plus the chevron slot only for expandable rows. Shared by
    /// thumbRect, nameRect, and paint() so the three never disagree.
    int contentLeft(const QRect& itemRect, const QModelIndex& index) const
    {
        if (isSyntheticRow(index)) {
            return eyeColumnRect(itemRect, index).right() + 1;
        }
        const int depth = index.data(DepthRole).toInt();
        // A folder row uses half the content pad, so its name column starts
        // closer to the gutter; child-layer visibility controls are untouched.
        const int pad = index.data(KindRole).toString() == QLatin1String("group")
            ? kContentPad / 2
            : kContentPad;
        int x = itemRect.left() + kEyeColumn + pad + qMax(0, depth) * kIndent;
        if (index.data(ExpandableRole).toBool()) {
            x += kChevronWidth;
        }
        return x;
    }

    /// The expand/collapse chevron's hit-target for `index`, in the reserved
    /// slot just before the row content.
    QRect chevronRect(const QRect& itemRect, const QModelIndex& index) const
    {
        const int side = qMin(kChevronWidth, itemRect.height());
        int left = contentLeft(itemRect, index);
        if (index.data(ExpandableRole).toBool()) {
            left -= kChevronWidth;
        }
        return QRect(left, itemRect.top() + (itemRect.height() - side) / 2, side, side);
    }

    /// Letterbox a thumbnail slot `box` to the document aspect, never more extreme than 3:1.
    QRect letterboxedThumb(const QRect& box, const QModelIndex& index) const
    {
        if (box.isEmpty()) {
            return box;
        }
        const int documentWidth = index.data(DocumentWidthRole).toInt();
        const int documentHeight = index.data(DocumentHeightRole).toInt();
        if (documentWidth <= 0 || documentHeight <= 0) {
            return box;
        }
        int width = box.width();
        int height = box.height();
        if (static_cast<qint64>(documentWidth) * box.height()
            > static_cast<qint64>(documentHeight) * box.width()) {
            // The document is wider than the box: fit by width.
            height = qMax(1, qRound(static_cast<double>(box.width()) * documentHeight
                                    / documentWidth));
            height = qMax(height, (width + 2) / 3);
        } else {
            // The document is taller than the box: fit by height.
            width = qMax(1, qRound(static_cast<double>(box.height()) * documentWidth
                                   / documentHeight));
            width = qMax(width, (height + 2) / 3);
        }
        return QRect(box.left() + (box.width() - width) / 2,
                     box.top() + (box.height() - height) / 2, width, height);
    }

    /// Whether a row paints an icon rather than a raster image: a type "T" card,
    /// an adjustment-kind icon, a content-less synthetic row (Smart Filters,
    /// layer effects), or a group's folder glyph. A fill row carries a raster
    /// preview and a pixel/background/shape row its own, so neither is icon-only.
    bool iconOnlyRow(const QModelIndex& index) const
    {
        const QString kind = index.data(KindRole).toString();
        if (kind == QLatin1String("group") || kind == QLatin1String("type")) {
            return true;
        }
        if (kind == QLatin1String("adjustment")) {
            return index.data(ThumbnailRole).value<QImage>().isNull();
        }
        return kind.startsWith(QLatin1String("smart-filter"))
            || kind.startsWith(QLatin1String("layer-effect"));
    }

    /// Whether a row draws a 1:1 square card rather than a document-aspect
    /// letterboxed card: an icon-only row (type, adjustment icon, content-less
    /// synthetic row) or a fill row. A group is excluded so its slot and hit
    /// rectangle are unchanged.
    bool squareThumbCard(const QModelIndex& index) const
    {
        const QString kind = index.data(KindRole).toString();
        if (kind == QLatin1String("group")) {
            return false;
        }
        if (isSyntheticRow(index) && !index.data(ThumbnailRole).value<QImage>().isNull()) return false;
        return kind == QLatin1String("adjustment") || iconOnlyRow(index);
    }

    /// The image thumbnail's drawn card rect: a type card, an adjustment-kind
    /// icon, a fill preview, and a content-less synthetic row keep a square (1:1)
    /// card regardless of the document's aspect; every other non-group layer is
    /// letterboxed to the document. A group keeps its slot.
    QRect thumbnailCard(const QRect& box, const QModelIndex& index) const
    {
        if (box.isEmpty() || index.data(KindRole).toString() == QLatin1String("group")) {
            return box;
        }
        if (squareThumbCard(index)) {
            const int side = qMin(box.width(), box.height());
            return QRect(box.left() + (box.width() - side) / 2,
                         box.top() + (box.height() - side) / 2, side, side);
        }
        return letterboxedThumb(box, index);
    }

    /// The thumbnail's hit-target, mirroring the x/y math paint() lays out, as
    /// the drawn card (document-aspect for a regular layer, square for an icon or
    /// fill card). Empty when thumbnails are off.
    QRect thumbRect(const QRect& itemRect, const QModelIndex& index) const
    {
        if (thumbSize() <= 0) {
            return {};
        }
        if (isSyntheticRow(index)) {
            if (index.data(ThumbnailRole).value<QImage>().isNull()) {
                return {};
            }
            const int left = eyeColumnRect(itemRect, index).right() + 1 + kNameGap / 2;
            return letterboxedThumb(thumbSlot(itemRect, left), index);
        }
        return thumbnailCard(imageThumbBox(itemRect, index), index);
    }

    /// The lower-right kind badge (shape / smart object) corner on a row's image
    /// thumbnail slot; empty when thumbnails are off. Shared by paint() and the
    /// tests so the painted and asserted corners agree.
    QRect kindBadgeRect(const QRect& itemRect, const QModelIndex& index) const
    {
        const int thumb = thumbSize();
        if (thumb <= 0) {
            return {};
        }
        const int side = qMax(8, thumb / 2);
        const QRect box = imageThumbBox(itemRect, index);
        return QRect(box.right() - side + 3, box.bottom() - side + 3, side, side);
    }

    /// The right edge left for the mask thumbnail after the lock and fx badges,
    /// mirroring paint()'s walk so the mask and link rects agree with it.
    int badgesRight(const QRect& itemRect, const QModelIndex& index) const
    {
        const int badge = fxBadgeSide();
        int right = itemRect.right() - 3;
        if (showsLockBadge(index)) {
            right -= lockBadgeSide() + 3;
        }
        right -= listToggleAdvance(index);
        if (showsFx(index)
            && !pictura::icon(QStringLiteral("layers.fx")).pixmap(badge, badge).isNull()) {
            right -= badge + 3;
        }
        right -= linkBadgeAdvance(index);
        right -= blendIfAdvance(index);
        return right;
    }

    /// Side of the link/chain glyph slot between two thumbnails.
    static int linkSide(int thumb) { return qMax(8, thumb / 2); }

    /// The link/chain glyph's hit-target immediately right of the image
    /// thumbnail (the mask link); empty when thumbnails are off or the row
    /// carries no raster mask.
    QRect linkGlyphRect(const QRect& itemRect, const QModelIndex& index) const
    {
        const int thumb = thumbSize();
        if (thumb <= 0 || index.data(MaskThumbnailRole).value<QImage>().isNull()) {
            return {};
        }
        const int side = linkSide(thumb);
        const int left = imageSlotRight(itemRect, index) + kThumbLinkGap;
        return QRect(left, itemRect.top() + (itemRect.height() - side) / 2, side, side);
    }

    /// The mask thumbnail's hit-target, immediately right of the mask link;
    /// empty when thumbnails are off or the row carries no raster mask.
    QRect maskThumbRect(const QRect& itemRect, const QModelIndex& index) const
    {
        const int thumb = thumbSize();
        if (isSyntheticRow(index)) return thumb > 0 ? thumbRect(itemRect, index) : QRect();
        if (thumb <= 0 || index.data(MaskThumbnailRole).value<QImage>().isNull()) return {};
        const int side = linkSide(thumb);
        const int left = imageSlotRight(itemRect, index) + kThumbLinkGap + side + kThumbLinkGap;
        return letterboxedThumb(thumbSlot(itemRect, left), index);
    }

    /// The x just past the mask thumbnail's square slot (or the image slot when
    /// the row carries no raster mask).
    int maskSlotRight(const QRect& itemRect, const QModelIndex& index) const
    {
        const int thumb = thumbSize();
        if (thumb <= 0 || index.data(MaskThumbnailRole).value<QImage>().isNull()) {
            return imageSlotRight(itemRect, index);
        }
        return imageSlotRight(itemRect, index) + kThumbLinkGap + linkSide(thumb) + kThumbLinkGap
            + thumb;
    }

    /// The vector link/chain glyph's hit-target immediately right of the mask
    /// thumbnail (or the image thumbnail without a raster mask); empty without a
    /// vector mask.
    QRect vectorLinkGlyphRect(const QRect& itemRect, const QModelIndex& index) const
    {
        const int thumb = thumbSize();
        if (thumb <= 0 || index.data(VectorMaskThumbnailRole).value<QImage>().isNull()) {
            return {};
        }
        const int side = linkSide(thumb);
        const int left = maskSlotRight(itemRect, index) + kThumbLinkGap;
        return QRect(left, itemRect.top() + (itemRect.height() - side) / 2, side, side);
    }

    /// The vector-mask thumbnail's hit-target, immediately right of the vector
    /// link; empty when thumbnails are off or the row carries no vector mask.
    QRect vectorMaskThumbRect(const QRect& itemRect, const QModelIndex& index) const
    {
        const int thumb = thumbSize();
        if (thumb <= 0 || index.data(VectorMaskThumbnailRole).value<QImage>().isNull()) {
            return {};
        }
        const int side = linkSide(thumb);
        const int left = maskSlotRight(itemRect, index) + kThumbLinkGap + side + kThumbLinkGap;
        return letterboxedThumb(thumbSlot(itemRect, left), index);
    }

    /// The x just past the last thumbnail slot (image, mask, or vector).
    int thumbsRight(const QRect& itemRect, const QModelIndex& index) const
    {
        if (isSyntheticRow(index)) {
            const int right = eyeColumnRect(itemRect, index).right() + 1;
            return thumbSize() > 0 && !index.data(ThumbnailRole).value<QImage>().isNull()
                ? right + kNameGap / 2 + thumbSize() : right;
        }
        const int thumb = thumbSize();
        if (thumb > 0 && !index.data(VectorMaskThumbnailRole).value<QImage>().isNull()) {
            return maskSlotRight(itemRect, index) + kThumbLinkGap + linkSide(thumb)
                + kThumbLinkGap + thumb;
        }
        return maskSlotRight(itemRect, index);
    }

    /// The label band a row reserves for its name: from the rendered label's
    /// left edge to the right-edge cap left by the badges actually present.
    /// Shared by paint, the double-click hit target, and the inline editor.
    QRect nameBandRect(const QRect& itemRect, const QModelIndex& index) const;

    /// The rendered name label's rect: the middle-elided text width inside the
    /// available band, floored to a one-pixel hit target at the label's left.
    /// `drawnText` receives that same elided text, so paint never elides twice.
    QRect nameRect(const QRect& itemRect, const QModelIndex& index,
                   const QFont& baseFont = QApplication::font(),
                   QString* drawnText = nullptr) const
    {
        const QRect band = nameBandRect(itemRect, index);
        const QFontMetrics metrics(nameFont(baseFont, index));
        const QString elided = metrics.elidedText(index.data(Qt::DisplayRole).toString(),
                                                  Qt::ElideMiddle, band.width());
        if (drawnText) *drawnText = elided;
        const int width = qBound(1, metrics.horizontalAdvance(elided), band.width());
        return QRect(band.left(), band.top(), width, band.height());
    }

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
    QFont nameFont(const QFont& base, const QModelIndex& index) const
    {
        QFont font = base;
        font.setItalic(index.data(KindRole).toString() == QLatin1String("background"));
        font.setUnderline(index.data(ClipBaseRole).toBool()
                          || index.data(LayerRowLinkedRole).toBool()
                          || index.data(LayerRowPlacedRole).toBool());
        if (base.pixelSize() > 0) {
            font.setPixelSize(qMax(1, base.pixelSize() - 2));
        } else if (base.pointSize() > 0) {
            font.setPointSize(qMax(1, base.pointSize() - 2));
        }
        return font;
    }

    QSize sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const override
    {
        if (isSyntheticRow(index)) {
            if (!index.data(ThumbnailRole).value<QImage>().isNull()) return QSize(200, rowHeight());
            const int fontHeight = QFontMetrics(nameFont(option.font, index)).height();
            return QSize(200, qMax(kSyntheticRowMin, fontHeight + 2 * kSyntheticRowPad));
        }
        const int shrink =
            index.data(KindRole).toString() == QLatin1String("group") ? kGroupRowShrink : 0;
        return QSize(200, qMax(kRowHeightFloor - kGroupRowShrink, rowHeight() - shrink));
    }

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
    bool eventFilter(QObject* object, QEvent* event) override
    {
        if (event->type() == QEvent::KeyPress) {
            auto* key = static_cast<QKeyEvent*>(event);
            if (key->key() == Qt::Key_Tab || key->key() == Qt::Key_Backtab) {
                const bool back = key->key() == Qt::Key_Backtab
                    || (key->modifiers() & Qt::ShiftModifier);
                auto* view = qobject_cast<QTreeView*>(parent());
                QModelIndex neighbour;
                if (view) {
                    const QModelIndex current = view->currentIndex();
                    neighbour = back ? view->indexAbove(current) : view->indexBelow(current);
                    if (neighbour.isValid()) {
                        view->setCurrentIndex(neighbour);
                    }
                }
                if (auto* editor = qobject_cast<QWidget*>(object)) {
                    emit commitData(editor);
                    emit closeEditor(editor, QAbstractItemDelegate::NoHint);
                }
                Q_UNUSED(neighbour);
                return true;
            }
        }
        return QStyledItemDelegate::eventFilter(object, event);
    }

    void paint(QPainter* painter, const QStyleOptionViewItem& option,
               const QModelIndex& index) const override;

private:
    static bool singularActive(bool selected, const QWidget* widget, const QModelIndex& index)
    {
        if (!selected) {
            return false;
        }
        const auto* treeView = qobject_cast<const QTreeView*>(widget);
        return treeView && treeView->selectionModel()
            && treeView->selectionModel()->selectedRows(0).size() == 1;
    }

    static void paintBrackets(QPainter* painter, const QRect& r)
    {
        painter->setPen(QPen(Qt::white, 1));
        const int len = qMax(2, qMin(r.width(), r.height()) / 3);
        painter->drawLine(r.left(), r.top(), r.left() + len, r.top());
        painter->drawLine(r.left(), r.top(), r.left(), r.top() + len);
        painter->drawLine(r.right() - len, r.top(), r.right(), r.top());
        painter->drawLine(r.right(), r.top(), r.right(), r.top() + len);
        painter->drawLine(r.left(), r.bottom() - len, r.left(), r.bottom());
        painter->drawLine(r.left(), r.bottom(), r.left() + len, r.bottom());
        painter->drawLine(r.right() - len, r.bottom(), r.right(), r.bottom());
        painter->drawLine(r.right(), r.bottom() - len, r.right(), r.bottom());
    }

    /// The CS6 disabled-mask mark: a red cross over the thumbnail.
    static void paintDisabledCross(QPainter* painter, const QRect& thumb, int side)
    {
        painter->save();
        painter->setPen(QPen(QColor(0xE0, 0x20, 0x20), qMax(1, side / 10)));
        const QRect cross = thumb.adjusted(2, 2, -2, -2);
        painter->drawLine(cross.topLeft(), cross.bottomRight());
        painter->drawLine(cross.topRight(), cross.bottomLeft());
        painter->restore();
    }

    static const QPixmap& checkerTile()
    {
        static const QPixmap tile = [] {
            QPixmap pixmap(8, 8);
            pixmap.fill(QColor(0xC8, 0xC8, 0xC8));
            QPainter painter(&pixmap);
            painter.fillRect(0, 0, 4, 4, QColor(0xFF, 0xFF, 0xFF));
            painter.fillRect(4, 4, 4, 4, QColor(0xFF, 0xFF, 0xFF));
            return pixmap;
        }();
        return tile;
    }

    /// Suppress a row's bottom rule while the next visible row continues the
    /// block. A layer row also requires its first synthetic row to be visible,
    /// so a filter that hides the list does not leave a missing boundary.
    bool continuesBlock(const QModelIndex& index, const QWidget* widget) const
    {
        const auto* view = qobject_cast<const QTreeView*>(widget);
        if (isSyntheticRow(index)) {
            if (!view) {
                return true;
            }
            const QModelIndex next = view->indexBelow(index);
            return next.isValid() && isSyntheticRow(next);
        }
        if (!listOpen(index) || !view) {
            return false;
        }
        const QModelIndex next = view->indexBelow(index);
        return next.isValid() && isSyntheticRow(next);
    }

    static void paintListToggle(QPainter* painter, const QRect& rect, bool open)
    {
        const int side = qMin(rect.width(), rect.height());
        if (side <= 0) {
            return;
        }
        const qreal dpr = painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
        QPixmap pixmap = pictura::icon(QStringLiteral("layers.disclosureDown"))
                             .pixmap(QSize(side, side), dpr);
        if (pixmap.isNull()) {
            return;
        }
        if (open) {
            QImage image = pixmap.toImage();
            pixmap = QPixmap::fromImage(image.flipped(Qt::Vertical));
            pixmap.setDevicePixelRatio(dpr);
        }
        painter->drawPixmap(QRect(rect.left() + (rect.width() - side) / 2,
                                  rect.top() + (rect.height() - side) / 2, side, side),
                            pixmap);
    }

    static void paintAsset(QPainter* painter, const QRect& rect, const QString& assetId,
                           const QColor& tint = QColor())
    {
        // Render the SVG at the largest square that fits, at the painter's
        // device pixel ratio, so it stays crisp instead of being scaled from a
        // logical-size pixmap (or stretched into a non-square rect).
        const int side = qMin(rect.width(), rect.height());
        if (side <= 0) {
            return;
        }
        const qreal dpr = painter->device() ? painter->device()->devicePixelRatioF() : 1.0;
        const QPixmap pixmap =
            (tint.isValid() ? pictura::icon(assetId, tint) : pictura::icon(assetId))
                .pixmap(QSize(side, side), dpr);
        if (!pixmap.isNull()) {
            painter->drawPixmap(
                QRect(rect.left() + (rect.width() - side) / 2,
                      rect.top() + (rect.height() - side) / 2, side, side),
                pixmap);
        }
    }

    /// The lower-right kind badge (shape / smart object): a base-filled corner
    /// with the icon rendered at the painter's device pixel ratio, so it stays
    /// crisp on a high-density display.
    static void paintKindBadge(QPainter* painter, const QRect& corner, const QString& assetId,
                               const QColor& base)
    {
        if (corner.isEmpty()) {
            return;
        }
        painter->fillRect(corner, base);
        paintAsset(painter, corner, assetId);
    }

    /// The chain glyph between two thumbnails: the link/unlink icon rotated a
    /// quarter turn so it reads vertically between the side-by-side thumbnails.
    static QPixmap linkPixmap(bool linked, int side)
    {
        const QPixmap base =
            pictura::icon(linked ? QStringLiteral("layers.link2")
                                 : QStringLiteral("layers.unlink2"))
                .pixmap(side, side);
        if (base.isNull()) {
            return {};
        }
        const QPixmap rotated =
            base.transformed(QTransform().rotate(90), Qt::SmoothTransformation);
        if (linked) {
            return rotated;
        }
        QPixmap dimmed(rotated.size());
        dimmed.setDevicePixelRatio(rotated.devicePixelRatio());
        dimmed.fill(Qt::transparent);
        QPainter painter(&dimmed);
        painter.setOpacity(0.5);
        painter.drawPixmap(QPoint(0, 0), rotated);
        painter.end();
        return dimmed;
    }

    int thumbnailSize_ = 24;
};

} // namespace pictura
