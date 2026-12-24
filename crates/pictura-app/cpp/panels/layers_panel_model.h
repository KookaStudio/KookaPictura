#pragma once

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
#include <QtCore/QMimeData>
#include <QtGui/QDrag>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QDragLeaveEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QDropEvent>
#include <QtGui/QPaintEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QStyledItemDelegate>
#include <QtWidgets/QStyleOptionViewItem>
#include <QtWidgets/QTreeView>

#include <array>
#include <functional>
#include <memory>
#include <vector>

namespace pictura {

/// MIME type carrying dragged layer paths between the tree and the strip buttons.
inline constexpr char kLayerMimeType[] = "application/x-pictura-layer";
/// MIME type tagging a layer drag with its document (the source PictureView's
/// address, compared but never dereferenced until a frame lookup vouches for it).
inline constexpr char kLayerSourceMimeType[] = "application/x-pictura-layer-source";

/// MIME type carrying one dragged layer-effect path (`<layer>/@fx` for the
/// Effects bar, `<layer>/@fx/<key>` for one effect), tagged with its document
/// by `kLayerSourceMimeType`. Kept apart from `kLayerMimeType` so an effect
/// drag is never a layer reorder, a strip-button drop or a cross-document copy.
inline constexpr char kLayerEffectMimeType[] = "application/x-pictura-layer-effect";

inline const void* layerDragSource(const QMimeData* mime)
{
    return mime ? reinterpret_cast<const void*>(static_cast<quintptr>(
                      mime->data(kLayerSourceMimeType).toULongLong()))
                : nullptr;
}

// A layer drag's payload: the dragged panel `paths` tagged with their document.
inline QMimeData* makeLayerDragMime(const void* source, const QStringList& paths)
{
    auto* mime = new QMimeData();
    mime->setData(kLayerMimeType, paths.join(QLatin1Char('\n')).toUtf8());
    mime->setData(kLayerSourceMimeType, QByteArray::number(reinterpret_cast<quintptr>(source)));
    return mime;
}

// An effect drag's payload: the dragged `/@fx` path tagged with its document.
inline QMimeData* makeEffectDragMime(const void* source, const QString& path)
{
    auto* mime = new QMimeData();
    mime->setData(kLayerEffectMimeType, path.toUtf8());
    mime->setData(kLayerSourceMimeType, QByteArray::number(reinterpret_cast<quintptr>(source)));
    return mime;
}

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

// The owning layer of a panel path: the part before any synthetic `/@` suffix.
inline QString owningLayerPath(const QString& path)
{
    const int at = path.indexOf(QLatin1String("/@"));
    return at < 0 ? path : path.left(at);
}

// The effect key of a dragged `/@fx` path: `<key>` for `<layer>/@fx/<key>`,
// empty for the Effects bar `<layer>/@fx`.
inline QString draggedEffectKey(const QString& path)
{
    const int at = path.indexOf(QLatin1String("/@fx/"));
    return at < 0 ? QString() : path.mid(at + 5);
}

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

// CS6 sheet color for a label index (1..7); an invalid color for 0/unknown.
QColor layerLabelColor(int label);

QPixmap labelSwatch(int label);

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
            emit dataChanged(idx, idx, {VisibleRole});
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

// A QTreeView that draws no branch indicators (the row delegate owns the
// nesting indentation and the disclosure icon, so the eye stays anchored at the
// panel's left edge) and that owns a self-contained layer drag/drop gesture: a
// drag carries the current row's path and a drop resolves the row under the
// cursor to a target path plus a mode (0 above, 1 below, 2 into).
class LayersTreeView : public QTreeView {
public:
    explicit LayersTreeView(QWidget* parent = nullptr)
        : QTreeView(parent)
    {
        setDragEnabled(true);
        setAcceptDrops(true);
        // The view draws the CS6 drop indicator itself; Qt's stock primitive is
        // off so only the custom line/outline shows.
        setDropIndicatorShown(false);
        setDragDropMode(QAbstractItemView::DragDrop);
        setDefaultDropAction(Qt::MoveAction);
        // Hover tracking feeds State_MouseOver to the effect rows' highlight.
        viewport()->setAttribute(Qt::WA_Hover);
    }

