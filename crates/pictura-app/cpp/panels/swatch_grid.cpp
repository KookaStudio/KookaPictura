#include "swatches_panel.h"

#include <QtCore/QEvent>
#include <QtCore/QHash>
#include <QtCore/QMimeData>
#include <QtGui/QDrag>
#include <QtGui/QDropEvent>
#include <QtGui/QHelpEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPaintEvent>
#include <QtGui/QPainter>
#include <QtWidgets/QApplication>
#include <QtWidgets/QStyle>
#include <QtWidgets/QStyleOption>
#include <QtWidgets/QToolTip>

#include <algorithm>
#include <functional>
#include <iterator>

namespace pictura {

namespace {

constexpr int kCell = 17;
constexpr int kGap = 1;
constexpr int kMargin = 2;

constexpr auto kSwatchDrag = "application/x-pictura-swatches";

const QColor kMarkOuter(0x1e, 0x1e, 0x1e);
const QColor kMarkInner(0xff, 0xff, 0xff);

// The hues the current Kooka palette sweeps, in spectrum order.
struct Hue {
    int degrees;
    const char* name;
};

const Hue kHues[] = {
    {0, "Red"},         {30, "Orange"},      {60, "Yellow"},  {90, "Chartreuse"},
    {120, "Green"},     {150, "Spring"},     {180, "Cyan"},   {210, "Azure"},
    {240, "Blue"},      {270, "Violet"},     {300, "Magenta"}, {330, "Rose"},
};

} // namespace

SwatchGrid::SwatchGrid(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("swatchGrid"));
    setFocusPolicy(Qt::StrongFocus);
    setAccessibleName(tr("Swatches"));
    connect(this, &SwatchGrid::currentChanged, this, [this](int index) {
        if (index < 0 || index >= swatches_.size()) {
            setAccessibleDescription(QString());
            return;
        }
        const auto& swatch = swatches_.at(index);
        setAccessibleDescription(tr("%1, %2").arg(swatch.name, swatch.color.name()));
    });
    setSwatches(defaultSwatches());
    setMouseTracking(true);
    setAcceptDrops(true);
}

QList<Swatch> SwatchGrid::defaultSwatches()
{
    QList<Swatch> out;
    const auto add = [&out](const QColor& color, const QString& name) {
        out.append({color, name});
    };

    const int columns = int(std::size(kHues));
    for (int col = 0; col < columns; ++col) {
        const Hue& hue = kHues[col];
        add(QColor::fromHsv(hue.degrees, 255, 255), QObject::tr(hue.name));
    }
    for (int col = 0; col < columns; ++col) {
        const Hue& hue = kHues[col];
        add(QColor::fromHsv(hue.degrees, 130, 255),
            QObject::tr("Light %1").arg(QObject::tr(hue.name)));
    }
    for (int col = 0; col < columns; ++col) {
        const Hue& hue = kHues[col];
        add(QColor::fromHsv(hue.degrees, 255, 160),
            QObject::tr("Dark %1").arg(QObject::tr(hue.name)));
    }
    for (int col = 0; col < columns; ++col) {
        const int gray = col * 255 / (columns - 1);
        const QString name = col == 0       ? QObject::tr("Black")
                             : col == columns - 1 ? QObject::tr("White")
                                                  : QObject::tr("%1% Gray").arg(100 - col * 100 / (columns - 1));
        add(QColor(gray, gray, gray), name);
    }
    return out;
}

void SwatchGrid::setSwatches(QList<Swatch> swatches)
{
    setLibrary(std::move(swatches), {});
}

void SwatchGrid::setLibrary(QList<Swatch> swatches, SwatchGroups groups)
{
    const quint64 selectedId = current_ >= 0 ? swatches_.at(current_).presetId : 0;
    swatches_ = std::move(swatches);
    groups_ = std::move(groups);
    current_ = -1;
    QSet<quint64> availableIds;
    for (qsizetype i = 0; i < swatches_.size(); ++i) {
        const auto id = swatches_.at(i).presetId;
        if (id) availableIds.insert(id);
        if (id && id == selectedId) current_ = int(i);
    }
    selectedIds_.intersect(availableIds);
    QSet<QString> availableGroups;
    for (const auto& group : groups_) availableGroups.insert(group.id);
    selectedGroups_.intersect(availableGroups);
    invalidateLayout();
    emit countChanged();
    emit currentChanged(current_);
    emit selectionChanged();
}

void SwatchGrid::setSearch(const QString& text)
{
    search_ = text.trimmed();
    invalidateLayout();
}

