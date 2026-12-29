#include "brush_picker_sections.h"

#include "brush_preset_picker.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDataStream>
#include <QtCore/QIODevice>
#include <QtCore/QMimeData>
#include <QtGui/QDrag>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QFontMetrics>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QApplication>

#include <algorithm>
#include <array>

namespace pictura {
namespace {

QString label(const char* text) { return QCoreApplication::translate("BrushPresetPicker", text); }

const QString kDragType = QStringLiteral("application/x-pictura-brushes");

std::array<QString, 4> families()
{
    return {label("General Brushes"), label("Dry Media Brushes"), label("Wet Media Brushes"),
            label("Special Effects Brushes")};
}

int familyOf(const QString& name)
{
    const auto any = [&name](std::initializer_list<const char*> words) {
        return std::any_of(words.begin(), words.end(),
                           [&name](const char* word) { return name.contains(QLatin1String(word)); });
    };
    if (any({"Charcoal", "Chalk", "Pencil"})) {
        return 1;
    }
    if (any({"Bristle", "Paintbrush", "Rough Round"})) {
        return 2;
    }
    return any({"Spatter", "Star", "Grass", "Leaves"}) ? 3 : 0;
}

bool inDefaultFamily(const PresetRow& row)
{
    return row.values.value(QStringLiteral("index")).toInt(-1) >= 0
        && row.values.value(brushGroupKey).toString().isEmpty();
}

QString defaultSection(const PresetRow& row)
{
    static const QStringList builtIns = BrushPresetPicker::builtInNames();
    const int index = row.values.value(QStringLiteral("index")).toInt(-1);
    return index >= 0 && index < builtIns.size()
        ? families().at(size_t(familyOf(builtIns.at(index))))
        : label("My Brushes");
}

// The library sorted by `groups`. Its order then decides the display order, so
// brushes in a default family get that family as their group.
std::optional<PresetRows> arrange(const PresetRows& rows, const QStringList& groups)
{
    PresetRows sorted;
    sorted.reserve(rows.size());
    for (const QString& group : groups) {
        for (const PresetRow& row : rows) {
            if (brushSectionName(row) != group) {
                continue;
            }
            sorted.push_back(row);
            if (inDefaultFamily(row) && !setBrushGroup(sorted.back(), group)) {
                return std::nullopt;
            }
        }
    }
    return sorted;
}

} // namespace

BrushSectionGrid::BrushSectionGrid(QWidget* parent) : QListWidget(parent)
{
    setViewMode(QListView::IconMode);
    setMovement(QListView::Static);
    setResizeMode(QListView::Adjust);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    // A static icon view turns dragging off, so this follows it.
    setDragDropMode(QAbstractItemView::DragDrop);
    viewport()->setAcceptDrops(true);
}

QList<int> BrushSectionGrid::selectedRows() const
{
    QList<int> rows;
    for (int i = 0; i < count(); ++i) {
        if (item(i)->isSelected() && item(i)->data(Qt::UserRole).toInt() >= 0) {
            rows.push_back(item(i)->data(Qt::UserRole).toInt());
        }
    }
    return rows;
}

QString BrushSectionGrid::sectionAt(const QPoint& pos) const
{
    QString section;
    for (int i = 0; i < count() && visualItemRect(item(i)).top() <= pos.y(); ++i) {
        const auto header = item(i)->data(kSectionRole);
        if (!header.isNull()) {
            section = header.toString();
        }
    }
    return section == recentBrushSection() ? QString() : section;
}

void BrushSectionGrid::markDropSection(const QString& section)
{
    for (int i = 0; i < count(); ++i) {
        const auto header = item(i)->data(kSectionRole);
        if (!header.isNull()) {
            const bool marked = !section.isEmpty() && header.toString() == section;
            item(i)->setBackground(marked ? palette().brush(QPalette::Highlight) : QBrush());
        }
    }
}

void BrushSectionGrid::mousePressEvent(QMouseEvent* event)
{
    pressedAt_ = event->position().toPoint();
    const auto* pressed = itemAt(pressedAt_);
    pressedGroup_ = pressed ? pressed->data(kSectionRole).toString() : QString();
    QListWidget::mousePressEvent(event);
}

void BrushSectionGrid::mouseMoveEvent(QMouseEvent* event)
{
    if (pressedGroup_.isEmpty() || !(event->buttons() & Qt::LeftButton)) {
        QListWidget::mouseMoveEvent(event);
        return;
    }
    // The view would start a rubber band from a header, which is not selectable.
    if ((event->position().toPoint() - pressedAt_).manhattanLength()
        >= QApplication::startDragDistance()) {
        startDrag(Qt::MoveAction);
        pressedGroup_.clear();
    }
}

void BrushSectionGrid::startDrag(Qt::DropActions)
{
    const auto rows = pressedGroup_.isEmpty() ? selectedRows() : QList<int>{};
    if ((rows.isEmpty() && pressedGroup_.isEmpty()) || pressedGroup_ == recentBrushSection()) {
        return;
    }
    QByteArray bytes;
    QDataStream stream(&bytes, QIODevice::WriteOnly);
    stream << rows << pressedGroup_;
    auto* data = new QMimeData;
    data->setData(kDragType, bytes);
    auto* drag = new QDrag(this);
    drag->setMimeData(data);
    if (const auto* item = currentItem()) {
        drag->setPixmap(viewport()->grab(visualItemRect(item)));
    }
    drag->exec(Qt::MoveAction);
    markDropSection({});
}

void BrushSectionGrid::dragEnterEvent(QDragEnterEvent* event)
{
    event->setAccepted(event->mimeData()->hasFormat(kDragType));
}

void BrushSectionGrid::dragMoveEvent(QDragMoveEvent* event)
{
    const QPoint pos = event->position().toPoint();
    if (!viewport()->rect().adjusted(0, autoScrollMargin(), 0, -autoScrollMargin()).contains(pos)) {
        startAutoScroll();
    }
    const QString section = event->mimeData()->hasFormat(kDragType) ? sectionAt(pos) : QString();
    markDropSection(section);
    event->setAccepted(!section.isEmpty());
}

void BrushSectionGrid::dragLeaveEvent(QDragLeaveEvent*)
{
    stopAutoScroll();
    markDropSection({});
}

void BrushSectionGrid::dropEvent(QDropEvent* event)
{
    stopAutoScroll();
    markDropSection({});
    const QString section = sectionAt(event->position().toPoint());
    if (section.isEmpty() || !event->mimeData()->hasFormat(kDragType)) {
        event->ignore();
        return;
    }
    QList<int> rows;
    QString group;
    QDataStream stream(event->mimeData()->data(kDragType));
    stream >> rows >> group;
    event->acceptProposedAction();
    QMetaObject::invokeMethod(this, [this, rows, group, section] {
        if (!group.isEmpty()) {
            groupDropped(group, section);
        } else {
            brushesDropped(rows, section);
        }
    }, Qt::QueuedConnection);
}

QSize BrushSectionGrid::headerSize() const
{
    return {viewport()->width() - 1, fontMetrics().height() + 8};
}

void BrushSectionGrid::addHeader(const QString& section, bool collapsed)
{
    const QString arrow = collapsed ? QStringLiteral("\u25b8 ") : QStringLiteral("\u25be ");
    auto* item = new QListWidgetItem(arrow + section, this);
    item->setData(Qt::UserRole, -1);
    item->setData(kSectionRole, section);
    item->setData(Qt::AccessibleDescriptionRole, collapsed ? label("Collapsed") : label("Expanded"));
    item->setToolTip(collapsed ? label("Show this section") : label("Hide this section"));
    item->setFlags(Qt::ItemIsEnabled);
    item->setTextAlignment(Qt::AlignLeft | Qt::AlignVCenter);
    QFont bold = font();
    bold.setBold(true);
    item->setFont(bold);
    item->setSizeHint(headerSize());
}

void BrushSectionGrid::resizeEvent(QResizeEvent* event)
{
    // A header as wide as the view keeps its row to itself.
    for (int i = 0; i < count(); ++i) {
        if (!item(i)->data(kSectionRole).isNull()) {
            item(i)->setSizeHint(headerSize());
        }
    }
    QListWidget::resizeEvent(event);
}

QString recentBrushSection() { return label("Recent Brushes"); }

QString brushSectionName(const PresetRow& row)
{
    const QString group = row.values.value(brushGroupKey).toString();
    if (group.isEmpty()) {
        return defaultSection(row);
    }
    // An imported file may carry the name of the recent section.
    return group == recentBrushSection() ? label("%1 2").arg(group) : group;
}

QList<BrushSection> brushSections(const QList<PresetRow>& rows, const QList<int>& recent,
                                  const QString& needle)
{
    QList<BrushSection> sections;
    if (!recent.isEmpty()) {
        sections.push_back({recentBrushSection(), {}});
        for (const int index : recent) {
            if (index >= 0 && index < rows.size()) {
                sections.first().rows.push_back(index);
            }
        }
    }
    const auto first = sections.size();
    // A family leads until a group edit gives the library its own order.
    QStringList order;
    QStringList leading;
    for (const PresetRow& row : rows) {
        const QString name = brushSectionName(row);
        if (!order.contains(name)) {
            order.push_back(name);
            if (inDefaultFamily(row)) {
                leading.push_back(name);
            }
        }
    }
    for (const QString& family : families()) {
        if (leading.contains(family)) {
            sections.push_back({family, {}});
        }
    }
    for (const QString& name : order) {
        if (!leading.contains(name)) {
            sections.push_back({name, {}});
        }
    }
    for (int i = 0; i < rows.size(); ++i) {
        const QString name = brushSectionName(rows.at(i));
        if ((!needle.isEmpty() && !rows.at(i).name.contains(needle, Qt::CaseInsensitive)
             && !name.contains(needle, Qt::CaseInsensitive))
            || recent.contains(i)) {
            continue;
        }
        const auto found = std::find_if(sections.begin() + first, sections.end(),
                                        [&name](const auto& section) { return section.name == name; });
        found->rows.push_back(i);
    }
    sections.removeIf([](const BrushSection& section) { return section.rows.isEmpty(); });
    return sections;
}

QStringList brushGroupNames(const PresetRows& rows)
{
    QStringList names;
    for (const auto& section : brushSections(rows, {}, {})) {
        names.push_back(section.name);
    }
    return names;
}

QStringList brushGroupTargets(const PresetRows& rows)
{
    QStringList names = brushGroupNames(rows);
    for (const QString& family : families()) {
        names.push_back(family);
    }
    names.push_back(label("My Brushes"));
    names.removeDuplicates();
    return names;
}

std::optional<PresetRows> moveBrushes(PresetRows rows, const QList<int>& moved, const QString& group)
{
    QStringList names = brushGroupNames(rows);
    if (!names.contains(group)) {
        names.push_back(group);
    }
    PresetRows kept;
    PresetRows arrivals;
    for (int i = 0; i < rows.size(); ++i) {
        PresetRow& row = rows[i];
        if (!moved.contains(i) || brushSectionName(row) == group) {
            kept.push_back(std::move(row));
            continue;
        }
        if (!setBrushGroup(row, defaultSection(row) == group ? QString() : group)) {
            return std::nullopt;
        }
        arrivals.push_back(std::move(row));
    }
    // A group shows where its first brush is, so taking that brush away would
    // move the group; sort the library by the order from before the move.
    return arrange(kept + arrivals, names);
}

std::optional<PresetRows> renameGroup(PresetRows rows, const QString& group, const QString& name)
{
    // Fix the order first: a renamed family no longer leads by itself.
    auto sorted = arrange(rows, brushGroupNames(rows));
    if (!sorted) {
        return std::nullopt;
    }
    for (PresetRow& row : *sorted) {
        if (brushSectionName(row) == group && !setBrushGroup(row, name)) {
            return std::nullopt;
        }
    }
    return sorted;
}

std::optional<PresetRows> moveGroup(PresetRows rows, const QString& group, const QString& onto)
{
    QStringList names = brushGroupNames(rows);
    const auto from = names.indexOf(group);
    const auto to = names.indexOf(onto);
    if (from < 0 || to < 0) {
        return std::nullopt;
    }
    names.move(from, to);
    return arrange(rows, names);
}

} // namespace pictura
