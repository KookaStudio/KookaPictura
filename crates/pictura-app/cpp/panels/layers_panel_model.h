#pragma once

#include "layer_drag_mime.h"
#include "layers_panel.h"

#include "layers_row_actions.h"

#include "blend_modes.h"

#include "icons.h"
#include "theme.h"

#include "api/view_bridge.h"

#include "api/layers_api.h"

#include <QtCore/QAbstractItemModel>
#include <QtCore/QHash>
#include <QtCore/QJsonObject>
#include <QtCore/QModelIndex>
#include <QtCore/QRect>
#include <QtCore/QSize>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtCore/QVariant>
#include <QtCore/QVector>
#include <QtGui/QColor>
#include <QtGui/QCursor>
#include <QtGui/QFont>
#include <QtGui/QIcon>
#include <QtGui/QImage>
#include <QtGui/QKeyEvent>
#include <QtGui/QPainter>
#include <QtGui/QPalette>
#include <QtGui/QPen>
#include <QtGui/QPixmap>
#include <QtGui/QRegion>
#include <QtWidgets/QApplication>
#include <QtWidgets/QStyle>
#include <QtCore/QItemSelectionModel>
#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace pictura {

// One bridge row, as read by refresh(). The model owns a tree of these.
struct LayerRowNode {
    QString path;
    int depth = 0;
    QString name;
    QString kind;
    bool visible = true;
    QString blend;
    int opacity = 255;
    int fill = 255;
    int lockBits = 0;
    int color = 0;
    bool clipping = false;
    bool hasMask = false;
    bool maskLinked = false;
    bool maskDisabled = false;
    /// The raster mask is the view's mask edit target (the active thumbnail).
    bool maskTarget = false;
    bool hasVectorMask = false;
    bool vectorMaskLinked = false;
    bool vectorMaskDisabled = false;
    bool hasAdjustment = false;
    QString adjustmentKind;
    bool expandable = false;
    int childCount = 0;
    bool linked = false;
    bool placed = false;
    bool shape = false;
    bool warped = false;
    bool missingFont = false;
    bool smartObject = false;
    bool hasStyle = false;
    QStringList styleEffects;
    bool hasBlendIf = false;
    /// The layer's effects list is open; the layer row draws its right-edge
    /// toggle and the synthetic Effects group is included in the tree.
    bool effectsListOpen = false;
    /// The layer carries smart filters; the layer row draws the right-edge
    /// filter-list toggle.
    bool hasSmartFilters = false;
    /// The layer's smart-filters list is open; the synthetic Smart Filters group
    /// is included in the tree.
    bool filtersListOpen = false;
    QImage thumbnail;
    QImage maskThumbnail;
    QImage vectorMaskThumbnail;
    int documentWidth = 0;
    int documentHeight = 0;
    /// A display-only row (the Smart Filters group and its children) with no
    /// real layer behind its path: not editable, draggable, or a drop target.
    bool synthetic = false;
    /// Panel-local thumbnail selection bits (ActiveThumbBit): one companion,
    /// content or raster mask, plus an optional vector mask.
    int activeThumb = 0;
};

QString layerTooltip(const LayerRowNode& layer);

// How close (px) to the line between two rows an Alt-click must land to clip
// or release the upper layer.
constexpr int kClipLineGrab = 4;

// Panel Options thumbnail sizes by enum order (None/Small/Medium/Large).
constexpr std::array<int, 4> kThumbSizePx{0, 16, 24, 32};