    void setDragPathsProvider(std::function<QStringList()> provider)
    {
        dragPaths_ = std::move(provider);
    }
    void setPathResolver(std::function<QString(const QModelIndex&)> resolver)
    {
        pathForIndex_ = std::move(resolver);
    }
    void setDropHandler(std::function<bool(const QString&, const QString&, int, bool)> handler)
    {
        dropHandler_ = std::move(handler);
    }
    // Dry-run predicate consulted before a drop is highlighted or committed.
    // Returns true when the (dragged, target, mode) move is acceptable.
    void setDropValidator(std::function<bool(const QString&, const QString&, int, bool)> validator)
    {
        dropValidator_ = std::move(validator);
    }
    // The document a drag starts from; a layer drag from another document is
    // not a drop on this tree (the frame copies it across instead).
    void setDragSource(const void* source) { dragSource_ = source; }
    bool isOwnLayerDrag(const QMimeData* mime) const
    {
        return mime->hasFormat(kLayerMimeType) && layerDragSource(mime) == dragSource_;
    }
    // Effect drags (#692): `validator(dragged, target, copy)` says whether the
    // layer at `target` takes the dragged `/@fx` path; `handler` (same
    // arguments) applies the drop.
    void setEffectDropHandlers(std::function<bool(const QString&, const QString&, bool)> validator,
                               std::function<bool(const QString&, const QString&, bool)> handler)
    {
        effectDropValidator_ = std::move(validator);
        effectDropHandler_ = std::move(handler);
    }
    bool isOwnEffectDrag(const QMimeData* mime) const
    {
        return mime->hasFormat(kLayerEffectMimeType) && layerDragSource(mime) == dragSource_;
    }

    // Closed-hand cursor for the duration of a drag, restored when it ends.
    void enterDragCursor()
    {
        dragCursor_ = viewport()->cursor();
        viewport()->setCursor(pictura::cursor(Qt::ClosedHandCursor));
    }
    void leaveDragCursor() { viewport()->setCursor(dragCursor_); }
    QCursor cursorForTest() const { return viewport()->cursor(); }
    // Self-test hook: the paths startDrag() would carry, without executing a
    // blocking QDrag. Empty for a synthetic row that must not drag.
    QStringList dragPathsForTest() const { return dragPathsForStart(); }
    // Test seam: runs a started QDrag in place of the blocking exec().
    void setDragRunnerForTest(std::function<Qt::DropAction(QDrag*)> runner)
    {
        dragRunner_ = std::move(runner);
    }

    // Self-test hooks: state() is protected on QAbstractItemView, and a model
    // reset can leave the view in EditingState with no live editor, which wedges
    // the next edit.
    int editStateForTest() const { return static_cast<int>(state()); }
    void resetEditStateForTest() { setState(NoState); }
    int dropIndicatorForTest() const { return static_cast<int>(dropIndicatorPosition()); }
    /// Whether the custom CS6 indicator currently has a valid target.
    bool dropIndicatorShownForTest() const { return dropMode_ >= 0; }
    /// 0 = none, 1 = sibling line, 2 = drop-into outline.
    int dropIndicatorKindForTest() const
    {
        if (dropMode_ < 0 || dropRect_.isEmpty()) {
            return 0;
        }
        return dropMode_ == 2 ? 2 : 1;
    }
    QRect dropRectForTest() const { return dropRect_; }
    int dropModeAtForTest(const QPoint& pos) const
    {
        int mode = 0;
        dropTargetFor(pos, &mode);
        return mode;
    }

protected:
    void drawBranches(QPainter*, const QRect&, const QModelIndex&) const override {}

    // The CS6 drop indicator: a thin blue line at a sibling edge, or a thin
    // blue outline around a group row for a drop-into. Drawn over the base
    // paint so Qt's own primitive (disabled in the ctor) never competes.
    void paintEvent(QPaintEvent* event) override
    {
        QTreeView::paintEvent(event);
        if (dropMode_ < 0 || dropRect_.isEmpty()) {
            return;
        }
        QPainter painter(viewport());
        painter.setPen(QPen(QColor(0x33, 0x99, 0xDD), 1));
        painter.setBrush(Qt::NoBrush);
        if (dropMode_ == 2) {
            painter.drawRect(dropRect_.adjusted(0, 0, -1, -1));
        } else {
            const int y = dropMode_ == 0 ? dropRect_.top() : dropRect_.bottom();
            painter.drawLine(dropRect_.left(), y, dropRect_.right(), y);
        }
    }

