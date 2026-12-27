#include "accessibility.h"
#include "layer_row_delegate.h"

#include "icons.h"
#include "layer_label_color.h"
#include "layers_panel_model.h"
#include "theme.h"

#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QTransform>
#include <QtWidgets/QStyleOptionViewItem>
#include <QtWidgets/QTreeView>

namespace pictura {

bool LayerRowDelegate::singularActive(bool selected, const QWidget* widget, const QModelIndex& index)
{
    if (!selected) {
        return false;
    }
    const auto* treeView = qobject_cast<const QTreeView*>(widget);
    return treeView && treeView->selectionModel()
        && treeView->selectionModel()->selectedRows(0).size() == 1;
}

void LayerRowDelegate::paintBrackets(QPainter* painter, const QRect& r)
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

void LayerRowDelegate::paintDisabledCross(QPainter* painter, const QRect& thumb, int side)
{
    painter->save();
    painter->setPen(QPen(QColor(0xE0, 0x20, 0x20), qMax(1, side / 10)));
    const QRect cross = thumb.adjusted(2, 2, -2, -2);
    painter->drawLine(cross.topLeft(), cross.bottomRight());
    painter->drawLine(cross.topRight(), cross.bottomLeft());
    painter->restore();
}

const QPixmap& LayerRowDelegate::checkerTile()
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

bool LayerRowDelegate::continuesBlock(const QModelIndex& index, const QWidget* widget) const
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

void LayerRowDelegate::paintListToggle(QPainter* painter, const QRect& rect, bool open)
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

void LayerRowDelegate::paintAsset(QPainter* painter, const QRect& rect, const QString& assetId,
                                  const QColor& tint)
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

void LayerRowDelegate::paintKindBadge(QPainter* painter, const QRect& corner, const QString& assetId,
                                      const QColor& base)
{
    if (corner.isEmpty()) {
        return;
    }
    painter->fillRect(corner, base);
    paintAsset(painter, corner, assetId);
}

QPixmap LayerRowDelegate::linkPixmap(bool linked, int side)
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

void LayerRowDelegate::paint(QPainter* painter, const QStyleOptionViewItem& option,
                             const QModelIndex& index) const
{
    // Paint the surfaces ourselves rather than through the style: the list
    // is a flat base and every row sits one shade step lighter, so the rows
    // read as a distinct surface. A selected row takes the neutral
    // list-selection grey (the same value the stylesheet uses) instead of
    // the palette's blue Highlight, and the eye gutter is refilled with the
    // row surface so it matches an unselected row.
    const QRect rect = option.rect;
    const int height = qMax(1, rect.height());
    const bool selected = option.state & QStyle::State_Selected;
    // The item surface matches the widget surface; the gutter and a selected
    // row step off it so the row still reads. Never the palette blue.
    const QColor rowSurface = Theme::contrastShade(option.palette.color(QPalette::Window), 1);
    const bool quickMask=parent()->property("quickMaskActivePath").toString()==index.data(PathRole).toString()
        && !index.data(PathRole).toString().isEmpty();
    const bool classic = Theme::isClassicFamily(Theme::currentFamily());
    const QColor selectionSurface = quickMask?Theme::tokenColor(QStringLiteral("quick-mask-active"))
        : classic ? Theme::contrastShade(option.palette.color(QPalette::Window), 3)
                  : Theme::tokenColor(QStringLiteral("layer-selected"));
    const QColor selectedText = quickMask || classic
        ? option.palette.color(QPalette::HighlightedText)
        : Theme::tokenColor(QStringLiteral("content-layer-selected"));
    const QColor gutterSurface = selected
        ? selectionSurface
        : Theme::contrastShade(option.palette.color(QPalette::Window), 2);
    painter->fillRect(rect, selected ? selectionSurface : rowSurface);
    // The Effects bar and effect rows drag (#692), so they light up under
    // the pointer; the gutter below repaints over the eye column.
    const QString rowKind = index.data(KindRole).toString();
    if (!selected && option.state.testFlag(QStyle::State_MouseOver)
        && (rowKind == QLatin1String("layer-effects") || rowKind == QLatin1String("layer-effect"))) {
        painter->fillRect(rect, Theme::contrastShade(option.palette.color(QPalette::Window), 2));
    }
    const QRect eye = eyeRect(rect, index);
    // The visibility gutter never takes the selection highlight.
    painter->fillRect(QRect(rect.left(), rect.top(), kEyeColumn, height), gutterSurface);
    // A non-None color label fills the whole visibility column behind the
    // eye glyph. Paint it before the bottom rule so the rule stays visible.
    const QColor label = layerLabelColor(index.data(ColorRole).toInt());
    if (label.isValid()) {
        const QRect gutter(rect.left(), rect.top(), kEyeColumn, height);
        painter->fillRect(gutter, label);
        if (accessibility::colourBlindSafe()) {
            constexpr Qt::BrushStyle patterns[] = {
                Qt::HorPattern, Qt::VerPattern, Qt::CrossPattern, Qt::BDiagPattern,
                Qt::FDiagPattern, Qt::DiagCrossPattern, Qt::Dense5Pattern,
            };
            const int id = qBound(1, index.data(ColorRole).toInt(), 7);
            painter->fillRect(gutter, QBrush(labelGlyphTint(label), patterns[id - 1]));
        }
    }
    // A 1 px bottom rule closes a block; an open list's rows continue it.
    if (!continuesBlock(index, option.widget)) {
        painter->fillRect(QRect(rect.left(), rect.bottom(), rect.width(), 1),
                          option.palette.color(QPalette::Base).darker(115));
    }

    painter->save();
    const QPalette& palette = option.palette;
    // Eye icon, anchored at the panel's left edge for every depth.
    const QColor glyphTint = labelGlyphTint(label);
    if (index.data(VisibleRole).toBool()) {
        paintAsset(painter, eye, QStringLiteral("layers.eyeOn"), glyphTint);
    } else {
        painter->save();
        painter->setOpacity(0.5);
        paintAsset(painter, eye, QStringLiteral("layers.eyeOff"), glyphTint);
        painter->restore();
    }
    // 1 px darker-grey separator at the gutter's right edge, between the
    // eye and the row content. It runs through the layer + list block.
    const QColor separator = palette.color(QPalette::Base).darker(115);
    painter->fillRect(QRect(rect.left() + kEyeColumn - 1, rect.top(), 1, height), separator);

    if (isSyntheticRow(index)) {
        const QRect thumbnail = thumbRect(rect, index);
        if (!thumbnail.isEmpty()) {
            painter->drawTiledPixmap(thumbnail, checkerTile());
            painter->drawImage(thumbnail, index.data(ThumbnailRole).value<QImage>());
            painter->setPen(QPen(Qt::black, 1));
            painter->setBrush(Qt::NoBrush);
            painter->drawRect(thumbnail.adjusted(0, 0, -1, -1));
            if (index.data(MaskDisabledRole).toBool()) {
                paintDisabledCross(painter, thumbnail, qMin(thumbnail.width(), thumbnail.height()));
            }
            if (index.data(ActiveThumbRole).toInt() & ActiveThumbMask)
                paintBrackets(painter, thumbnail.adjusted(-1, -1, 1, 1));
        }
        QString nameText;
        const QRect nr = nameRect(rect, index, option.font, &nameText);
        painter->setFont(nameFont(option.font, index));
        painter->setPen(selected ? selectedText
                                 : palette.color(QPalette::Text));
        painter->drawText(nr, Qt::AlignVCenter | Qt::AlignLeft, nameText);
        painter->restore();
        return;
    }

    // Content (disclosure, clipping glyph, thumbnail, name) starts after the
    // gutter; the chevron slot is reserved only for expandable rows.
    const int thumb = qMax(0, thumbnailSize_);
    int x = contentLeft(rect, index);
    QRect thumbBox;
    if (index.data(ExpandableRole).toBool()) {
        const auto* treeView = qobject_cast<const QTreeView*>(option.widget);
        const bool expanded = treeView && treeView->isExpanded(index);
        paintAsset(painter, chevronRect(rect, index),
                   expanded ? QStringLiteral("layers.disclosureDown")
                            : QStringLiteral("layers.disclosureRight"));
    }
    if (index.data(ClippingRole).toBool()) {
        const int side = clipGlyphSide();
        const QPixmap clip =
            pictura::icon(QStringLiteral("layers.clipMask")).pixmap(side, side);
        if (!clip.isNull()) {
            painter->drawPixmap(
                QRect(x, rect.top() + (height - side) / 2, side, side), clip);
            x += side + kClipGap;
        }
    }
    if (thumb > 0) {
        const QRect box = thumbSlot(rect, x);
        const QRect shaped = thumbnailCard(box, index);
        thumbBox = shaped;
        if (index.data(KindRole).toString() == QLatin1String("group")) {
            // The folder glyph is about three quarters of the row thumbnail,
            // centred in its slot, so a folder reads close to a layer
            // thumbnail in size.
            const int gs = groupIconSide();
            const QPixmap glyph =
                pictura::icon(QStringLiteral("layers.group")).pixmap(gs, gs);
            if (!glyph.isNull()) {
                painter->drawPixmap(QRect(box.left() + (box.width() - gs) / 2,
                                          box.top() + (box.height() - gs) / 2, gs, gs),
                                    glyph);
            }
        } else if (index.data(KindRole).toString().startsWith(QLatin1String("smart-filter"))
                   || index.data(KindRole).toString().startsWith(QLatin1String("layer-effect"))) {
            // The Smart Filters and layer-effects group/rows show the fx
            // badge instead of a checkerboard (they have no raster pixels).
            const QPixmap glyph =
                pictura::icon(QStringLiteral("layers.fx")).pixmap(thumb, thumb);
            if (!glyph.isNull()) {
                painter->drawPixmap(shaped, glyph);
            }
        } else if (index.data(KindRole).toString() == QLatin1String("type")) {
            // CS6 shows a type layer as a T on white, not its pixels; the
            // stroke is `layers.kindType`'s glyph, dark for the white card.
            painter->fillRect(shaped, Qt::white);
            const QRectF t = QRectF(shaped).adjusted(thumb / 4.0, thumb / 4.0, -thumb / 4.0,
                                                    -thumb / 4.0);
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(QPen(QColor(0x20, 0x20, 0x20), qMax(1.5, thumb / 12.0)));
            painter->drawLine(t.topLeft(), t.topRight());
            // A warped layer's T stands on a bent baseline, as CS6 marks
            // Warp Text.
            const bool warped = index.data(LayerRowWarpedRole).toBool();
            const double foot = warped ? t.top() + t.height() * 0.6 : t.bottom();
            painter->drawLine(QPointF(t.center().x(), t.top()),
                              QPointF(t.center().x(), foot));
            if (warped) {
                QPainterPath arc(t.bottomLeft());
                arc.quadTo(QPointF(t.center().x(), t.top() + t.height() * 0.55),
                           t.bottomRight());
                painter->setBrush(Qt::NoBrush);
                painter->drawPath(arc);
            }
            painter->restore();
        } else if (index.data(HasAdjustmentRole).toBool()
                   && !index.data(AdjustmentKindRole).toString().isEmpty()
                   && index.data(ThumbnailRole).value<QImage>().isNull()) {
            // CS6 shows an adjustment layer as its type icon on a neutral
            // card, not a checkerboard with no pixels under it. A fill row
            // carries a content preview in ThumbnailRole, so it falls
            // through to the checkerboard+image branch below.
            painter->fillRect(shaped, palette.color(QPalette::Base));
            const QString kind = index.data(AdjustmentKindRole).toString();
            const QPixmap glyph =
                pictura::icon(QStringLiteral("adjustments.") + kind).pixmap(thumb, thumb);
            if (!glyph.isNull()) {
                painter->drawPixmap(shaped, glyph);
            }
        } else {
            painter->drawTiledPixmap(shaped, checkerTile());
            const QImage image = index.data(ThumbnailRole).value<QImage>();
            if (!image.isNull()) {
                painter->drawImage(shaped, image);
            }
        }
        // 1 px black outline around a raster image thumbnail card. An
        // icon-only row (a type card, an adjustment-kind icon, a
        // content-less synthetic row, or a group's folder glyph) has no
        // raster image to frame.
        if (!iconOnlyRow(index)) {
            painter->setPen(QPen(Qt::black, 1));
            painter->setBrush(Qt::NoBrush);
            painter->drawRect(shaped.adjusted(0, 0, -1, -1));
        }
        // A shape layer's vector badge sits on the thumbnail's bottom-right
        // corner, as CS6 marks a shape layer.
        if (index.data(LayerRowShapeRole).toBool()) {
            paintKindBadge(painter, kindBadgeRect(rect, index),
                           QStringLiteral("layers.kindShape"), palette.color(QPalette::Base));
        }
        // A smart-object layer shows the CS6 page badge at the same
        // lower-right corner (embedded or placed).
        if (index.data(SmartObjectRole).toBool()) {
            paintKindBadge(painter, kindBadgeRect(rect, index),
                           QStringLiteral("layers.kindSmartObject"),
                           palette.color(QPalette::Base));
        }
        // A type layer whose font is not installed carries a warning
        // triangle on the card's top-right corner, as CS6 flags it.
        if (index.data(LayerRowMissingFontRole).toBool()) {
            const double side = qMax(8, thumb / 2);
            const QRectF corner(box.right() - side + 2, box.top() - 1, side, side);
            QPainterPath triangle(QPointF(corner.center().x(), corner.top()));
            triangle.lineTo(corner.bottomRight());
            triangle.lineTo(corner.bottomLeft());
            triangle.closeSubpath();
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing, true);
            painter->setPen(QPen(QColor(0x20, 0x20, 0x20), 1));
            painter->setBrush(QColor(0xf5, 0xc5, 0x18));
            painter->drawPath(triangle);
            const double x = corner.center().x();
            painter->setPen(QPen(QColor(0x20, 0x20, 0x20), qMax(1.0, side / 8.0)));
            painter->drawLine(QPointF(x, corner.top() + side * 0.35),
                              QPointF(x, corner.top() + side * 0.65));
            painter->drawPoint(QPointF(x, corner.top() + side * 0.8));
            painter->restore();
        }
    }
    // Thumbnails run left-to-right from the image thumb: [image][chain][mask]
    // [chain][vector]. The chain glyph is always drawn (link-2 when the mask
    // is linked to the layer, unlink-2 otherwise).
    const QImage mask = index.data(MaskThumbnailRole).value<QImage>();
    const QRect imageRect = thumbBox;
    QRect maskRect;
    QRect vectorRect;
    if (thumb > 0 && !mask.isNull()) {
        const int side = linkSide(thumb) + 2;
        const QPixmap linkPix = linkPixmap(index.data(MaskLinkedRole).toBool(), side);
        const QRect link = linkGlyphRect(rect, index);
        if (!linkPix.isNull()) {
            painter->drawPixmap(QRect(link.center().x() - side / 2,
                                      link.center().y() - side / 2, side, side),
                                linkPix);
        }
        maskRect = maskThumbRect(rect, index);
        // Both grids represent the document; fitting the rounded preview
        // again can leave an uncovered edge in a taller row slot.
        painter->drawImage(maskRect, mask);
        painter->save();
        painter->setBrush(Qt::NoBrush);
        painter->setPen(QPen(Qt::black, 1));
        painter->drawRect(maskRect.adjusted(0, 0, -1, -1));
        painter->restore();
        if (index.data(MaskDisabledRole).toBool()) {
            paintDisabledCross(painter, maskRect, thumb);
        }
    }
    const QImage vectorMask = index.data(VectorMaskThumbnailRole).value<QImage>();
    if (thumb > 0 && !vectorMask.isNull()) {
        const int side = linkSide(thumb) + 2;
        const QPixmap linkPix = linkPixmap(index.data(VectorMaskLinkedRole).toBool(), side);
        const QRect link = vectorLinkGlyphRect(rect, index);
        if (!linkPix.isNull()) {
            painter->drawPixmap(QRect(link.center().x() - side / 2,
                                      link.center().y() - side / 2, side, side),
                                linkPix);
        }
        vectorRect = vectorMaskThumbRect(rect, index);
        painter->drawImage(vectorRect, vectorMask);
        if (index.data(VectorMaskDisabledRole).toBool()) {
            paintDisabledCross(painter, vectorRect, thumb);
        }
    }

