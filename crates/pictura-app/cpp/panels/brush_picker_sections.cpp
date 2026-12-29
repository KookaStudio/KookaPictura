#include "brush_picker_sections.h"

#include "../preset_store.h"
#include "brush_preset_picker.h"

#include <QtCore/QCoreApplication>
#include <QtGui/QFontMetrics>

#include <algorithm>
#include <array>

namespace pictura {
namespace {

QString label(const char* text) { return QCoreApplication::translate("BrushPresetPicker", text); }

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

} // namespace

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

QString brushSectionName(const PresetRow& row)
{
    static const QStringList builtIns = BrushPresetPicker::builtInNames();
    const int index = row.values.value(QStringLiteral("index")).toInt(-1);
    if (index >= 0 && index < builtIns.size()) {
        return families().at(size_t(familyOf(builtIns.at(index))));
    }
    const QString group = row.values.value(brushGroupKey).toString();
    return group.isEmpty() ? label("My Brushes") : group;
}

QList<BrushSection> brushSections(const QList<PresetRow>& rows, const QList<int>& recent,
                                  const QString& needle)
{
    QList<BrushSection> sections;
    if (!recent.isEmpty()) {
        sections.push_back({label("Recent Brushes"), {}});
        for (const int index : recent) {
            if (index >= 0 && index < rows.size()) {
                sections.first().rows.push_back(index);
            }
        }
    }
    const auto first = sections.size();
    for (const QString& family : families()) {
        sections.push_back({family, {}});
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
        if (found == sections.end()) {
            sections.push_back({name, {i}});
        } else {
            found->rows.push_back(i);
        }
    }
    sections.removeIf([](const BrushSection& section) { return section.rows.isEmpty(); });
    return sections;
}

} // namespace pictura