// Layer tree row roles (see `openspec/specs/ui/layers-panel/spec.md`). ClipBaseRole
// is panel-local: a row whose sibling displayed immediately above it is clipped
// underlines its name as the clipping base.
enum LayerRole {
    PathRole = Qt::UserRole + 1,
    DepthRole,
    KindRole,
    VisibleRole,
    BlendRole,
    OpacityRole,
    FillRole,
    LockRole,
    ColorRole,
    ClippingRole,
    ClipBaseRole,
    HasMaskRole,
    HasAdjustmentRole,
    AdjustmentKindRole,
    ExpandableRole,
    ChildCountRole,
    ThumbnailRole,
    MaskThumbnailRole,
    LayerRowLinkedRole,
    LayerRowPlacedRole,
    DocumentWidthRole,
    DocumentHeightRole,
    LayerRowShapeRole,
    LayerRowWarpedRole,
    LayerRowMissingFontRole,
    SyntheticRole,
    MaskDisabledRole,
    MaskLinkedRole,
    MaskTargetRole,
    SmartObjectRole,
    HasVectorMaskRole,
    VectorMaskThumbnailRole,
    VectorMaskLinkedRole,
    VectorMaskDisabledRole,
    HasLayerStyleRole,
    StyleEffectsRole,
    HasBlendIfRole,
    EffectsListOpenRole,
    HasSmartFiltersRole,
    FiltersListOpenRole,
    ActiveThumbRole,
    // The row's padlock: its lock bits less the Transparency and Image locks
    // a type or shape layer is forced to carry, which CS6 shows only in the
    // Lock strip (LockRole), never as a row badge.
    LockBadgeRole,
};

// ActiveThumbRole bits: the content or raster-mask companion, plus an optional
// vector mask. The panel never stores both companions at once.
enum ActiveThumbBit : int {
    ActiveThumbContent = 1,
    ActiveThumbMask = 2,
    ActiveThumbVector = 4,
};

struct Node {
    LayerRowNode row;
    bool clipBase = false;
    Node* parent = nullptr;
    int rowInParent = 0;
    std::vector<std::unique_ptr<Node>> children;
};

class LayerRowModel : public QAbstractItemModel {
public:
    explicit LayerRowModel(QObject* parent = nullptr)
        : QAbstractItemModel(parent)
        , root_(std::make_unique<Node>())
    {
    }

    void setView(PictureView* view) { view_ = view; }
    void setActionRecorder(std::function<void(const char*, const QJsonObject&)> recorder)
    {
        actionRecorder_ = std::move(recorder);
    }

    void setRows(QVector<LayerRowNode> rows)
    {
        beginResetModel();
        root_ = std::make_unique<Node>();
        byPath_.clear();

        // Two-pass: materialize every node first, then attach by parent path.
        // A forward reference (child before parent) or a partial list therefore
        // cannot silently drop the row to `root_` mid-build, and well-formed
        // pre-order input still attaches in encounter order.
        std::vector<std::unique_ptr<Node>> nodes;
        nodes.reserve(static_cast<size_t>(rows.size()));
        for (LayerRowNode& row : rows) {
            auto node = std::make_unique<Node>();
            node->row = std::move(row);
            byPath_.insert(node->row.path, node.get());
            nodes.push_back(std::move(node));
        }
        for (auto& node : nodes) {
            const int slash = node->row.path.lastIndexOf(QLatin1Char('/'));
            Node* parent = root_.get();
            if (slash >= 0) {
                if (Node* found = byPath_.value(node->row.path.left(slash), nullptr)) {
                    parent = found;
                }
            }
            node->parent = parent;
            node->rowInParent = static_cast<int>(parent->children.size());
            parent->children.push_back(std::move(node));
        }
        for (Node* node : byPath_) {
            const Node* parent = node->parent;
            if (parent && node->rowInParent > 0
                && parent->children[node->rowInParent - 1]->row.clipping) {
                node->clipBase = true;
            }
        }
        endResetModel();
    }

    QModelIndex index(int row, int column,
                      const QModelIndex& parent = QModelIndex()) const override
    {
        if (!hasIndex(row, column, parent)) {
            return {};
        }
        Node* node = parentNode(parent);
        return createIndex(row, column, node->children[row].get());
    }

    QModelIndex parent(const QModelIndex& child) const override
    {
        if (!child.isValid()) {
            return {};
        }
        Node* node = static_cast<Node*>(child.internalPointer());
        if (!node || !node->parent || node->parent == root_.get()) {
            return {};
        }
        return createIndex(node->parent->rowInParent, 0, node->parent);
    }

    int rowCount(const QModelIndex& parent = QModelIndex()) const override
    {
        if (parent.column() > 0) {
            return 0;
        }
        const Node* node = parentNode(parent);
        return node ? static_cast<int>(node->children.size()) : 0;
    }

