// The Layers panel's synthetic layer-effects rows (#960): an "Effects" group
// and one row per effect instance under each styled layer.

#include "layers_panel.h"

#include "api/layers_api.h"
#include "api/layers_bridge.h"
#include "layer_style_dialog.h"
#include "layers_panel_model.h"

#include <QtCore/QSet>
#include <QtCore/QStringList>
#include <QtCore/QTimer>
#include <QtGui/QCursor>
#include <QtGui/QDrag>
#include <QtGui/QFontMetrics>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtCore/QVector>
#include <QtWidgets/QLabel>

#include <memory>

namespace pictura {

QPixmap effectDragBanner(const QString& text, const QFont& font, const QPalette& palette,
                         qreal devicePixelRatio)
{
    const QFontMetrics metrics(font);
    const QSize size(metrics.horizontalAdvance(text) + 16, metrics.height() + 8);
    const qreal ratio = qMax<qreal>(1.0, devicePixelRatio);
    QPixmap banner(size * ratio);
    banner.setDevicePixelRatio(ratio);
    banner.fill(Qt::transparent);
    QPainter painter(&banner);
    painter.setRenderHint(QPainter::Antialiasing);
    QPainterPath shape;
    shape.addRoundedRect(QRectF(0.5, 0.5, size.width() - 1, size.height() - 1), 3, 3);
    painter.fillPath(shape, Theme::contrastShade(palette.color(QPalette::Window), 4));
    painter.setPen(palette.color(QPalette::Mid));
    painter.drawPath(shape);
    painter.setFont(font);
    painter.setPen(palette.color(QPalette::Text));
    painter.drawText(QRect(QPoint(0, 0), size), Qt::AlignCenter, text);
    return banner;
}

std::unique_ptr<QWidget> showEffectDragBanner(const QDrag* drag, const QWidget* source,
                                              const QString& start, const QString& move,
                                              const QString& copy)
{
    // Never a QDrag::setDragCursor pixmap: a cursor larger than the hardware
    // cursor (64 px on some GPUs) forces X.Org onto its software cursor, the
    // suspected cause of an X server crash in its cursor update (#692).
    auto window = std::make_unique<QLabel>(
        nullptr, Qt::ToolTip | Qt::FramelessWindowHint | Qt::WindowTransparentForInput
                     | Qt::WindowDoesNotAcceptFocus | Qt::NoDropShadowWindowHint);
    QLabel* label = window.get();
    label->setObjectName(QStringLiteral("effectDragBanner"));
    label->setAttribute(Qt::WA_TranslucentBackground);
    label->setAttribute(Qt::WA_ShowWithoutActivating);
    label->setAttribute(Qt::WA_TransparentForMouseEvents);
    label->setStyleSheet(QStringLiteral("background: transparent; border: none; padding: 0;"));
    const auto setText = [label, font = source->font(), palette = source->palette(),
                          ratio = source->devicePixelRatioF()](const QString& text) {
        label->setAccessibleName(text);
        label->setPixmap(effectDragBanner(text, font, palette, ratio));
        label->adjustSize();
    };
    const auto follow = [label] { label->move(QCursor::pos() + QPoint(14, 14)); };
    setText(start);
    follow();
    QObject::connect(drag, &QDrag::actionChanged, label,
                     [setText, start, move, copy](Qt::DropAction action) {
                         setText(action == Qt::CopyAction   ? copy
                                 : action == Qt::MoveAction ? move
                                                            : start);
                     });
    // The drag's own event loop swallows mouse moves, so poll the pointer.
    auto* timer = new QTimer(label);
    timer->setTimerType(Qt::PreciseTimer);
    QObject::connect(timer, &QTimer::timeout, label, follow);
    timer->start(16);
    label->show();
    return window;
}

QVector<LayerRowNode> LayersPanel::appendEffectRows(const layers_api::Snapshot& snap,
                                                    QStringList& autoExpand, bool newDocument)
{
    QVector<LayerRowNode> synthetic;
    QSet<QString> styledNow;
    for (const layers_api::LayerRow& source : snap.rows) {
        if (!source.hasStyle || source.styleEffects.isEmpty()) {
            continue;
        }
        const bool firstSeen = !styledPathsSeen_.contains(source.path);
        styledNow.insert(source.path);
        if (firstSeen && expandNewEffects_ && !newDocument) {
            listsExpanded_.insert(source.path);
            autoExpand.push_back(source.path);
        }
        if (!listsExpanded_.contains(source.path)) {
            continue;
        }
        LayerRowNode group;
        group.path = source.path + QStringLiteral("/@fx");
        group.depth = source.depth + 1;
        group.name = QStringLiteral("Effects");
        group.kind = QStringLiteral("layer-effects");
        group.visible = source.styleVisible;
        group.expandable = false;
        group.childCount = source.styleEffects.size();
        group.synthetic = true;
        synthetic.push_back(std::move(group));
        for (const QString& key : source.styleEffects) {
            LayerRowNode child;
            child.path = source.path + QStringLiteral("/@fx/") + key;
            child.depth = source.depth + 2;
            child.kind = QStringLiteral("layer-effect");
            const bool numbered = source.styleEffects.contains(key + QStringLiteral("#1"));
            child.name = LayerStyleDialog::effectInstanceTitle(key, numbered);
            child.visible = source.styleEffectsOn.contains(key);
            child.synthetic = true;
            synthetic.push_back(std::move(child));
        }
    }
    styledPathsSeen_ = styledNow;
    return synthetic;
}

void LayersPanel::toggleLists(const QString& path)
{
    if (path.isEmpty()) {
        return;
    }
    const bool open = !listsExpanded_.contains(path);
    if (open) {
        listsExpanded_.insert(path);
    } else {
        listsExpanded_.remove(path);
    }
    refresh();
    if (open) {
        const QModelIndex layer = proxyIndexForPath(path);
        if (layer.isValid()) {
            tree_->expand(layer);
        }
        for (const QString& groupPath :
             {path + QStringLiteral("/@fx"), path + QStringLiteral("/@sf")}) {
            const QModelIndex group = proxyIndexForPath(groupPath);
            if (group.isValid()) {
                tree_->expand(group);
            }
        }
    }
}

bool LayersPanel::canDropEffect(const QString& dragged, const QString& target, bool copy) const
{
    return view_
        && layer_effects_can_drop(*view_, owningLayerPath(dragged), draggedEffectKey(dragged),
                                  target, copy);
}

bool LayersPanel::dropEffect(const QString& dragged, const QString& target, bool copy)
{
    if (!view_
        || !layer_effects_drop(*view_, owningLayerPath(dragged), draggedEffectKey(dragged), target,
                               copy)) {
        return false;
    }
    // Rebuilt after the view finishes the drop.
    QTimer::singleShot(0, this, [this] { refresh(); });
    return true;
}

} // namespace pictura
