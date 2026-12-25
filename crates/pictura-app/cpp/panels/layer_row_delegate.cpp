#include "layer_row_delegate.h"

#include "icons.h"
#include "layers_panel_model.h"

#include <QtGui/QFontMetrics>
#include <QtGui/QKeyEvent>
#include <QtGui/qrgb.h>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QStyleOptionViewItem>
#include <QtWidgets/QTreeView>

namespace pictura {

LayerRowDelegate::LayerRowDelegate(QObject* parent)
    : QStyledItemDelegate(parent)
{
}

bool LayerRowDelegate::isSyntheticRow(const QModelIndex& index)
{
    const QString kind = index.data(KindRole).toString();
    return kind.startsWith(QLatin1String("smart-filter"))
        || kind.startsWith(QLatin1String("layer-effect"));
}

QModelIndex LayerRowDelegate::owningLayer(const QModelIndex& index) const
{
    QModelIndex parent = index.parent();
    while (parent.isValid() && isSyntheticRow(parent)) {
        parent = parent.parent();
    }
    return parent;
}

int LayerRowDelegate::syntheticEyeColumnWidth(int rowHeight) const
{
    return qBound(12, rowHeight, 16) + 2;
}

int LayerRowDelegate::nestedLevel(const QModelIndex& index) const
{
    const QModelIndex layer = owningLayer(index);
    if (!layer.isValid()) {
        return 0;
    }
    return qMax(0, index.data(DepthRole).toInt() - layer.data(DepthRole).toInt() - 1);
}

QRect LayerRowDelegate::nestedEyeColumn(const QRect& itemRect, const QModelIndex& index) const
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

QRect LayerRowDelegate::eyeColumnRect(const QRect& itemRect, const QModelIndex& index) const
{
    if (isSyntheticRow(index)) {
        return nestedEyeColumn(itemRect, index);
    }
    return QRect(itemRect.left(), itemRect.top(), kEyeColumn, itemRect.height());
}

bool LayerRowDelegate::eyeColumnContains(const QRect& itemRect, const QModelIndex& index,
                                         const QPoint& pos) const
{
    return eyeColumnRect(itemRect, index).contains(pos);
}

QRect LayerRowDelegate::eyeRect(const QRect& itemRect, const QModelIndex& index) const
{
    const QRect column = eyeColumnRect(itemRect, index);
    const int width = qBound(12, itemRect.height(), 16);
    return QRect(column.left() + (column.width() - width) / 2, itemRect.top(), width,
                 itemRect.height());
}

QRect LayerRowDelegate::eyeRect(const QRect& itemRect) const
{
    const int width = qBound(12, itemRect.height(), 16);
    return QRect(itemRect.left() + (kEyeColumn - width) / 2, itemRect.top(), width,
                 itemRect.height());
}

QColor LayerRowDelegate::labelGlyphTint(const QColor& label)
{
    if (!label.isValid()) {
        return {};
    }
    // ponytail: fixed 85 qGray split, retune if the label sheet changes.
    return qGray(label.rgb()) >= 85 ? QColor(20, 20, 20) : QColor(240, 240, 240);
}

int LayerRowDelegate::lockBadgeSide() const
{
    const int thumb = qMax(0, thumbnailSize_);
    return qMax(8, qRound(thumb * (2.0 / 3.0) * 0.8));
}

int LayerRowDelegate::fxBadgeSide() const
{
    const int base = qMax(12, thumbSize() > 0 ? thumbSize() : 16);
    return qMax(10, qRound(base * 0.8));
}

int LayerRowDelegate::clipGlyphSide() const
{
    const int base = thumbSize() > 0 ? thumbSize() - 8 : 12;
    return qMax(8, qRound(base * 0.8));
}

QRect LayerRowDelegate::lockRect(const QRect& itemRect) const
{
    const int side = lockBadgeSide();
    return QRect(itemRect.right() - 3 - side,
                 itemRect.top() + (itemRect.height() - side) / 2, side, side);
}

QRect LayerRowDelegate::thumbSlot(const QRect& itemRect, int left) const
{
    const int thumb = qMax(0, thumbnailSize_);
    const int pad = qMin(kThumbVerticalPad, qMax(0, (itemRect.height() - thumb) / 2));
    return QRect(left, itemRect.top() + pad, thumb, qMax(1, itemRect.height() - 2 * pad));
}

QRect LayerRowDelegate::imageThumbBox(const QRect& itemRect, const QModelIndex& index) const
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

int LayerRowDelegate::imageSlotRight(const QRect& itemRect, const QModelIndex& index) const
{
    return imageThumbBox(itemRect, index).right() + 1;
}

bool LayerRowDelegate::showsFx(const QModelIndex& index) const
{
    return !index.data(LayerRowShapeRole).toBool()
        && index.data(HasLayerStyleRole).toBool()
        && !index.data(StyleEffectsRole).toStringList().isEmpty();
}

QRect LayerRowDelegate::fxRect(const QRect& itemRect, const QModelIndex& index) const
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

bool LayerRowDelegate::showsLockBadge(const QModelIndex& index) const
{
    return index.data(LockBadgeRole).toInt() != 0
        && !pictura::icon(QStringLiteral("layers.lockAll"))
                .pixmap(lockBadgeSide(), lockBadgeSide())
                .isNull();
}

bool LayerRowDelegate::hasEffectsToggle(const QModelIndex& index) const
{
    return !isSyntheticRow(index) && index.data(HasLayerStyleRole).toBool()
        && !index.data(StyleEffectsRole).toStringList().isEmpty();
}

bool LayerRowDelegate::hasFiltersToggle(const QModelIndex& index) const
{
    return !isSyntheticRow(index) && index.data(HasSmartFiltersRole).toBool();
}

bool LayerRowDelegate::hasListToggle(const QModelIndex& index) const
{
    return !isSyntheticRow(index)
        && (hasEffectsToggle(index) || hasFiltersToggle(index));
}

int LayerRowDelegate::listToggleAdvance(const QModelIndex& index) const
{
    return hasListToggle(index) ? kChevronWidth + 3 : 0;
}

QRect LayerRowDelegate::listToggleRect(const QRect& itemRect, const QModelIndex& index) const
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

bool LayerRowDelegate::listOpen(const QModelIndex& index)
{
    return index.data(EffectsListOpenRole).toBool()
        || index.data(FiltersListOpenRole).toBool();
}

bool LayerRowDelegate::showsLink(const QModelIndex& index) const
{
    return index.data(LayerRowLinkedRole).toBool();
}

int LayerRowDelegate::linkBadgeSide() const
{
    const int thumb = qMax(0, thumbnailSize_);
    return qMax(12, thumb > 0 ? thumb : 16);
}

int LayerRowDelegate::linkBadgeAdvance(const QModelIndex& index) const
{
    if (!showsLink(index)) {
        return 0;
    }
    const int side = linkBadgeSide();
    return pictura::icon(QStringLiteral("layers.link2")).pixmap(side, side).isNull()
        ? 0
        : side + 3;
}

QRect LayerRowDelegate::linkBadgeRect(const QRect& itemRect, const QModelIndex& index) const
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

int LayerRowDelegate::blendIfAdvance(const QModelIndex& index) const
{
    return index.data(HasBlendIfRole).toBool() ? blendIfChipWidth() + 3 : 0;
}

QRect LayerRowDelegate::blendIfRect(const QRect& itemRect, const QModelIndex& index) const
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

int LayerRowDelegate::contentLeft(const QRect& itemRect, const QModelIndex& index) const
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

QRect LayerRowDelegate::chevronRect(const QRect& itemRect, const QModelIndex& index) const
{
    const int side = qMin(kChevronWidth, itemRect.height());
    int left = contentLeft(itemRect, index);
    if (index.data(ExpandableRole).toBool()) {
        left -= kChevronWidth;
    }
    return QRect(left, itemRect.top() + (itemRect.height() - side) / 2, side, side);
}

QRect LayerRowDelegate::letterboxedThumb(const QRect& box, const QModelIndex& index) const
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

bool LayerRowDelegate::iconOnlyRow(const QModelIndex& index) const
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

bool LayerRowDelegate::squareThumbCard(const QModelIndex& index) const
{
    const QString kind = index.data(KindRole).toString();
    if (kind == QLatin1String("group")) {
        return false;
    }
    if (isSyntheticRow(index) && !index.data(ThumbnailRole).value<QImage>().isNull()) return false;
    return kind == QLatin1String("adjustment") || iconOnlyRow(index);
}

QRect LayerRowDelegate::thumbnailCard(const QRect& box, const QModelIndex& index) const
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

QRect LayerRowDelegate::thumbRect(const QRect& itemRect, const QModelIndex& index) const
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

QRect LayerRowDelegate::kindBadgeRect(const QRect& itemRect, const QModelIndex& index) const
{
    const int thumb = thumbSize();
    if (thumb <= 0) {
        return {};
    }
    const int side = qMax(8, thumb / 2);
    const QRect box = imageThumbBox(itemRect, index);
    return QRect(box.right() - side + 3, box.bottom() - side + 3, side, side);
}

int LayerRowDelegate::badgesRight(const QRect& itemRect, const QModelIndex& index) const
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

QRect LayerRowDelegate::linkGlyphRect(const QRect& itemRect, const QModelIndex& index) const
{
    const int thumb = thumbSize();
    if (thumb <= 0 || index.data(MaskThumbnailRole).value<QImage>().isNull()) {
        return {};
    }
    const int side = linkSide(thumb);
    const int left = imageSlotRight(itemRect, index) + kThumbLinkGap;
    return QRect(left, itemRect.top() + (itemRect.height() - side) / 2, side, side);
}

QRect LayerRowDelegate::maskThumbRect(const QRect& itemRect, const QModelIndex& index) const
{
    const int thumb = thumbSize();
    if (isSyntheticRow(index)) return thumb > 0 ? thumbRect(itemRect, index) : QRect();
    if (thumb <= 0 || index.data(MaskThumbnailRole).value<QImage>().isNull()) return {};
    const int side = linkSide(thumb);
    const int left = imageSlotRight(itemRect, index) + kThumbLinkGap + side + kThumbLinkGap;
    return letterboxedThumb(thumbSlot(itemRect, left), index);
}

int LayerRowDelegate::maskSlotRight(const QRect& itemRect, const QModelIndex& index) const
{
    const int thumb = thumbSize();
    if (thumb <= 0 || index.data(MaskThumbnailRole).value<QImage>().isNull()) {
        return imageSlotRight(itemRect, index);
    }
    return imageSlotRight(itemRect, index) + kThumbLinkGap + linkSide(thumb) + kThumbLinkGap
        + thumb;
}

QRect LayerRowDelegate::vectorLinkGlyphRect(const QRect& itemRect, const QModelIndex& index) const
{
    const int thumb = thumbSize();
    if (thumb <= 0 || index.data(VectorMaskThumbnailRole).value<QImage>().isNull()) {
        return {};
    }
    const int side = linkSide(thumb);
    const int left = maskSlotRight(itemRect, index) + kThumbLinkGap;
    return QRect(left, itemRect.top() + (itemRect.height() - side) / 2, side, side);
}

QRect LayerRowDelegate::vectorMaskThumbRect(const QRect& itemRect, const QModelIndex& index) const
{
    const int thumb = thumbSize();
    if (thumb <= 0 || index.data(VectorMaskThumbnailRole).value<QImage>().isNull()) {
        return {};
    }
    const int side = linkSide(thumb);
    const int left = maskSlotRight(itemRect, index) + kThumbLinkGap + side + kThumbLinkGap;
    return letterboxedThumb(thumbSlot(itemRect, left), index);
}

int LayerRowDelegate::thumbsRight(const QRect& itemRect, const QModelIndex& index) const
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

QRect LayerRowDelegate::nameRect(const QRect& itemRect, const QModelIndex& index,
                                 const QFont& baseFont,
                                 QString* drawnText) const
{
    const QRect band = nameBandRect(itemRect, index);
    const QFontMetrics metrics(nameFont(baseFont, index));
    const QString elided = metrics.elidedText(index.data(Qt::DisplayRole).toString(),
                                              Qt::ElideMiddle, band.width());
    if (drawnText) *drawnText = elided;
    const int width = qBound(1, metrics.horizontalAdvance(elided), band.width());
    return QRect(band.left(), band.top(), width, band.height());
}

QFont LayerRowDelegate::nameFont(const QFont& base, const QModelIndex& index) const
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

QSize LayerRowDelegate::sizeHint(const QStyleOptionViewItem& option, const QModelIndex& index) const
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

bool LayerRowDelegate::eventFilter(QObject* object, QEvent* event)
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

QRect LayerRowDelegate::nameBandRect(const QRect& itemRect, const QModelIndex& index) const
{
    const int gap = isSyntheticRow(index) ? kNameGap / 2 : kNameGap;
    int x = thumbsRight(itemRect, index) + gap;
    int right = itemRect.right() - 3;
    const int badge = fxBadgeSide();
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
    const int nameLeft = x + (index.data(ClippingRole).toBool() ? 12 : 0);
    const int available = qMax(1, right - 4 - nameLeft);
    return QRect(nameLeft, itemRect.top(), available, itemRect.height());
}

QWidget* LayerRowDelegate::createEditor(QWidget* parent, const QStyleOptionViewItem& option,
                                        const QModelIndex& index) const
{
    Q_UNUSED(index);
    auto* editor = new QLineEdit(parent);
    editor->setFont(option.font);
    return editor;
}

void LayerRowDelegate::updateEditorGeometry(QWidget* editor, const QStyleOptionViewItem& option,
                                            const QModelIndex& index) const
{
    if (!editor) {
        return;
    }
    const QRect name = nameRect(option.rect, index, option.font);
    const int width = qMin(nameBandRect(option.rect, index).width(), name.width() + kNameGap);
    editor->setGeometry(name.left(), name.top(), width, name.height());
}

} // namespace pictura