void SwatchGrid::invalidateLayout()
{
    layoutWidth_ = -1;
    updateGeometry();
    update();
}

QSet<quint64> SwatchGrid::selectedSwatches() const
{
    if (!selectedIds_.isEmpty() || current_ < 0 || !selectedGroups_.isEmpty()) return selectedIds_;
    const auto id = swatches_.at(current_).presetId;
    return id ? QSet<quint64>{id} : QSet<quint64>{};
}

void SwatchGrid::markGroup(const QString& group)
{
    selectGroup(group, Qt::NoModifier);
}

void SwatchGrid::setPresetIds(const QList<quint64>& ids)
{
    for (qsizetype i = 0; i < swatches_.size() && i < ids.size(); ++i) swatches_[i].presetId = ids[i];
}

void SwatchGrid::addSwatch(const Swatch& swatch)
{
    swatches_.append(swatch);
    current_ = int(swatches_.size()) - 1;
    selectedIds_.clear();
    selectedGroups_.clear();
    invalidateLayout();
    emit countChanged();
    emit currentChanged(current_);
}

bool SwatchGrid::removeSwatch(int index)
{
    if (index < 0 || index >= swatches_.size()) {
        return false;
    }
    selectedIds_.remove(swatches_.at(index).presetId);
    swatches_.removeAt(index);
    // Hold the place rather than the index: deleting a run keeps taking the
    // next one along, and the last deletion marks what is now the end.
    current_ = swatches_.isEmpty() ? -1 : qMin(index, int(swatches_.size()) - 1);
    invalidateLayout();
    emit countChanged();
    emit currentChanged(current_);
    return true;
}

void SwatchGrid::renameSwatch(int index, const QString& name)
{
    if (index >= 0 && index < swatches_.size()) {
        swatches_[index].name = name;
        invalidateLayout();
    }
}

void SwatchGrid::setDisplayMode(DisplayMode mode)
{
    if (displayMode_ != mode) {
        displayMode_ = mode;
        invalidateLayout();
    }
}

bool SwatchGrid::gridLayout() const
{
    return displayMode_ == DisplayMode::TinyThumbnail || displayMode_ == DisplayMode::SmallThumbnail
        || displayMode_ == DisplayMode::LargeThumbnail;
}

int SwatchGrid::cellSide() const
{
    if (displayMode_ == DisplayMode::TinyThumbnail) return 11;
    return displayMode_ == DisplayMode::LargeThumbnail || displayMode_ == DisplayMode::LargeList
        ? 30 : kCell;
}

int SwatchGrid::rowHeight() const
{
    return gridLayout() ? cellSide() : qMax(cellSide(), fontMetrics().height() + 4);
}

QString SwatchGrid::nextSwatchName() const
{
    const QString prefix = tr("Swatch ");
    int next = 1;
    for (const Swatch& swatch : swatches_) {
        if (!swatch.name.startsWith(prefix)) {
            continue;
        }
        bool ok = false;
        const int number = swatch.name.mid(prefix.size()).toInt(&ok);
        if (ok) {
            next = qMax(next, number + 1);
        }
    }
    return tr("Swatch %1").arg(next);
}

int SwatchGrid::columnsForWidth(int width) const
{
    if (!gridLayout()) {
        return 1;
    }
    const int usable = width - kMargin * 2 + kGap;
    return qMax(1, usable / (cellSide() + kGap));
}