    int columnCount(const QModelIndex& parent = QModelIndex()) const override
    {
        return parent.column() > 0 ? 0 : 1;
    }

    QVariant data(const QModelIndex& index, int role) const override
    {
        const Node* node = nodeFor(index);
        if (!node) {
            return {};
        }
        const LayerRowNode& row = node->row;
        switch (role) {
        case Qt::AccessibleTextRole:
            return row.name;
        case Qt::AccessibleDescriptionRole: {
            QStringList details = {row.kind, row.visible ? tr("Visible") : tr("Hidden"),
                                   tr("Opacity %1%").arg(qRound(row.opacity * 100.0 / 255))};
            if (row.lockBits || row.kind == QStringLiteral("background"))
                details.append(tr("Locked"));
            if (row.hasMask)
                details.append(row.maskDisabled ? tr("Mask disabled") : tr("Mask enabled"));
            if (row.color > 0 && row.color <= 7) {
                const QStringList labels = {tr("Red"), tr("Orange"), tr("Yellow"), tr("Green"),
                                            tr("Blue"), tr("Violet"), tr("Gray")};
                details.append(tr("%1 label").arg(labels.at(row.color - 1)));
            }
            return details.join(QStringLiteral(", "));
        }
        case Qt::DisplayRole:
        case Qt::EditRole:
            return row.name;
        case Qt::ToolTipRole:
            return layerTooltip(row);
        case PathRole:
            return row.path;
        case DepthRole:
            return row.depth;
        case KindRole:
            return row.kind;
        case VisibleRole:
            return row.visible;
        case BlendRole:
            return row.blend;
        case OpacityRole:
            return row.opacity;
        case FillRole:
            return row.fill;
        case LockRole:
            return row.lockBits;
        case LockBadgeRole:
            // A Background always shows the padlock, even though its lock bits
            // stay clear so pixel edits such as filters still apply.
            if (row.kind == QLatin1String("background")) {
                return 0x0F;
            }
            return row.kind == QLatin1String("type") || row.shape ? row.lockBits & ~0x03
                                                                  : row.lockBits;
        case ColorRole:
            return row.color;
        case ClippingRole:
            return row.clipping;
        case ClipBaseRole:
            return node->clipBase;
        case HasMaskRole:
            return row.hasMask;
        case HasAdjustmentRole:
            return row.hasAdjustment;
        case AdjustmentKindRole:
            return row.adjustmentKind;
        case ExpandableRole:
            return row.expandable;
        case ChildCountRole:
            return row.childCount;
        case ThumbnailRole:
            return row.thumbnail;
        case MaskThumbnailRole:
            return row.maskThumbnail;
        case LayerRowLinkedRole:
            return row.linked;
        case LayerRowPlacedRole:
            return row.placed;
        case LayerRowShapeRole:
            return row.shape;
        case LayerRowWarpedRole:
            return row.warped;
        case LayerRowMissingFontRole:
            return row.missingFont;
        case DocumentWidthRole:
            return row.documentWidth;
        case DocumentHeightRole:
            return row.documentHeight;
        case SyntheticRole:
            return row.synthetic;
        case MaskDisabledRole:
            return row.maskDisabled;
        case MaskLinkedRole:
            return row.maskLinked;
        case MaskTargetRole:
            return row.maskTarget;
        case SmartObjectRole:
            return row.smartObject;
        case HasVectorMaskRole:
            return row.hasVectorMask;
        case VectorMaskThumbnailRole:
            return row.vectorMaskThumbnail;
        case VectorMaskLinkedRole:
            return row.vectorMaskLinked;
        case VectorMaskDisabledRole:
            return row.vectorMaskDisabled;
        case HasLayerStyleRole:
            return row.hasStyle;
        case StyleEffectsRole:
            return row.styleEffects;
        case HasBlendIfRole:
            return row.hasBlendIf;
        case EffectsListOpenRole:
            return row.effectsListOpen;
        case HasSmartFiltersRole:
            return row.hasSmartFilters;
        case FiltersListOpenRole:
            return row.filtersListOpen;
        case ActiveThumbRole:
            return row.activeThumb;
        default:
            return {};
        }
    }

