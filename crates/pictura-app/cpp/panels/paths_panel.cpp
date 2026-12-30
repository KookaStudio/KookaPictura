#include "paths_panel.h"

#include "icons.h"
#include "paths_panel_internal.h"
#include "session.h"
#include "api/layers_bridge.h"

#include "tools.h"

#include <QtGui/QFont>
#include <QtWidgets/QApplication>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QPainterPath>
#include <QtGui/QPixmap>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

namespace pictura {

namespace {

// The targeted path as one QPainterPath in document pixels.
QPainterPath targetPath(const PictureView& v)
{
    QPainterPath out;
    const int subpaths = path_subpath_count(v);
    for (int sp = 0; sp < subpaths; ++sp) {
        const int count = path_point_count(v, sp);
        const int segments = path_subpath_closed(v, sp) ? count : count - 1;
        ::rust::Vec<double> a = path_point(v, sp, 0);
        if (a.size() != 9) {
            continue;
        }
        out.moveTo(a[0], a[1]);
        for (int i = 0; i < segments; ++i) {
            const ::rust::Vec<double> b = path_point(v, sp, (i + 1) % count);
            if (b.size() != 9) {
                break;
            }
            // A missing handle is reported at its anchor, so this is a plain
            // cubic either way.
            out.cubicTo(a[6], a[7], b[3], b[4], b[0], b[1]);
            a = b;
        }
    }
    return out;
}

// Panel row `row`'s outline, from its flattened polyline.
QPainterPath outlinePath(const PictureView& v, int row)
{
    QPainterPath out;
    const ::rust::Vec<double> flat = paths_outline(v, row);
    std::size_t at = 0;
    while (at < flat.size()) {
        const auto count = static_cast<std::size_t>(flat[at++]);
        for (std::size_t i = 0; i < count && at + 1 < flat.size(); ++i, at += 2) {
            if (i == 0) {
                out.moveTo(flat[at], flat[at + 1]);
            } else {
                out.lineTo(flat[at], flat[at + 1]);
            }
        }
    }
    return out;
}

// CS6's path thumbnail: the canvas as a white card with the path drawn on it,
// `height` px high; no icon when Panel Options turns thumbnails off.
QIcon thumbnail(const PictureView& v, const QPainterPath& path, int height)
{
    if (height <= 0) {
        return QIcon();
    }
    const double w = qMax(1, v.document_width());
    const double h = qMax(1, v.document_height());
    const double scale = height / h;
    QPixmap pixmap(qMax(1, qRound(w * scale)), height);
    pixmap.fill(Qt::white);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing, true);
    painter.scale(scale, scale);
    painter.setPen(QPen(Qt::black, 1.0 / scale));
    painter.drawPath(path);
    painter.end();
    return QIcon(pixmap);
}

QToolButton* footerButton(QWidget* parent, const char* iconId, const QString& tip,
                          const char* name)
{
    auto* button = new QToolButton(parent);
    button->setObjectName(QLatin1String(name));
    button->setIcon(icon(QLatin1String(iconId)));
    button->setToolTip(tip);
    button->setAutoRaise(true);
    return button;
}

std::uint32_t argb(const QColor& color) { return color.rgba(); }

} // namespace