const QList<SwatchGrid::LayoutItem>& SwatchGrid::layoutFor(int width) const
{
    if (width == layoutWidth_) return layout_;
    layoutWidth_ = width;
    layout_.clear();
    QHash<QString, QList<int>> rows;
    QHash<QString, QList<int>> children;
    for (qsizetype i = 0; i < swatches_.size(); ++i) rows[swatches_.at(i).group].append(int(i));
    for (qsizetype i = 0; i < groups_.size(); ++i) children[groups_.at(i).parent].append(int(i));

    QSet<QString> visibleGroups;
    if (!search_.isEmpty()) {
        const auto markMatches = [&](const auto& visit, const QString& parent) -> bool {
            const auto own = rows.value(parent);
            bool visible = std::any_of(own.cbegin(), own.cend(), [&](int i) {
                return swatches_.at(i).name.contains(search_, Qt::CaseInsensitive);
            });
            for (int i : children.value(parent)) {
                const auto& group = groups_.at(i);
                const bool childMatch = visit(visit, group.id);
                if (childMatch || group.name.contains(search_, Qt::CaseInsensitive)) {
                    visibleGroups.insert(group.id);
                    visible = true;
                }
            }
            return visible;
        };
        markMatches(markMatches, {});
    }
    int top = kMargin;
    const int groupHeight = qMax(22, fontMetrics().height() + 6);
    const auto addLevel = [&](const auto& visit, const QString& parent, int depth, bool showAll) -> void {
        const int left = kMargin + qMin(depth * 13, qMax(0, width - cellSide() - kMargin * 2));
        const int usable = qMax(1, width - left - kMargin);
        const int across = gridLayout() ? qMax(1, (usable + kGap) / (cellSide() + kGap)) : 1;
        int column = 0;
        for (int i : rows.value(parent)) {
            if (!showAll && !swatches_.at(i).name.contains(search_, Qt::CaseInsensitive)) continue;
            const int chipWidth = gridLayout() ? cellSide() : usable;
            layout_.push_back({QRect(left + column * (cellSide() + kGap), top, chipWidth, rowHeight()), i});
            if (++column == across) {
                column = 0;
                top += rowHeight() + kGap;
            }
        }
        if (column) top += rowHeight() + kGap;
        for (int index : children.value(parent)) {
            const auto& group = groups_.at(index);
            if (!showAll && !visibleGroups.contains(group.id)) continue;
            const bool expanded = group.expanded || !search_.isEmpty();
            layout_.push_back({QRect(left, top, usable, groupHeight), -1, index, expanded});
            top += groupHeight + kGap;
            if (expanded) visit(visit, group.id, depth + 1,
                showAll || group.name.contains(search_, Qt::CaseInsensitive));
        }
    };
    addLevel(addLevel, {}, 0, search_.isEmpty());
    return layout_;
}

int SwatchGrid::heightFor(int width) const
{
    const auto& layout = layoutFor(width);
    return layout.isEmpty() ? kMargin * 2 : layout.last().rect.bottom() + kMargin + kGap + 1;
}

QSize SwatchGrid::sizeHint() const
{
    return QSize(kMargin * 2 + cellSide() * 8 + kGap * 7, heightFor(width()));
}

QSize SwatchGrid::minimumSizeHint() const
{
    return QSize(kMargin * 2 + cellSide(), compact_ ? rowHeight() + kMargin * 2 : heightFor(width()));
}

SwatchGrid::LayoutItem SwatchGrid::itemAt(const QPoint& pos) const
{
    const auto& layout = layoutFor(width());
    const auto first = std::lower_bound(layout.cbegin(), layout.cend(), pos.y(),
        [](const auto& item, int y) { return item.rect.bottom() < y; });
    for (auto item = first; item != layout.cend() && item->rect.top() <= pos.y(); ++item) {
        if (item->rect.contains(pos)) return *item;
    }
    return {};
}

int SwatchGrid::indexAt(const QPoint& pos) const { return itemAt(pos).swatch; }

QString SwatchGrid::groupAt(const QPoint& pos) const
{
    const int group = itemAt(pos).group;
    return group < 0 ? QString{} : groups_.at(group).id;
}

void SwatchGrid::resizeEvent(QResizeEvent* event)
{
    QWidget::resizeEvent(event);
    updateGeometry();
}