    Qt::ItemFlags flags(const QModelIndex& index) const override
    {
        if (!index.isValid()) {
            // The invalid parent is the top-level drop surface; without the
            // flag Qt computes no AboveItem/BelowItem indicator for root rows.
            return Qt::ItemIsDropEnabled;
        }
        const Node* node = static_cast<const Node*>(index.internalPointer());
        if (node && node->row.synthetic) {
            // A Smart Filter row drags and accepts a drop within its own list
            // (the panel's validator keeps it there); every other synthetic
            // row (the Smart Filters group, layer effects) is display-only and
            // is neither selectable nor renamable, so a click or keyboard move
            // resolves to the owning layer instead of highlighting the row.
            if (node->row.kind == QLatin1String("smart-filter")) {
                return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsDragEnabled
                    | Qt::ItemIsDropEnabled;
            }
            return Qt::ItemIsEnabled;
        }
        return Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable
            | Qt::ItemIsDragEnabled | Qt::ItemIsDropEnabled;
    }

    // Drag-and-drop capability virtuals. Without these the view's private
    // `canDrop()` is false, so `QTreeView::dragMoveEvent` never computes a real
    // `dropIndicatorPosition` and every drop reads the stale position.
    QStringList mimeTypes() const override
    {
        return {QString::fromLatin1(kLayerMimeType)};
    }

    Qt::DropActions supportedDropActions() const override { return Qt::MoveAction; }

    bool canDropMimeData(const QMimeData*, Qt::DropAction, int, int,
                         const QModelIndex&) const override
    {
        return true;
    }

    bool setData(const QModelIndex& index, const QVariant& value, int role) override
    {
        Node* node = index.isValid() ? static_cast<Node*>(index.internalPointer()) : nullptr;
        if (!node || !view_) {
            return false;
        }
        if (role == Qt::EditRole) {
            if (node->row.synthetic) {
                return false;
            }
            const QString name = value.toString().trimmed();
            if (name.isEmpty() || name == node->row.name) {
                return false;
            }
            if (!view_->set_layer_name_path(node->row.path, name)) {
                return false;
            }
            if (actionRecorder_) {
                QJsonObject params;
                params.insert(QStringLiteral("name"), name);
                actionRecorder_("layer.rename", params);
            }
            // Patch the name in place so a pending refresh's pre-reset name
            // capture sees it (mirroring setVisible); a rename keeps the path,
            // so the group's expansion survives the reset.
            node->row.name = name;
            const QModelIndex idx = indexForPath(node->row.path);
            if (idx.isValid()) {
                emit dataChanged(idx, idx, {Qt::DisplayRole, Qt::EditRole});
            }
            return true;
        }
        return false;
    }

    /// Patch one row's visibility in place and notify, so a rapid second toggle
    /// reads the new value instead of a stale one from a pending model reset.
    void setVisible(const QString& path, bool visible)
    {
        Node* node = byPath_.value(path, nullptr);
        if (!node || node->row.visible == visible) {
            return;
        }
        node->row.visible = visible;
        const QModelIndex idx = indexForPath(path);
        if (idx.isValid()) {
            emit dataChanged(idx, idx, {VisibleRole, Qt::AccessibleDescriptionRole});
        }
    }

    /// The live visibility of the layer at `path`, read from the document rather
    /// than `row.visible`, which a pending deferred refresh can leave stale.
    bool visibleInDocument(const QString& path) const
    {
        if (!view_) {
            return false;
        }
        const auto row = pictura::layers_api::rowForPath(*view_, path);
        return row.path == path && row.visible;
    }

    /// Patch one row's active-thumb target in place and notify, so the
    /// delegate redraws the brackets without a model reset.
    void setActiveThumb(const QString& path, int thumb)
    {
        Node* node = byPath_.value(path, nullptr);
        if (!node || node->row.activeThumb == thumb) {
            return;
        }
        node->row.activeThumb = thumb;
        const QModelIndex idx = indexForPath(path);
        if (idx.isValid()) {
            emit dataChanged(idx, idx, {ActiveThumbRole});
        }
    }