    void mousePressEvent(QMouseEvent* event) override
    {
        const QModelIndex index = indexAt(event->position().toPoint());
        pressedSyntheticPath_.clear();
        if (event->button() == Qt::LeftButton && index.isValid()
            && index.data(SyntheticRole).toBool() && pathForIndex_) {
            pressedSyntheticPath_ = pathForIndex_(index);
            pressedSyntheticText_ = index.data(Qt::DisplayRole).toString();
            pressPos_ = event->position().toPoint();
        }
        QTreeView::mousePressEvent(event);
        if (event->button() != Qt::LeftButton || !index.isValid()
            || !index.data(SyntheticRole).toBool()) {
            return;
        }
        const QModelIndex layer = owningLayerIndex(index);
        if (layer.isValid()) {
            // Set current before selecting: the panel's writeTarget() ignores a
            // selection change while the current row is still synthetic, and a
            // second select on the already-selected layer emits nothing.
            // A synthetic row is display-only, so the press makes its owning
            // layer the single selection; modifiers are not propagated.
            selectionModel()->setCurrentIndex(
                layer, QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
        }
    }

    // An effect row or the Effects bar starts its own drag: Qt's would only
    // consider the selected (owning) layer, never the pressed synthetic row.
    void mouseMoveEvent(QMouseEvent* event) override
    {
        if (pressedSyntheticPath_.contains(QLatin1String("/@fx"))
            && event->buttons().testFlag(Qt::LeftButton)) {
            if ((event->position().toPoint() - pressPos_).manhattanLength()
                >= QApplication::startDragDistance()) {
                startDrag(Qt::MoveAction | Qt::CopyAction);
            }
            return;
        }
        QTreeView::mouseMoveEvent(event);
    }

    void mouseReleaseEvent(QMouseEvent* event) override
    {
        QTreeView::mouseReleaseEvent(event);
        if (event->button() == Qt::LeftButton) {
            pressedSyntheticPath_.clear();
        }
    }

    void startDrag(Qt::DropActions) override
    {
        QStringList paths = dragPathsForStart();
        if (paths.isEmpty()) {
            pressedSyntheticPath_.clear();
            return;
        }
        auto* drag = new QDrag(this);
        std::unique_ptr<QWidget> bannerWindow;
        if (paths.first().contains(QLatin1String("/@fx"))) {
            drag->setMimeData(makeEffectDragMime(dragSource_, paths.first()));
            const auto banner = [this](const char* action) {
                return QCoreApplication::translate("LayersPanel", action)
                    .arg(pressedSyntheticText_);
            };
            const QString move = banner(QT_TRANSLATE_NOOP("LayersPanel", "Move %1"));
            const QString copy = banner(QT_TRANSLATE_NOOP("LayersPanel", "Copy %1"));
            const qreal ratio = devicePixelRatioF();
            const bool altHeld =
                QGuiApplication::queryKeyboardModifiers().testFlag(Qt::AltModifier);
            const QString start = altHeld ? copy : move;
            const QString platform = QGuiApplication::platformName();
            if (platform == QLatin1String("wayland") || platform == QLatin1String("cocoa")) {
                // ponytail: Wayland does not let an application place a window at
                // the pointer, so the banner is the drag pixmap here (and on
                // macOS) and keeps its starting text.
                drag->setPixmap(effectDragBanner(start, font(), palette(), ratio));
                drag->setHotSpot(QPoint(-12, -12));
            } else {
                bannerWindow = showEffectDragBanner(drag, this, start, move, copy);
            }
            drag->setProperty("bannerText", start);
        } else {
            drag->setMimeData(makeLayerDragMime(dragSource_, paths));
        }
        enterDragCursor();
        // Copy is offered for a drop on another document's tab or canvas.
        if (dragRunner_) {
            dragRunner_(drag);
            drag->deleteLater();
        } else {
            drag->exec(Qt::MoveAction | Qt::CopyAction, Qt::MoveAction);
        }
        bannerWindow.reset();
        leaveDragCursor();
        pressedSyntheticPath_.clear();
    }

    void dragEnterEvent(QDragEnterEvent* event) override
    {
        if (event->mimeData()->hasFormat(kLayerEffectMimeType)) {
            if (!isOwnEffectDrag(event->mimeData())) {
                event->ignore();
                return;
            }
            setState(QAbstractItemView::DraggingState);
            event->acceptProposedAction();
            return;
        }
        if (event->mimeData()->hasFormat(kLayerMimeType) && !isOwnLayerDrag(event->mimeData())) {
            event->ignore();
            return;
        }
        if (event->mimeData()->hasFormat(kLayerMimeType)) {
            // Enter the dragging state so the drop indicator paints (the base
            // implementation would do this, but we handle the drag ourselves).
            setState(QAbstractItemView::DraggingState);
            event->acceptProposedAction();
        } else {
            QTreeView::dragEnterEvent(event);
        }
    }

    void dragLeaveEvent(QDragLeaveEvent* event) override
    {
        clearDropIndicator();
        QTreeView::dragLeaveEvent(event);
    }

    void dragMoveEvent(QDragMoveEvent* event) override
    {
        if (event->mimeData()->hasFormat(kLayerEffectMimeType)) {
            const QPoint pos = event->position().toPoint();
            const Qt::DropAction action = effectDropAction(event->modifiers());
            const QString target =
                effectDropTarget(event->mimeData(), pos, action == Qt::CopyAction);
            if (target.isEmpty()) {
                clearDropIndicator();
                event->ignore();
                return;
            }
            dropRect_ = visualRect(owningLayerIndex(indexAt(pos)));
            dropMode_ = 2;
            viewport()->update();
            event->setDropAction(action);
            event->accept();
            return;
        }
        if (event->mimeData()->hasFormat(kLayerMimeType) && !isOwnLayerDrag(event->mimeData())) {
            clearDropIndicator();
            event->ignore();
            return;
        }
        if (!event->mimeData()->hasFormat(kLayerMimeType) || !dropValidator_ || !pathForIndex_) {
            QTreeView::dragMoveEvent(event);
            return;
        }
        // Let Qt resolve the row under the cursor and its drop position first;
        // then veto invalid targets so the indicator only marks a legal drop.
        QTreeView::dragMoveEvent(event);
        int mode = 0;
        const QPoint pos = event->position().toPoint();
        const QString target = dropTargetFor(pos, &mode);
        const QStringList dragged =
            QString::fromUtf8(event->mimeData()->data(kLayerMimeType))
                .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        const bool copy = layerDropCopies(event->modifiers(), dragged);
        if (!dragged.isEmpty() && dropValidator_(dragged.first(), target, mode, copy)) {
            const QModelIndex index = indexAt(pos);
            dropRect_ = index.isValid() ? visualRect(index)
                                        : QRect(0, pos.y(), viewport()->width(), 1);
            dropMode_ = mode;
            viewport()->update();
            event->setDropAction(copy ? Qt::CopyAction : Qt::MoveAction);
            event->accept();
        } else {
            clearDropIndicator();
            event->ignore();
        }
    }

    void dropEvent(QDropEvent* event) override
    {
        clearDropIndicator();
        if (event->mimeData()->hasFormat(kLayerEffectMimeType)) {
            const Qt::DropAction action = effectDropAction(event->modifiers());
            const QString target = effectDropTarget(event->mimeData(), event->position().toPoint(),
                                                    action == Qt::CopyAction);
            if (target.isEmpty()
                || !effectDropHandler_(QString::fromUtf8(event->mimeData()->data(kLayerEffectMimeType)),
                                       target, action == Qt::CopyAction)) {
                event->ignore();
                return;
            }
            event->setDropAction(action);
            event->accept();
            return;
        }
        if (event->mimeData()->hasFormat(kLayerMimeType) && !isOwnLayerDrag(event->mimeData())) {
            event->ignore();
            return;
        }
        if (!event->mimeData()->hasFormat(kLayerMimeType) || !dropHandler_ || !pathForIndex_) {
            QTreeView::dropEvent(event);
            return;
        }
        int mode = 0;
        const QString target = dropTargetFor(event->position().toPoint(), &mode);
        const QStringList dragged =
            QString::fromUtf8(event->mimeData()->data(kLayerMimeType))
                .split(QLatin1Char('\n'), Qt::SkipEmptyParts);
        // ponytail: only the current row is dragged; a multi-row drag would need
        // path re-sequencing as each move shifts the survivors.
        const bool copy = layerDropCopies(event->modifiers(), dragged);
        if (dragged.isEmpty()
            || (dropValidator_ && !dropValidator_(dragged.first(), target, mode, copy))) {
            event->ignore();
            return;
        }
        dropHandler_(dragged.first(), target, mode, copy);
        event->setDropAction(copy ? Qt::CopyAction : Qt::MoveAction);
        event->accept();
    }

public:
    // `Alt` at the drop copies; otherwise an effect drag moves.
    static Qt::DropAction effectDropAction(Qt::KeyboardModifiers modifiers)
    {
        return modifiers.testFlag(Qt::AltModifier) ? Qt::CopyAction : Qt::MoveAction;
    }

    // `Alt` at the drop copies a layer row; a Smart Filter row only reorders.
    static bool layerDropCopies(Qt::KeyboardModifiers modifiers, const QStringList& dragged)
    {
        return modifiers.testFlag(Qt::AltModifier) && !dragged.isEmpty()
            && !dragged.first().contains(QLatin1String("/@sf/"));
    }

    // The owning layer of the row under `pos` when it takes the effect drag in
    // `mime`; empty when the drag is foreign or the row refuses it.
    QString effectDropTarget(const QMimeData* mime, const QPoint& pos, bool copy) const
    {
        const QModelIndex index = indexAt(pos);
        if (!isOwnEffectDrag(mime) || !index.isValid() || !pathForIndex_ || !effectDropValidator_
            || !effectDropHandler_) {
            return {};
        }
        const QString target = owningLayerPath(pathForIndex_(index));
        const QString dragged = QString::fromUtf8(mime->data(kLayerEffectMimeType));
        return effectDropValidator_(dragged, target, copy) ? target : QString();
    }

private:
    // The layer row that `index` belongs to: itself unless it is synthetic.
    static QModelIndex owningLayerIndex(QModelIndex index)
    {
        while (index.isValid() && index.data(SyntheticRole).toBool()) {
            index = index.parent();
        }
        return index;
    }

    // The paths a drag would carry. A filter row (a /@sf/ child), an effect
    // row or the Effects bar (/@fx) drags itself; the Smart Filters header is
    // not draggable, so it returns empty instead of dragging the redirected
    // owning layer.
    QStringList dragPathsForStart() const
    {
        if (!pressedSyntheticPath_.isEmpty()) {
            if (!pressedSyntheticPath_.contains(QStringLiteral("/@sf/"))
                && !pressedSyntheticPath_.contains(QStringLiteral("/@fx"))) {
                return {};
            }
            return QStringList{pressedSyntheticPath_};
        }
        return dragPaths_ ? dragPaths_() : QStringList{};
    }

    // Resolve the drop row under `pos` to a target path plus mode (0 above,
    // 1 below, 2 into an item); an invalid index is the empty-root target.
    QString dropTargetFor(const QPoint& pos, int* mode) const
    {
        const QModelIndex index = indexAt(pos);
        *mode = dropPositionFor(pos, index);
        return index.isValid() ? pathForIndex_(index) : QString();
    }

    // The stock indicator is disabled, and Qt leaves `dropIndicatorPosition`
    // stale then, so the bands are resolved here. Only a group accepts a drop
    // into, so it keeps a centre band between quarter-height edges; any other
    // row splits at its midpoint so the whole row is a sibling target.
    int dropPositionFor(const QPoint& pos, const QModelIndex& index) const
    {
        if (!index.isValid()) {
            return 1;
        }
        const QRect rect = visualRect(index);
        const int offset = pos.y() - rect.top();
        if (index.data(KindRole).toString() != QLatin1String("group")) {
            return offset < rect.height() / 2 ? 0 : 1;
        }
        const int edge = qMax(2, rect.height() / 4);
        if (offset < edge) {
            return 0;
        }
        if (rect.bottom() - pos.y() < edge) {
            return 1;
        }
        return 2;
    }

    void clearDropIndicator()
    {
        if (dropMode_ < 0 && dropRect_.isNull()) {
            return;
        }
        dropMode_ = -1;
        dropRect_ = QRect();
        viewport()->update();
    }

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