void SwatchGrid::paintEvent(QPaintEvent* event)
{
    QPainter painter(this);
    const auto& layout = layoutFor(width());
    const auto first = std::lower_bound(layout.cbegin(), layout.cend(), event->rect().top(),
        [](const auto& item, int y) { return item.rect.bottom() < y; });
    for (auto item = first; item != layout.cend() && item->rect.top() <= event->rect().bottom(); ++item) {
        const QRect cell = item->rect;
        if (item->group >= 0) {
            const auto& group = groups_.at(item->group);
            const bool selected = selectedGroups_.contains(group.id);
            painter.fillRect(cell, selected ? palette().highlight() : palette().alternateBase());
            QStyleOption arrow;
            arrow.initFrom(this);
            arrow.rect = QRect(cell.left() + 3, cell.center().y() - 5, 10, 10);
            style()->drawPrimitive(item->expanded ? QStyle::PE_IndicatorArrowDown : QStyle::PE_IndicatorArrowRight,
                                   &arrow, &painter, this);
            const QRect icon(cell.left() + 17, cell.center().y() - 7, 14, 14);
            style()->standardIcon(item->expanded ? QStyle::SP_DirOpenIcon : QStyle::SP_DirClosedIcon).paint(&painter, icon);
            const QRect text = cell.adjusted(36, 0, -4, 0);
            painter.setPen(selected ? palette().highlightedText().color() : palette().text().color());
            painter.drawText(text, Qt::AlignVCenter | Qt::TextSingleLine,
                             fontMetrics().elidedText(group.name, Qt::ElideRight, qMax(0, text.width())));
            continue;
        }
        const Swatch& swatch = swatches_.at(item->swatch);
        const bool current = selectedIds_.isEmpty() ? item->swatch == current_ : selectedIds_.contains(swatch.presetId);
        if (gridLayout()) {
            painter.fillRect(cell, swatch.color);
            painter.setPen(QPen(QColor(0, 0, 0, 90), 1));
            painter.drawRect(cell.adjusted(0, 0, -1, -1));
            if (current) {
                painter.setPen(QPen(kMarkOuter, 1));
                painter.drawRect(cell.adjusted(0, 0, -1, -1));
                painter.setPen(QPen(kMarkInner, 1));
                painter.drawRect(cell.adjusted(1, 1, -2, -2));
            }
            continue;
        }
        if (current) {
            painter.fillRect(cell, palette().highlight());
        }
        QRect text = cell.adjusted(4, 0, -4, 0);
        if (displayMode_ != DisplayMode::TextOnly) {
            const int chip = cellSide() - 4;
            const QRect colorRect(text.left(), cell.top() + (cell.height() - chip) / 2, chip, chip);
            painter.fillRect(colorRect, swatch.color);
            painter.setPen(QPen(QColor(0, 0, 0, 90), 1));
            painter.drawRect(colorRect.adjusted(0, 0, -1, -1));
            text.setLeft(colorRect.right() + 6);
        }
        painter.setPen(current ? palette().highlightedText().color() : palette().text().color());
        painter.drawText(text, Qt::AlignVCenter | Qt::TextSingleLine,
                         fontMetrics().elidedText(swatch.name, Qt::ElideRight, qMax(0, text.width())));
    }
}

void SwatchGrid::selectColor(int index, Qt::KeyboardModifiers modifiers)
{
    const auto id = swatches_.at(index).presetId;
    const bool toggle = modifiers.testFlag(Qt::ControlModifier) && id;
    const bool range = modifiers.testFlag(Qt::ShiftModifier) && anchor_ && id;
    if (!toggle) {
        selectedIds_.clear();
        selectedGroups_.clear();
    }
    if (range) {
        QList<quint64> order;
        for (const auto& item : layoutFor(width())) {
            if (item.swatch >= 0) order.push_back(swatches_.at(item.swatch).presetId);
        }
        const auto first = order.indexOf(anchor_);
        const auto last = order.indexOf(id);
        if (first < 0 || last < 0) selectedIds_.insert(id);
        else for (auto i = qMin(first, last); i <= qMax(first, last); ++i) selectedIds_.insert(order.at(i));
    } else {
        anchor_ = id;
        if (toggle && selectedIds_.contains(id)) selectedIds_.remove(id);
        else if (id) selectedIds_.insert(id);
    }
    current_ = toggle && !selectedIds_.contains(id) ? -1 : index;
    update();
    emit currentChanged(current_);
    emit selectionChanged();
}

void SwatchGrid::selectGroup(const QString& group, Qt::KeyboardModifiers modifiers)
{
    const bool additive = modifiers.testFlag(Qt::ControlModifier) || modifiers.testFlag(Qt::ShiftModifier);
    if (!additive) {
        selectedGroups_.clear();
        selectedIds_.clear();
    }
    if (additive && selectedGroups_.contains(group)) selectedGroups_.remove(group);
    else selectedGroups_.insert(group);
    current_ = -1;
    update();
    emit currentChanged(-1);
    emit selectionChanged();
}

void SwatchGrid::selectAt(const QPoint& pos)
{
    const auto item = itemAt(pos);
    if (item.group >= 0 && !selectedGroups_.contains(groups_.at(item.group).id)) {
        selectGroup(groups_.at(item.group).id, {});
    } else if (item.swatch >= 0 && !selectedSwatches().contains(swatches_.at(item.swatch).presetId)) {
        selectColor(item.swatch, {});
    }
}

void SwatchGrid::mousePressEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return QWidget::mousePressEvent(event);
    const auto pos = event->position().toPoint();
    const auto item = itemAt(pos);
    pressPoint_ = pos;
    pressedSwatch_ = -1;
    dragging_ = false;
    if (item.group >= 0) {
        const auto id = groups_.at(item.group).id;
        if (pos.x() < item.rect.left() + 32 && event->modifiers() == Qt::NoModifier) {
            emit groupDisclosureRequested(id);
        } else if (event->modifiers() != Qt::NoModifier || !selectedGroups_.contains(id)) {
            selectGroup(id, event->modifiers());
        }
        return;
    }
    const int index = item.swatch;
    if (index < 0) {
        if (!compact_ && search_.isEmpty()) emit newSwatchRequested();
        return;
    }
    if (event->modifiers().testFlag(Qt::AltModifier)) {
        removeSwatch(index);
        return;
    }
    pressedSwatch_ = index;
    if (event->modifiers() != Qt::NoModifier || !selectedSwatches().contains(swatches_.at(index).presetId)) {
        selectColor(index, event->modifiers());
    }
}