    // Right-aligned badges: the (shrunken) lock badge at the far edge, then
    // fx. A null icon is omitted.
    int right = rect.right() - 3;
    const QIcon fxIcon = pictura::icon(QStringLiteral("layers.fx"));
    if (index.data(LockBadgeRole).toInt() != 0) {
        const int lockSide = lockBadgeSide();
        const QPixmap lockPix =
            pictura::icon(QStringLiteral("layers.lockAll")).pixmap(lockSide, lockSide);
        if (!lockPix.isNull()) {
            painter->drawPixmap(
                QRect(right - lockSide, rect.top() + (height - lockSide) / 2, lockSide,
                      lockSide),
                lockPix);
            right -= lockSide + 3;
        }
    }
    const QRect listToggle = listToggleRect(rect, index);
    if (!listToggle.isEmpty()) {
        paintListToggle(painter, listToggle, listOpen(index));
        right -= kChevronWidth + 3;
    }
    const int badge = fxBadgeSide();
    if (showsFx(index) && !fxIcon.isNull()) {
        const QPixmap badgePix = fxIcon.pixmap(badge, badge);
        if (!badgePix.isNull()) {
            painter->drawPixmap(
                QRect(right - badge, rect.top() + (height - badge) / 2, badge, badge),
                badgePix);
            right -= badge + 3;
        }
    }
    // A link-set member shows the chain glyph left of the fx badge, as CS6
    // marks a linked layer.
    if (linkBadgeAdvance(index) != 0) {
        const int linkSide = linkBadgeSide();
        const QPixmap linkPix =
            pictura::icon(QStringLiteral("layers.link2")).pixmap(linkSide, linkSide);
        if (!linkPix.isNull()) {
            painter->drawPixmap(
                QRect(right - linkSide, rect.top() + (height - linkSide) / 2, linkSide,
                      linkSide),
                linkPix);
            right -= linkSide + 3;
        }
    }
    if (index.data(HasBlendIfRole).toBool()) {
        const QRect badge = blendIfRect(rect, index);
        const QColor color = selected ? selectedText
                                      : palette.color(QPalette::Text);
        painter->drawPixmap(badge, pictura::icon(QStringLiteral("layers.blend-if"), color)
                                       .pixmap(badge.size()));
        right -= blendIfChipWidth() + 3;
    }

    // Name, after the thumbnail block, drawn at the rendered label width.
    QString nameText;
    const QRect name = nameRect(rect, index, option.font, &nameText);
    painter->setFont(nameFont(option.font, index));
    painter->setPen(selected ? selectedText
                             : palette.color(QPalette::Text));
    painter->drawText(name, Qt::AlignVCenter | Qt::AlignLeft, nameText);

    // White 1 px corner brackets one pixel outside each selected mask or
    // content thumbnail; never around a group's icon.
    const int active = index.data(ActiveThumbRole).toInt();
    const bool masked = (active & ActiveThumbMask) != 0 && !maskRect.isEmpty();
    const bool vectored = (active & ActiveThumbVector) != 0 && !vectorRect.isEmpty();
    if (thumb > 0 && singularActive(selected, option.widget, index)) {
        if (masked) paintBrackets(painter, maskRect.adjusted(-1, -1, 1, 1));
        if (vectored) paintBrackets(painter, vectorRect.adjusted(-1, -1, 1, 1));
        if ((active & ActiveThumbContent) != 0
            && index.data(KindRole).toString() != QLatin1String("group"))
            paintBrackets(painter, imageRect.adjusted(-1, -1, 1, 1));
    }
    painter->restore();
}

} // namespace pictura