PathsPanel::PathsPanel(QWidget* parent)
    : PanelContent(parent)
    , strokeTool_(ToolId::Brush)
{
    setWindowTitle(tr("Paths"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->setSpacing(0);
    list_ = new QListWidget(this);
    list_->setObjectName(QStringLiteral("pathsList"));
    thumbSizeIndex_ = qBound(0, pictura::loadSession().pathsThumbSize, 3);
    const int thumb = kPathThumbHeights.at(thumbSizeIndex_);
    list_->setIconSize(QSize(thumb * 2, thumb));
    list_->setSelectionMode(QAbstractItemView::SingleSelection);
    list_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    list_->setContextMenuPolicy(Qt::CustomContextMenu);
    list_->viewport()->installEventFilter(this);
    layout->addWidget(list_, 1);
    empty_ = new QLabel(tr("No Paths"), this);
    empty_->setAlignment(Qt::AlignCenter);
    empty_->setEnabled(false);
    layout->addWidget(empty_, 1, Qt::AlignCenter);

    // CS6's footer order, left to right.
    auto* footer = new QHBoxLayout();
    footer->setContentsMargins(4, 2, 4, 2);
    fill_ = footerButton(this, "path.fill", tr("Fill path with foreground color"), "pathsFill");
    stroke_ = footerButton(this, "path.stroke", tr("Stroke path with brush"), "pathsStroke");
    load_ = footerButton(this, "path.loadSelection", tr("Load path as a selection"),
                         "pathsLoadSelection");
    makeWork_ = footerButton(this, "path.makeWorkPath", tr("Make work path from selection"),
                             "pathsMakeWorkPath");
    add_ = footerButton(this, "path.newPath", tr("Create new path"), "pathsNew");
    remove_ = footerButton(this, "path.delete", tr("Delete current path"), "pathsDelete");
    for (QToolButton* button : {fill_, stroke_, load_, makeWork_}) {
        footer->addWidget(button);
    }
    footer->addStretch(1);
    for (QToolButton* button : {add_, remove_}) {
        footer->addWidget(button);
    }
    layout->addLayout(footer);

    connect(list_, &QListWidget::itemSelectionChanged, this, &PathsPanel::onSelectionChanged);
    connect(list_, &QListWidget::itemChanged, this, &PathsPanel::onItemChanged);
    connect(list_, &QListWidget::itemDoubleClicked, this, &PathsPanel::onDoubleClicked);
    connect(list_, &QListWidget::customContextMenuRequested, this, &PathsPanel::onContextMenu);
    fill_->installEventFilter(this);
    stroke_->installEventFilter(this);
    connect(fill_, &QToolButton::clicked, this, &PathsPanel::onFillClicked);
    connect(stroke_, &QToolButton::clicked, this, &PathsPanel::onStrokeClicked);
    connect(load_, &QToolButton::clicked, this, [this]() { loadSelection(); });
    connect(makeWork_, &QToolButton::clicked, this, &PathsPanel::onMakeWorkPathClicked);
    connect(add_, &QToolButton::clicked, this, [this]() { newPath(); });
    connect(remove_, &QToolButton::clicked, this, [this]() { deletePath(); });
    refresh();
}

void PathsPanel::setView(PictureView* view)
{
    view_ = view;
    refresh();
}

void PathsPanel::refreshContent()
{
    updating_ = true;
    list_->clear();
    if (view_ && view_->has_document()) {
        PictureView& v = *view_;
        const int thumb = kPathThumbHeights.at(thumbSizeIndex_);
        const QString maskName = paths_vector_mask_name(v);
        const bool layerTarget = path_layer_target(v);
        path_set_layer_target(v, true);
        // An active vector-mask row is a layer target too; it gets its own row.
        if (maskName.isEmpty() && path_target_is_layer(v)) {
            const QString name = QString::fromStdString(std::string(path_target_name(v)));
            // A path-type layer's row is CS6's Type Path; it edits like the shape row.
            const QString label = path_target_is_type(v) ? tr("%1 Type Path") : tr("%1 Shape Path");
            auto* item = new QListWidgetItem(thumbnail(v, targetPath(v), thumb), label.arg(name),
                                             list_);
            item->setData(Qt::UserRole, kShapeRow);
        }
        path_set_layer_target(v, layerTarget);
        if (!maskName.isEmpty()) {
            auto* item = new QListWidgetItem(thumbnail(v, outlinePath(v, kMaskRow), thumb),
                                             tr("%1 Vector Mask").arg(maskName), list_);
            item->setData(Qt::UserRole, kMaskRow);
        }
        auto addRow = [&](int row, const QString& name) {
            auto* item = new QListWidgetItem(thumbnail(v, outlinePath(v, row), thumb), name,
                                             list_);
            item->setData(Qt::UserRole, row);
            return item;
        };
        const int saved = paths_saved_count(v);
        const int clipping = paths_clipping_index(v);
        for (int i = 0; i < saved; ++i) {
            QListWidgetItem* item = addRow(i, paths_saved_name(v, i));
            item->setFlags(item->flags() | Qt::ItemIsEditable);
            // CS6 sets the clipping path's name in bold.
            if (i == clipping) {
                QFont font = item->font();
                font.setBold(true);
                item->setFont(font);
            }
        }
        if (paths_has_work_path(v)) {
            // CS6 sets the temporary Work Path's name in italics.
            QListWidgetItem* item = addRow(kWorkRow, tr("Work Path"));
            QFont font = item->font();
            font.setItalic(true);
            item->setFont(font);
        }
        // With no panel path active, an active shape layer's row is selected.
        const int active = paths_active(v);
        const int current = active == -2 ? kShapeRow : active;
        for (int i = 0; i < list_->count(); ++i) {
            if (list_->item(i)->data(Qt::UserRole).toInt() == current) {
                list_->setCurrentRow(i);
            }
        }
    }
    const bool has = list_->count() > 0;
    list_->setVisible(has);
    empty_->setVisible(!has);
    updating_ = false;
    updateFooter();
}

int PathsPanel::selectedRow() const
{
    QListWidgetItem* item = list_->currentItem();
    return item && item->isSelected() ? item->data(Qt::UserRole).toInt() : -2;
}

template <typename Command>
bool PathsPanel::onSelected(Command command)
{
    const int row = selectedRow();
    if (!view_ || !view_->has_document() || row == -2) {
        return false;
    }
    PictureView& v = *view_;
    const bool layerTarget = path_layer_target(v);
    path_set_layer_target(v, row == kShapeRow);
    const bool done = command(v);
    path_set_layer_target(v, layerTarget);
    return done;
}

void PathsPanel::onSelectionChanged()
{
    if (updating_ || !view_ || !view_->has_document()) {
        return;
    }
    const int row = selectedRow();
    // The shape row's outline is the shape layer's own; no panel path is shown.
    paths_set_active(*view_, row == kShapeRow ? -2 : row);
    updateFooter();
}

void PathsPanel::onItemChanged(QListWidgetItem* item)
{
    if (updating_ || !view_ || !item) {
        return;
    }
    const int row = item->data(Qt::UserRole).toInt();
    if (row >= 0 && !paths_rename(*view_, row, item->text())) {
        refresh();
    }
}

void PathsPanel::onDoubleClicked(QListWidgetItem* item)
{
    if (!view_ || !item) {
        return;
    }
    const int row = item->data(Qt::UserRole).toInt();
    if (row >= 0) {
        list_->editItem(item);
    } else if (row == kWorkRow) {
        openSavePathDialog();
    }
}

void PathsPanel::onContextMenu(const QPoint& pos)
{
    QListWidgetItem* item = list_->itemAt(pos);
    if (!view_ || !item) {
        return;
    }
    list_->setCurrentItem(item);
    const int row = item->data(Qt::UserRole).toInt();
    QMenu menu(this);
    QAction* save = row == kWorkRow ? menu.addAction(tr("Save Path...")) : nullptr;
    QAction* duplicate = row >= 0 ? menu.addAction(tr("Duplicate Path")) : nullptr;
    QAction* remove = row != kShapeRow ? menu.addAction(tr("Delete Path")) : nullptr;
    menu.addSeparator();
    QAction* select = menu.addAction(tr("Make Selection..."));
    QAction* fill = menu.addAction(tr("Fill Path"));
    QAction* stroke = menu.addAction(tr("Stroke Path"));
    QAction* chosen = menu.exec(list_->viewport()->mapToGlobal(pos));
    if (!chosen) {
        return;
    }
    if (chosen == save) {
        openSavePathDialog();
    } else if (chosen == duplicate) {
        duplicatePath();
    } else if (chosen == remove) {
        deletePath();
    } else if (chosen == select) {
        openMakeSelectionDialog();
    } else if (chosen == fill) {
        fillPath();
    } else if (chosen == stroke) {
        strokePath();
    }
}

bool PathsPanel::newPath(const QString& name)
{
    if (!view_ || !view_->has_document()) {
        return false;
    }
    const bool made =
        paths_new(*view_, name.trimmed().isEmpty() ? paths_next_name(*view_) : name) >= 0;
    refresh();
    return made;
}

bool PathsPanel::deletePath()
{
    const int row = selectedRow();
    if (!view_ || (row != kWorkRow && row != kMaskRow && row < 0)) {
        return false;
    }
    // CS6's Delete Path on the vector-mask row deletes the mask itself.
    const bool deleted = row == kMaskRow ? vector_mask_delete(*view_) : paths_delete(*view_, row);
    refresh();
    return deleted;
}

bool PathsPanel::duplicatePath(const QString& name)
{
    const int row = selectedRow();
    if (!view_ || row < 0) {
        return false;
    }
    const bool copied = paths_duplicate(*view_, row, name) >= 0;
    refresh();
    return copied;
}

bool PathsPanel::saveWorkPath(const QString& name)
{
    if (!view_) {
        return false;
    }
    const bool saved = paths_save_work(*view_, name) >= 0;
    refresh();
    return saved;
}

bool PathsPanel::fillPath()
{
    return fillPath(fillSettings_, !selectedSubpaths().isEmpty());
}

bool PathsPanel::strokePath()
{
    return strokePath(strokeTool_, simulatePressure_, !selectedSubpaths().isEmpty());
}

bool PathsPanel::fillPath(const FillSettings& settings, bool subpath)
{
    const QList<int> subpaths = subpath ? selectedSubpaths() : QList<int>();
    if (subpath && subpaths.isEmpty()) {
        return false;
    }
    const QColor color = settings.foreground
                             ? (tools_ ? tools_->foreground() : QColor(Qt::black))
                             : settings.color;
    const auto* pattern = reinterpret_cast<const std::uint8_t*>(settings.pattern.constData());
    return onSelected([&](PictureView& v) {
        return paths_fill_with(
            v, ::rust::Slice<const std::int32_t>(subpaths.constData(), size_t(subpaths.size())),
            settings.contents, argb(color),
            ::rust::Slice<const std::uint8_t>(pattern, size_t(settings.pattern.size())),
            settings.script, settings.mode, settings.opacity, settings.preserveTransparency,
            settings.feather, settings.antiAlias);
    });
}

bool PathsPanel::strokePath(ToolId tool, bool simulatePressure, bool subpath)
{
    auto* controller = dynamic_cast<ToolController*>(tools_);
    if (!controller || !view_ || controller->view() != view_) {
        return false;
    }
    const QList<int> subpaths = subpath ? selectedSubpaths() : QList<int>();
    if (subpath && subpaths.isEmpty()) {
        return false;
    }
    return onSelected([&](PictureView& v) {
        const ::rust::Vec<double> packed = paths_stroke_runs(
            v, ::rust::Slice<const std::int32_t>(subpaths.constData(), size_t(subpaths.size())),
            simulatePressure);
        std::vector<std::vector<ToolController::PathStrokeSample>> runs;
        for (std::size_t i = 0; i < packed.size();) {
            const auto count = std::size_t(packed[i++]);
            auto& run = runs.emplace_back();
            for (std::size_t k = 0; k < count && i + 3 <= packed.size(); ++k, i += 3) {
                run.push_back({QPointF(packed[i], packed[i + 1]), packed[i + 2]});
            }
        }
        if (runs.empty()) {
            return false;
        }
        paths_history_group_begin(v, subpath ? tr("Stroke Subpath") : tr("Stroke Path"));
        controller->strokeAlongPath(tool, runs);
        return paths_history_group_end(v);
    });
}

QList<int> PathsPanel::selectedSubpaths() const
{
    const auto* controller = dynamic_cast<const ToolController*>(tools_);
    if (!controller || !view_ || !view_->has_document() || controller->view() != view_) {
        return {};
    }
    const ToolId tool = controller->activeTool();
    if (tool != ToolId::PathSelection && tool != ToolId::DirectSelection) {
        return {};
    }
    const auto* session = dynamic_cast<const PathSelectionSession*>(controller->handlerFor(tool));
    const int row = selectedRow();
    // The tool edits a layer's outline (shape or vector mask) or the panel's
    // active path; its subpaths count only when that is the selected row.
    if (!session || row == -2
        || path_target_is_layer(*view_) != (row == kShapeRow || row == kMaskRow)) {
        return {};
    }
    QList<int> out = session->selectedComponents();
    const QList<int> anchors = session->selectedAnchors();
    for (int i = 0; i + 1 < anchors.size(); i += 2) {
        out.append(anchors.at(i));
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

// CS6: a click repeats the last settings; Alt-click opens the dialog.
void PathsPanel::onFillClicked()
{
    if (std::exchange(altClick_, false) || QApplication::keyboardModifiers() & Qt::AltModifier) {
        openFillPathDialog(!selectedSubpaths().isEmpty());
    } else {
        fillPath();
    }
}

void PathsPanel::onStrokeClicked()
{
    if (std::exchange(altClick_, false) || QApplication::keyboardModifiers() & Qt::AltModifier) {
        openStrokePathDialog(!selectedSubpaths().isEmpty());
    } else {
        strokePath();
    }
}

bool PathsPanel::loadSelection(double feather)
{
    return onSelected([&](PictureView& v) {
        return paths_make_selection(v, feather, QStringLiteral("new"));
    });
}

void PathsPanel::updateFooter()
{
    const int row = selectedRow();
    const bool has = view_ && view_->has_document();
    for (QToolButton* button : {fill_, stroke_, load_}) {
        button->setEnabled(has && row != -2);
    }
    makeWork_->setEnabled(has && view_->has_selection());
    add_->setEnabled(has);
    remove_->setEnabled(has && (row >= 0 || row == kWorkRow || row == kMaskRow));
}

bool PathsPanel::makeWorkPath(double tolerance)
{
    if (!view_ || !view_->has_document()) {
        return false;
    }
    tolerance_ = qBound(kMinWorkPathTolerance, tolerance, kMaxWorkPathTolerance);
    const bool made = paths_make_work_path(*view_, tolerance_);
    refresh();
    return made;
}

// CS6: a click uses the last tolerance; Alt-click asks for it first.
void PathsPanel::onMakeWorkPathClicked()
{
    if (QApplication::keyboardModifiers() & Qt::AltModifier) {
        openMakeWorkPathDialog();
    } else {
        makeWorkPath(tolerance_);
    }
}

void PathsPanel::setThumbnailSizeIndex(int index)
{
    thumbSizeIndex_ = qBound(0, index, 3);
    const int thumb = kPathThumbHeights.at(thumbSizeIndex_);
    list_->setIconSize(QSize(thumb * 2, thumb));
    SessionState state = pictura::loadSession();
    state.pathsThumbSize = thumbSizeIndex_;
    pictura::saveSession(state);
    refresh();
}

// CS6 hides every path when the empty part of the panel is clicked.
bool PathsPanel::eventFilter(QObject* watched, QEvent* event)
{
    if ((watched == fill_ || watched == stroke_) && event->type() == QEvent::MouseButtonRelease) {
        altClick_ = static_cast<QMouseEvent*>(event)->modifiers().testFlag(Qt::AltModifier);
    }
    if (watched == list_->viewport() && event->type() == QEvent::MouseButtonPress) {
        const auto* press = static_cast<QMouseEvent*>(event);
        if (!list_->itemAt(press->position().toPoint())) {
            list_->clearSelection();
            list_->setCurrentRow(-1);
            if (view_ && view_->has_document()) {
                paths_set_active(*view_, -2);
            }
            updateFooter();
            return true;
        }
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace pictura

#include "moc_paths_panel.cpp"