void SwatchGrid::mouseReleaseEvent(QMouseEvent* event)
{
    if (event->button() != Qt::LeftButton) return QWidget::mouseReleaseEvent(event);
    const int index = indexAt(event->position().toPoint());
    if (!dragging_ && index >= 0 && pressedSwatch_ == index) {
        const QColor color = swatches_.at(index).color;
        if (event->modifiers().testFlag(Qt::ControlModifier)) emit backgroundPicked(color);
        else if (!event->modifiers().testFlag(Qt::ShiftModifier)) {
            selectColor(index, {});
            emit foregroundPicked(color);
        }
    }
    pressedSwatch_ = -1;
    dragging_ = false;
}

void SwatchGrid::mouseDoubleClickEvent(QMouseEvent* event)
{
    const auto item = itemAt(event->position().toPoint());
    if (event->button() == Qt::LeftButton && event->modifiers() == Qt::NoModifier) {
        if (item.swatch >= 0) {
            emit renameSwatchRequested(item.swatch);
            return;
        }
        if (item.group >= 0 && event->position().x() >= item.rect.left() + 32) {
            emit groupRenameRequested(groups_.at(item.group).id);
            return;
        }
    }
    QWidget::mouseDoubleClickEvent(event);
}

void SwatchGrid::mouseMoveEvent(QMouseEvent* event)
{
    const auto pos = event->position().toPoint();
    if (!(event->buttons() & Qt::LeftButton) || dragging_ || compact_
        || (pos - pressPoint_).manhattanLength() < QApplication::startDragDistance()) return;
    const auto origin = itemAt(pressPoint_);
    if (origin.swatch < 0 && (origin.group < 0 || pressPoint_.x() < origin.rect.left() + 32)) return;
    if (selectedSwatches().isEmpty() && selectedGroups_.isEmpty()) return;
    dragging_ = true;
    auto* drag = new QDrag(this);
    auto* mime = new QMimeData;
    mime->setData(kSwatchDrag, QByteArrayLiteral("1"));
    const bool colorDrag = origin.swatch >= 0 && selectedSwatches().size() == 1 && selectedGroups_.isEmpty();
    if (colorDrag) mime->setColorData(swatches_.at(origin.swatch).color);
    drag->setMimeData(mime);
    drag->exec(colorDrag ? Qt::MoveAction | Qt::CopyAction : Qt::DropActions(Qt::MoveAction), Qt::MoveAction);
    drag->deleteLater();
}

void SwatchGrid::dragEnterEvent(QDragEnterEvent* event)
{
    if (event->source() == this && event->mimeData()->hasFormat(kSwatchDrag)) event->acceptProposedAction();
}

void SwatchGrid::dragMoveEvent(QDragMoveEvent* event)
{
    if (event->source() == this) event->acceptProposedAction();
}

void SwatchGrid::dropEvent(QDropEvent* event)
{
    if (event->source() != this) return;
    const auto item = itemAt(event->position().toPoint());
    if (item.group >= 0) {
        const auto group = groups_.at(item.group);
        if (event->position().y() - item.rect.top() <= 4) emit moveRequested(group.parent, 0, group.id);
        else emit moveRequested(group.id, 0, {});
    } else if (item.swatch >= 0) {
        const auto swatch = swatches_.at(item.swatch);
        emit moveRequested(swatch.group, swatch.presetId, {});
    } else {
        emit moveRequested({}, 0, {});
    }
    event->acceptProposedAction();
}

bool SwatchGrid::event(QEvent* event)
{
    if (event->type() == QEvent::ToolTip) {
        auto* help = static_cast<QHelpEvent*>(event);
        const int index = indexAt(help->pos());
        const auto group = itemAt(help->pos()).group;
        if (index >= 0 || group >= 0) {
            QToolTip::showText(help->globalPos(),
                index >= 0 ? swatches_.at(index).name : groups_.at(group).name, this);
        } else {
            QToolTip::hideText();
            event->ignore();
        }
        return true;
    }
    return QWidget::event(event);
}

} // namespace pictura
