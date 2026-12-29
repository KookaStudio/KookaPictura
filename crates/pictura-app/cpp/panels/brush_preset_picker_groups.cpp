#include "brush_preset_picker.h"

#include "../dialogs.h"
#include "../preset_store.h"
#include "brush_picker_sections.h"

#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QScrollBar>

#include <algorithm>

namespace pictura {
namespace {

QString menuText(QString name) { return name.replace(QLatin1Char('&'), QStringLiteral("&&")); }

} // namespace

void BrushPresetPicker::buildGroupEditing()
{
    grid_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(grid_, &QWidget::customContextMenuRequested, this, &BrushPresetPicker::showGridMenu);
    grid_->brushesDropped = [this](const QList<int>& rows, const QString& section) {
        moveSelectedBrushes(rows, section);
    };
    grid_->groupDropped = [this](const QString& group, const QString& section) {
        moveBrushGroup(group, section);
    };
}

void BrushPresetPicker::showGridMenu(const QPoint& pos)
{
    const auto* item = grid_->itemAt(pos);
    const QString group = item ? item->data(BrushSectionGrid::kSectionRole).toString() : QString();
    if (!item || group == recentBrushSection()) {
        return;
    }
    const auto& library = PresetStore::current().rows(PresetType::Brushes);
    auto* menu = new QMenu(this);
    menu->setObjectName(QStringLiteral("brushPickerContextMenu"));
    menu->setAttribute(Qt::WA_DeleteOnClose);
    if (!group.isEmpty()) {
        const auto names = brushGroupNames(library);
        const auto index = names.indexOf(group);
        menu->addAction(tr("Rename Group\u2026"), this, [this, group] { renameBrushGroup(group); });
        const auto addMove = [&](const QString& text, qsizetype target) {
            const QString onto = names.value(target);
            auto* action = menu->addAction(text, this, [this, group, onto] { moveBrushGroup(group, onto); });
            action->setEnabled(!onto.isEmpty());
        };
        addMove(tr("Move Group Up"), index - 1);
        addMove(tr("Move Group Down"), index + 1);
    } else {
        const auto rows = grid_->selectedRows();
        auto* move = menu->addMenu(tr("Move to Group"));
        move->setObjectName(QStringLiteral("brushPickerMoveMenu"));
        for (const QString& name : brushGroupTargets(library)) {
            auto* action = move->addAction(menuText(name), this,
                                           [this, rows, name] { moveSelectedBrushes(rows, name); });
            action->setEnabled(std::any_of(rows.cbegin(), rows.cend(), [&](int row) {
                return brushSectionName(library.at(row)) != name;
            }));
        }
        menu->addAction(tr("New Brush Group\u2026"), this, [this] { newBrushGroup(); });
        menu->addSeparator();
        menu->addAction(tr("Rename Brush\u2026"), this, [this] { renameBrush(); })
            ->setEnabled(rows.size() == 1);
        menu->addAction(tr("Delete Brush\u2026"), this, [this] { deleteBrush(); })
            ->setEnabled(rows.size() == 1);
    }
    menu->popup(grid_->viewport()->mapToGlobal(pos));
}

QString BrushPresetPicker::askGroupName(const QString& title, const QString& current)
{
    QInputDialog dialog(window());
    dialog.setObjectName(QStringLiteral("brushGroupDialog"));
    dialog.setWindowTitle(title);
    dialog.setLabelText(tr("Name:"));
    dialog.setTextValue(current.isEmpty() ? tr("Brush Group") : current);
    if (runDialog(dialog, window()) != QDialog::Accepted) {
        return {};
    }
    const QString name = dialog.textValue().trimmed();
    if (name.isEmpty() || name == current) {
        return {};
    }
    auto taken = brushGroupTargets(PresetStore::current().rows(PresetType::Brushes));
    taken.push_back(recentBrushSection());
    taken.removeAll(current);
    if (taken.contains(name, Qt::CaseInsensitive)) {
        QMessageBox::warning(window(), title, tr("There is already a group named \"%1\".").arg(name));
        return {};
    }
    return name;
}

void BrushPresetPicker::newBrushGroup()
{
    const auto rows = grid_->selectedRows();
    if (rows.isEmpty()) {
        return;
    }
    const QString name = askGroupName(tr("New Brush Group"), {});
    if (name.isEmpty()) {
        return;
    }
    collapsedSections_.remove(name);
    if (!commitGroups(moveBrushes(PresetStore::current().rows(PresetType::Brushes), rows, name))) {
        return;
    }
    for (int i = 0; i < grid_->count(); ++i) {
        if (grid_->item(i)->data(BrushSectionGrid::kSectionRole).toString() == name) {
            grid_->scrollToItem(grid_->item(i), QAbstractItemView::PositionAtTop);
        }
    }
}

void BrushPresetPicker::renameBrushGroup(const QString& group)
{
    const QString name = askGroupName(tr("Rename Brush Group"), group);
    if (name.isEmpty()) {
        return;
    }
    const auto collapsed = collapsedSections_;
    if (collapsedSections_.remove(group)) {
        collapsedSections_.insert(name);
    }
    if (!commitGroups(renameGroup(PresetStore::current().rows(PresetType::Brushes), group, name))) {
        collapsedSections_ = collapsed;
    }
}

void BrushPresetPicker::moveSelectedBrushes(const QList<int>& rows, const QString& group)
{
    const auto& library = PresetStore::current().rows(PresetType::Brushes);
    if (std::any_of(rows.cbegin(), rows.cend(), [&](int row) {
            return row >= 0 && row < library.size() && brushSectionName(library.at(row)) != group;
        })) {
        commitGroups(moveBrushes(library, rows, group));
    }
}

void BrushPresetPicker::moveBrushGroup(const QString& group, const QString& onto)
{
    if (group != onto) {
        commitGroups(moveGroup(PresetStore::current().rows(PresetType::Brushes), group, onto));
    }
}

bool BrushPresetPicker::commitGroups(std::optional<PresetRows> rows)
{
    auto& store = PresetStore::current();
    const int oldCurrent = currentIndex_;
    const auto oldRecent = recentRows_;
    const int scroll = grid_->verticalScrollBar()->value();
    QString error;
    if (rows) {
        // The edit reorders the library, so follow the brushes by their ids.
        const auto& before = store.rows(PresetType::Brushes);
        const auto moved = [&](int index) {
            const auto found = std::find_if(rows->cbegin(), rows->cend(), [&](const PresetRow& row) {
                return row.id == before.at(index).id;
            });
            return int(found - rows->cbegin());
        };
        currentIndex_ = oldCurrent < 0 || oldCurrent >= before.size() ? -1 : moved(oldCurrent);
        recentRows_.removeIf([&](int index) { return index < 0 || index >= before.size(); });
        std::transform(recentRows_.cbegin(), recentRows_.cend(), recentRows_.begin(), moved);
        if (store.replace(PresetType::Brushes, std::move(*rows), &error)) {
            grid_->doItemsLayout();
            grid_->verticalScrollBar()->setValue(scroll);
            return true;
        }
    }
    currentIndex_ = oldCurrent;
    recentRows_ = oldRecent;
    QMessageBox::warning(window(), tr("Brush Groups"),
                         error.isEmpty() ? tr("Could not change the brush groups.") : error);
    return false;
}

} // namespace pictura