    void setMaskTarget(const QString& path, bool target)
    {
        Node* node = byPath_.value(path, nullptr);
        if (!node || node->row.maskTarget == target) {
            return;
        }
        node->row.maskTarget = target;
        const QModelIndex idx = indexForPath(path);
        if (idx.isValid()) {
            emit dataChanged(idx, idx, {MaskTargetRole});
        }
    }

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
            return {};
        }
        return section == 0 ? QStringLiteral("Name") : QVariant();
    }

    QString pathForIndex(const QModelIndex& index) const
    {
        const Node* node = nodeFor(index);
        return node ? node->row.path : QString();
    }

    QModelIndex indexForPath(const QString& path) const
    {
        Node* node = byPath_.value(path, nullptr);
        if (!node || node == root_.get()) {
            return {};
        }
        return createIndex(node->rowInParent, 0, node);
    }

    /// The row for `path`, or null. The pointer is valid until the next
    /// `setRows`.
    const LayerRowNode* rowForPath(const QString& path) const
    {
        const Node* node = byPath_.value(path, nullptr);
        return node ? &node->row : nullptr;
    }

    /// The applicable row-menu entries for `path`, or empty when the row is
    /// absent. The panel owns the QMenu; this owns the table.
    QVector<ResolvedRowAction> actionsFor(const QString& path, const RowFacts& facts) const
    {
        const LayerRowNode* row = rowForPath(path);
        return row ? resolveRowActions(*row, facts) : QVector<ResolvedRowAction>{};
    }

    /// A node's ancestor name chain (its own name last), each level tagged with
    /// its occurrence among same-named siblings so duplicate names stay distinct.
    /// Levels are joined by U+001E and a level's name and occurrence by U+001F.
    /// The key survives the index-path shifts a sibling insert, remove, or move
    /// causes, so the panel can re-find an expanded group whose path changed.
    QString namePathForPath(const QString& path) const
    {
        Node* node = byPath_.value(path, nullptr);
        if (!node || node == root_.get()) {
            return {};
        }
        QStringList levels;
        for (Node* cur = node; cur && cur != root_.get(); cur = cur->parent) {
            levels.prepend(cur->row.name + QChar(0x1f) + QString::number(occurrenceOf(cur)));
        }
        return levels.join(QChar(0x1e));
    }

    /// The node whose ancestor name chain equals `namePath`, as an index.
    QModelIndex indexForNamePath(const QString& namePath) const
    {
        if (namePath.isEmpty()) {
            return {};
        }
        const QStringList levels = namePath.split(QChar(0x1e));
        Node* node = root_.get();
        for (const QString& level : levels) {
            const int sep = level.lastIndexOf(QChar(0x1f));
            if (sep < 0) {
                return {};
            }
            const QString name = level.left(sep);
            const int wanted = level.mid(sep + 1).toInt();
            Node* next = nullptr;
            int seen = 0;
            for (const auto& child : node->children) {
                if (child->row.name != name) {
                    continue;
                }
                if (seen == wanted) {
                    next = child.get();
                    break;
                }
                ++seen;
            }
            if (!next) {
                return {};
            }
            node = next;
        }
        return createIndex(node->rowInParent, 0, node);
    }

    QStringList paths() const { return byPath_.keys(); }

private:
    Node* parentNode(const QModelIndex& parent) const
    {
        return parent.isValid() ? static_cast<Node*>(parent.internalPointer()) : root_.get();
    }

    const Node* nodeFor(const QModelIndex& index) const
    {
        if (!index.isValid()) {
            return nullptr;
        }
        return static_cast<const Node*>(index.internalPointer());
    }

    /// The node's zero-based occurrence among its parent's same-named children.
    static int occurrenceOf(const Node* node)
    {
        if (!node || !node->parent) {
            return 0;
        }
        int occurrence = 0;
        for (const auto& sibling : node->parent->children) {
            if (sibling.get() == node) {
                break;
            }
            if (sibling->row.name == node->row.name) {
                ++occurrence;
            }
        }
        return occurrence;
    }

    PictureView* view_ = nullptr;
    std::function<void(const char*, const QJsonObject&)> actionRecorder_;
    std::unique_ptr<Node> root_;
    QHash<QString, Node*> byPath_;
};

} // namespace pictura
