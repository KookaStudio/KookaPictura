#include "swatches_panel.h"

#include "color_panel.h"
#include "icons.h"
#include "preset_manager.h"
#include "preset_store.h"
#include "session.h"

#include <QtCore/QTimer>
#include <QtCore/QHash>
#include <QtCore/QUuid>
#include <QtCore/QFileInfo>
#include <QtCore/QScopedValueRollback>
#include <QtGui/QAction>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <array>

namespace pictura {

namespace {

using DisplayMode = SwatchGrid::DisplayMode;
constexpr int maxRecentColors = 14;

constexpr std::array<const char*, 6> kDisplayActions{
    "swatches.display.text",
    "swatches.display.smallThumbnail",
    "swatches.display.largeThumbnail",
    "swatches.display.smallList",
    "swatches.display.largeList",
    "swatches.display.tinyThumbnail",
};

int displayIndex(const QString& action)
{
    const auto found = std::find_if(kDisplayActions.cbegin(), kDisplayActions.cend(),
                                   [&action](const char* id) { return action == QLatin1String(id); });
    return found == kDisplayActions.cend() ? -1 : int(found - kDisplayActions.cbegin());
}

} // namespace

SwatchesPanel::SwatchesPanel(ColorState* state, QWidget* parent)
    : QWidget(parent)
    , state_(state)
{
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);
    root->setSpacing(0);

    const auto session = loadSession();
    search_ = new QLineEdit(this);
    search_->setObjectName(QStringLiteral("swatchesSearch"));
    search_->setPlaceholderText(tr("Search Swatches"));
    search_->setAccessibleName(tr("Search Swatches"));
    search_->setClearButtonEnabled(true);
    search_->setVisible(session.swatchesShowSearch);
    root->addWidget(search_);

    recentStrip_ = new QScrollArea(this);
    recentStrip_->setObjectName(QStringLiteral("swatchesRecents"));
    recentStrip_->setAccessibleName(tr("Recent colors"));
    recentStrip_->setFrameShape(QFrame::NoFrame);
    recentStrip_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    recentStrip_->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    recents_ = new SwatchGrid(recentStrip_);
    recents_->setObjectName(QStringLiteral("recentSwatchGrid"));
    recents_->setCompact(true);
    recents_->setDisplayMode(DisplayMode::SmallThumbnail);
    recents_->setFixedHeight(22);
    recentStrip_->setWidget(recents_);
    recentStrip_->setFixedHeight(22);
    recentStrip_->setVisible(session.swatchesShowRecents);
    root->addWidget(recentStrip_);
    for (const auto& entry : session.swatchesRecents) {
        const QColor color(entry.toString());
        if (color.isValid()) recentColors_.push_back(color);
        if (recentColors_.size() == maxRecentColors) break;
    }
    refreshRecents();

    grid_ = new SwatchGrid(this);
    grid_->setDisplayMode(DisplayMode(qBound(0, session.swatchesDisplayMode, int(DisplayMode::TinyThumbnail))));
    connect(search_, &QLineEdit::textChanged, grid_, &SwatchGrid::setSearch);
    connect(recents_, &SwatchGrid::foregroundPicked, grid_, &SwatchGrid::foregroundPicked);
    auto* scroll = new QScrollArea(this);
    scroll->setObjectName(QStringLiteral("swatchScroll"));
    scroll->setWidget(grid_);
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setAlignment(Qt::AlignTop | Qt::AlignLeft);
    root->addWidget(scroll, 1);

    auto* footer = new QWidget(this);
    footer->setObjectName(QStringLiteral("panelFooter"));
    auto* footerLayout = new QHBoxLayout(footer);
    footerLayout->setContentsMargins(4, 2, 4, 2);
    footerLayout->setSpacing(2);
    footerLayout->addStretch(1);

    const auto makeButton = [&](const QString& name, const QString& assetId, const QString& tip) {
        auto* button = new QToolButton(footer);
        button->setObjectName(name);
        button->setIcon(pictura::icon(assetId));
        button->setIconSize(QSize(16, 16));
        button->setToolTip(tip);
        button->setAutoRaise(true);
        footerLayout->addWidget(button);
        return button;
    };
    auto* groupButton = makeButton(QStringLiteral("swatchesNewGroup"), QStringLiteral("layers.group"),
                                   tr("Create a swatch group"));
    groupButton->setEnabled(false);
    auto* newButton = makeButton(QStringLiteral("swatchesNew"), QStringLiteral("layers.newLayer"),
                                 tr("Create a new swatch from the foreground color"));
    deleteButton_ = makeButton(QStringLiteral("swatchesDelete"), QStringLiteral("layers.delete"),
                               tr("Delete selected swatches or groups"));
    root->addWidget(footer);

    connect(groupButton, &QToolButton::clicked, this, &SwatchesPanel::createGroup);
    connect(newButton, &QToolButton::clicked, this, [this] {
        createSwatchPreset(QApplication::keyboardModifiers().testFlag(Qt::AltModifier));
    });
    connect(deleteButton_, &QToolButton::clicked, this, &SwatchesPanel::deleteCurrentSwatch);
    connect(grid_, &SwatchGrid::newSwatchRequested, this,
            &SwatchesPanel::addSwatchFromForeground);
    connect(grid_, &SwatchGrid::renameSwatchRequested, this, &SwatchesPanel::renameSwatch);
    connect(grid_, &SwatchGrid::groupDisclosureRequested, this, &SwatchesPanel::toggleGroup);
    connect(grid_, &SwatchGrid::groupRenameRequested, this, &SwatchesPanel::renameGroup);
    connect(grid_, &SwatchGrid::moveRequested, this, &SwatchesPanel::moveSelection);
    const auto updateDelete = [this] { deleteButton_->setEnabled(selectionSize() > 0); };
    connect(grid_, &SwatchGrid::currentChanged, this, updateDelete);
    connect(grid_, &SwatchGrid::selectionChanged, this, updateDelete);
    updateDelete();

    if (state_) {
        connect(grid_, &SwatchGrid::foregroundPicked, state_, &ColorState::setForeground);
        connect(grid_, &SwatchGrid::backgroundPicked, state_, &ColorState::setBackground);
        auto* recordRecent = new QTimer(this);
        recordRecent->setInterval(160);
        recordRecent->setSingleShot(true);
        connect(state_, &ColorState::foregroundChanged, recordRecent, [recordRecent] { recordRecent->start(); });
        connect(recordRecent, &QTimer::timeout, this, [this] { rememberColor(state_->foreground()); });
        connect(grid_, &SwatchGrid::foregroundPicked, this, &SwatchesPanel::rememberColor);
    }

    grid_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(grid_, &QWidget::customContextMenuRequested, this, &SwatchesPanel::showContextMenu);
}

void SwatchesPanel::addSwatchFromForeground()
{
    const QColor color = state_ ? state_->foreground() : QColor(Qt::black);
    const auto selected = grid_->selectedGroups();
    const QString group = selected.size() == 1 ? *selected.cbegin() : QString{};
    rememberColor(color);
    grid_->addSwatch({color, grid_->nextSwatchName(), 0, group});
}

int SwatchesPanel::selectionSize() const
{
    if (!presets_) return grid_->current() >= 0 ? 1 : 0;
    return int(grid_->selectedSwatches().size() + grid_->selectedGroups().size());
}

bool SwatchesPanel::writeLibrary(PresetRows rows, SwatchGroups groups)
{
    QString error;
    if (presets_->replaceSwatches(std::move(rows), std::move(groups), &error)) return true;
    QMessageBox::warning(this, tr("Swatches"), error);
    return false;
}

void SwatchesPanel::deleteCurrentSwatch()
{
    if (!presets_) {
        grid_->removeSwatch(grid_->current());
        return;
    }
    const auto selected = grid_->selectedSwatches();
    auto deleted = grid_->selectedGroups();
    if (selected.isEmpty() && deleted.isEmpty()) return;
    auto groups = presets_->swatchGroups();
    QHash<QString, QString> parents;
    for (const auto& group : groups) parents.insert(group.id, group.parent);
    for (const auto& group : groups) {
        for (auto parent = group.parent; !parent.isEmpty(); parent = parents.value(parent)) {
            if (deleted.contains(parent)) {
                deleted.insert(group.id);
                break;
            }
        }
    }
    groups.removeIf([&](const auto& group) { return deleted.contains(group.id); });
    auto rows = presets_->rows(PresetType::Swatches);
    rows.removeIf([&](const auto& row) {
        return selected.contains(row.id) || deleted.contains(row.values.value(swatchGroupKey).toString());
    });
    writeLibrary(std::move(rows), std::move(groups));
}

void SwatchesPanel::resetSwatches()
{
    if (!presets_) {
        grid_->setSwatches(SwatchGrid::defaultSwatches());
        return;
    }
    QString error;
    if (!presets_->reset(PresetType::Swatches, false, &error)) QMessageBox::warning(this, tr("Swatches"), error);
}

void SwatchesPanel::attachPresetStore(PresetStore& store)
{
    presets_ = &store;
    findChild<QToolButton*>(QStringLiteral("swatchesNewGroup"))->setEnabled(true);
    refreshPresetGrid();
    connect(&store, &PresetStore::changed, this, [this](int type) {
        if (type == int(PresetType::Swatches) && !updatingPresets_) {
            refreshPresetGrid();
        }
    });
    connect(grid_, &SwatchGrid::countChanged, this, [this] {
        if (updatingPresets_) {
            return;
        }
        const QScopedValueRollback guard(updatingPresets_, true);
        auto prior = presets_->rows(PresetType::Swatches);
        auto groups = presets_->swatchGroups();
        bool disclosedGroup = false;
        PresetRows rows;
        for (const auto& swatch : grid_->swatches()) {
            const auto it = std::find_if(prior.begin(), prior.end(), [&](const auto& entry) {
                return swatch.presetId != 0 && entry.id == swatch.presetId;
            });
            if (it == prior.end()) {
                auto row = makeSwatchPreset(swatch.name, swatch.color);
                if (!swatch.group.isEmpty()) {
                    row.values.insert(swatchGroupKey, swatch.group);
                    const auto group = std::find_if(groups.begin(), groups.end(), [&](const auto& entry) {
                        return entry.id == swatch.group;
                    });
                    if (group != groups.end() && !group->expanded) {
                        group->expanded = true;
                        disclosedGroup = true;
                    }
                }
                rows.push_back(std::move(row));
            } else {
                rows.push_back(*it);
                prior.erase(it);
            }
        }
        QString error;
        if (!presets_->replaceSwatches(std::move(rows), std::move(groups), &error)) {
            refreshPresetGrid();
            QMessageBox::warning(this, tr("Swatches"), error);
        } else {
            QList<quint64> ids;
            for (const auto& row : presets_->rows(PresetType::Swatches)) ids.push_back(row.id);
            grid_->setPresetIds(ids);
            if (disclosedGroup) refreshPresetGrid();
        }
    });
}

void SwatchesPanel::refreshPresetGrid()
{
    const QScopedValueRollback guard(updatingPresets_, true);
    QList<Swatch> colors;
    for (const auto& row : presets_->rows(PresetType::Swatches)) {
        colors.push_back({row.color, row.name, row.id, row.values.value(swatchGroupKey).toString()});
    }
    grid_->setLibrary(std::move(colors), presets_->swatchGroups());
}

void SwatchesPanel::setDisplayMode(DisplayMode mode)
{
    if (grid_->displayMode() == mode) {
        return;
    }
    grid_->setDisplayMode(mode);
    auto session = loadSession();
    session.swatchesDisplayMode = int(mode);
    saveSession(session);
}

void SwatchesPanel::renameSwatch(int index)
{
    if (index < 0 || index >= grid_->swatches().size()) {
        return;
    }
    const Swatch selected = grid_->swatches().at(index);
    bool accepted = false;
    const QString name = QInputDialog::getText(this, tr("Rename Swatch"), tr("Name:"),
        QLineEdit::Normal, selected.name, &accepted).trimmed();
    if (!accepted || name.isEmpty() || name == selected.name) {
        return;
    }
    if (!presets_) {
        grid_->renameSwatch(index, name);
        return;
    }
    auto rows = presets_->rows(PresetType::Swatches);
    const auto row = std::find_if(rows.begin(), rows.end(), [&selected](const PresetRow& entry) {
        return selected.presetId != 0 && entry.id == selected.presetId;
    });
    if (row == rows.end()) {
        return;
    }
    row->name = name;
    QString error;
    if (!presets_->replace(PresetType::Swatches, std::move(rows), &error)) {
        QMessageBox::warning(this, tr("Swatches"), error);
    }
}

void SwatchesPanel::createSwatchPreset(bool bypassPrompt)
{
    if (!presets_ || bypassPrompt) {
        addSwatchFromForeground();
        return;
    }
    const QColor color = state_ ? state_->foreground() : QColor(Qt::black);
    bool accepted = false;
    const auto name = QInputDialog::getText(this, tr("New Swatch Preset"), tr("Name:"), QLineEdit::Normal,
                                          grid_->nextSwatchName(), &accepted).trimmed();
    if (!accepted || name.isEmpty()) return;
    const auto selected = grid_->selectedGroups();
    const QString group = selected.size() == 1 ? *selected.cbegin() : QString{};
    rememberColor(color);
    grid_->addSwatch({color, name, 0, group});
}

void SwatchesPanel::createGroup()
{
    if (!presets_) return;
    auto groups = presets_->swatchGroups();
    const auto selected = grid_->selectedGroups();
    const auto parent = selected.size() == 1 ? *selected.cbegin() : QString{};
    bool accepted = false;
    const auto name = QInputDialog::getText(this, tr("New Swatch Group"), tr("Name:"), QLineEdit::Normal,
                                          tr("Swatch Group"), &accepted).trimmed();
    if (!accepted || name.isEmpty()) return;
    groups = presets_->swatchGroups();
    if (!parent.isEmpty()) {
        const auto item = std::find_if(groups.begin(), groups.end(), [&](const auto& group) { return group.id == parent; });
        if (item == groups.end()) return;
        item->expanded = true;
    }
    const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    groups.push_back({id, parent, name, true});
    if (writeLibrary(presets_->rows(PresetType::Swatches), std::move(groups))) grid_->markGroup(id);
}

void SwatchesPanel::renameGroup(const QString& id)
{
    if (!presets_) return;
    auto groups = presets_->swatchGroups();
    auto item = std::find_if(groups.cbegin(), groups.cend(), [&](const auto& group) { return group.id == id; });
    if (item == groups.cend()) return;
    bool accepted = false;
    const auto name = QInputDialog::getText(this, tr("Rename Swatch Group"), tr("Name:"), QLineEdit::Normal,
                                          item->name, &accepted).trimmed();
    if (!accepted || name.isEmpty()) return;
    groups = presets_->swatchGroups();
    auto group = std::find_if(groups.begin(), groups.end(), [&](const auto& entry) { return entry.id == id; });
    if (group == groups.end() || group->name == name) return;
    group->name = name;
    writeLibrary(presets_->rows(PresetType::Swatches), std::move(groups));
}

void SwatchesPanel::toggleGroup(const QString& id)
{
    if (!presets_) return;
    auto groups = presets_->swatchGroups();
    auto item = std::find_if(groups.begin(), groups.end(), [&](const auto& group) { return group.id == id; });
    if (item == groups.end()) return;
    item->expanded = !item->expanded;
    writeLibrary(presets_->rows(PresetType::Swatches), std::move(groups));
}

void SwatchesPanel::moveSelection(const QString& parent, quint64 beforeColor, const QString& beforeGroup)
{
    if (!presets_) return;
    const auto selectedColors = grid_->selectedSwatches();
    const auto selectedGroups = grid_->selectedGroups();
    if (selectedColors.contains(beforeColor) || selectedGroups.contains(beforeGroup)) return;
    const auto& library = presets_->rows(PresetType::Swatches);
    const auto& catalog = presets_->swatchGroups();
    QHash<QString, QString> parents;
    for (const auto& group : catalog) parents.insert(group.id, group.parent);
    const auto selectedAncestor = [&](QString id) {
        for (; !id.isEmpty(); id = parents.value(id)) {
            if (selectedGroups.contains(id)) return true;
        }
        return false;
    };
    if (selectedAncestor(parent)) return;
    PresetRows rows;
    PresetRows movingRows;
    for (auto row : library) {
        if (selectedColors.contains(row.id) && !selectedAncestor(row.values.value(swatchGroupKey).toString())) {
            row.values.insert(swatchGroupKey, parent);
            movingRows.push_back(std::move(row));
        } else {
            rows.push_back(std::move(row));
        }
    }
    const auto row = std::find_if(rows.cbegin(), rows.cend(), [&](const auto& value) { return value.id == beforeColor; });
    qsizetype rowIndex = row - rows.cbegin();
    for (auto& value : movingRows) rows.insert(rowIndex++, std::move(value));

    SwatchGroups groups;
    SwatchGroups movingGroups;
    for (auto group : catalog) {
        if (selectedGroups.contains(group.id) && !selectedAncestor(group.parent)) {
            group.parent = parent;
            movingGroups.push_back(std::move(group));
        } else {
            groups.push_back(std::move(group));
        }
    }
    const auto group = std::find_if(groups.cbegin(), groups.cend(), [&](const auto& value) { return value.id == beforeGroup; });
    qsizetype groupIndex = group - groups.cbegin();
    for (auto& value : movingGroups) groups.insert(groupIndex++, std::move(value));
    for (auto& value : groups) {
        if (value.id == parent && beforeGroup.isEmpty()) value.expanded = true;
    }
    writeLibrary(std::move(rows), std::move(groups));
}

void SwatchesPanel::exportSelection(bool exchange)
{
    if (!presets_) return;
    const auto colors = grid_->selectedSwatches();
    const auto selectedGroups = grid_->selectedGroups();
    if (colors.isEmpty() && selectedGroups.isEmpty()) return;
    const auto selection = makeSwatchExport(presets_->rows(PresetType::Swatches),
                                            presets_->swatchGroups(), colors, selectedGroups);
    const QString suffix = exchange ? QStringLiteral(".ase") : QStringLiteral(".aco");
    if (selection.rows.isEmpty() && !exchange) return;
    auto path = QFileDialog::getSaveFileName(this, tr("Export Selected Swatches"),
        tr("Selected Swatches") + suffix, exchange ? tr("Adobe Swatch Exchange (*.ase)") : tr("Adobe Color Swatches (*.aco)"));
    if (path.isEmpty()) return;
    if (!path.endsWith(suffix, Qt::CaseInsensitive)) path += suffix;
    QString error;
    if (!saveSwatchLibrary(path, selection, &error)) QMessageBox::warning(this, tr("Swatches"), error);
}

void SwatchesPanel::refreshRecents()
{
    QList<Swatch> chips;
    for (const auto& color : recentColors_) chips.push_back({color, color.name()});
    recents_->setSwatches(std::move(chips));
    recents_->setFixedWidth(qMax(20, 4 + 18 * int(recentColors_.size())));
}

void SwatchesPanel::rememberColor(const QColor& color)
{
    if (!color.isValid()) return;
    const QColor rgb = color.toRgb();
    if (!recentColors_.isEmpty() && recentColors_.first() == rgb) return;
    recentColors_.removeAll(rgb);
    recentColors_.prepend(rgb);
    if (recentColors_.size() > maxRecentColors) recentColors_.removeLast();
    refreshRecents();
    auto session = loadSession();
    QJsonArray saved;
    for (const auto& recent : recentColors_) saved.append(recent.name(QColor::HexArgb));
    session.swatchesRecents = std::move(saved);
    saveSession(session);
}

void SwatchesPanel::setVisibility(bool search, bool visible)
{
    auto session = loadSession();
    if (search) {
        search_->setVisible(visible);
        session.swatchesShowSearch = visible;
        grid_->setSearch(visible ? search_->text() : QString{});
    } else {
        recentStrip_->setVisible(visible);
        session.swatchesShowRecents = visible;
    }
    saveSession(session);
}

void SwatchesPanel::runPresetCommand(const QString& action)
{
    if (const int index = displayIndex(action); index >= 0) {
        setDisplayMode(DisplayMode(index));
        return;
    }
    if (action == QLatin1String("swatches.showSearch")) {
        setVisibility(true, search_->isHidden());
        return;
    }
    if (action == QLatin1String("swatches.showRecents")) {
        setVisibility(false, recentStrip_->isHidden());
        return;
    }
    // The panel menu triggers this inside its popup loop. A dialog loop, and a
    // native file panel inside it, nested there left the menu button dead on
    // macOS once both closed (#1784); start once the menu has unwound.
    const bool bypassPrompt = QApplication::keyboardModifiers().testFlag(Qt::AltModifier);
    QTimer::singleShot(0, this, [this, action, bypassPrompt] {
        if (action == QLatin1String("swatches.new")) createSwatchPreset(bypassPrompt);
        else if (action == QLatin1String("swatches.newGroup")) createGroup();
        else if (action == QLatin1String("swatches.rename")) {
            if (grid_->selectedGroups().size() == 1) renameGroup(*grid_->selectedGroups().cbegin());
            else renameSwatch(grid_->current());
        } else if (action == QLatin1String("swatches.delete")) deleteCurrentSwatch();
        else if (action == QLatin1String("swatches.exportSelected")) exportSelection(false);
        else if (action == QLatin1String("swatches.exportExchange")) exportSelection(true);
        else if (presets_ && (action == QLatin1String("swatches.appendDefaults") || action == QLatin1String("swatches.legacy"))) {
            QString error;
            const bool ok = action == QLatin1String("swatches.legacy") ? presets_->appendLegacySwatches(&error)
                : presets_->reset(PresetType::Swatches, true, &error);
            if (!ok) QMessageBox::warning(this, tr("Swatches"), error);
        } else {
            openPresetManager(window(), PresetType::Swatches, action);
        }
    });
}

void SwatchesPanel::updatePanelMenu(QMenu* menu)
{
    for (QAction* action : menu->findChildren<QAction*>()) {
        const auto id = action->data().toString();
        const int index = displayIndex(id);
        if (index >= 0) action->setChecked(DisplayMode(index) == grid_->displayMode());
        else if (id == QLatin1String("swatches.showSearch")) action->setChecked(!search_->isHidden());
        else if (id == QLatin1String("swatches.showRecents")) action->setChecked(!recentStrip_->isHidden());
        else if (id == QLatin1String("swatches.rename")) action->setEnabled(selectionSize() == 1);
        else if (id == QLatin1String("swatches.delete") || id == QLatin1String("swatches.exportSelected")
                 || id == QLatin1String("swatches.exportExchange")) action->setEnabled(selectionSize() > 0);
    }

    for (QAction* action : menu->actions()) {
        if (action->property("swatchesLibrary").toBool()) {
            menu->removeAction(action);
            if (auto* submenu = action->menu()) {
                submenu->deleteLater();
            } else {
                action->deleteLater();
            }
        }
    }
    const auto files = discoveredPresetFiles(PresetType::Swatches);
    if (files.isEmpty()) return;
    QAction* before = nullptr;
    for (auto* action : menu->actions()) {
        if (action->data().toString() == QLatin1String("close")) {
            before = action;
            break;
        }
    }
    QAction* separator = menu->insertSeparator(before);
    separator->setProperty("swatchesLibrary", true);
    for (const QString& file : files) {
        auto* library = new QMenu(QFileInfo(file).completeBaseName(), menu);
        menu->insertMenu(before, library);
        library->menuAction()->setProperty("swatchesLibrary", true);
        library->addAction(tr("Append"), this,
                           [this, file] { runPresetCommand(QStringLiteral("append:") + file); });
        library->addAction(tr("Replace"), this,
                           [this, file] { runPresetCommand(QStringLiteral("replace:") + file); });
    }
}

void SwatchesPanel::showContextMenu(const QPoint& at)
{
    QMenu menu(this);
    menu.setObjectName(QStringLiteral("swatchesContextMenu"));
    const auto group = grid_->groupAt(at);
    const int target = grid_->indexAt(at);
    const bool itemMenu = target >= 0 || !group.isEmpty();
    grid_->selectAt(at);
    const auto command = [&](const QString& text, const QString& action) {
        return menu.addAction(text, this, [this, action] { runPresetCommand(action); });
    };

    if (itemMenu) {
        command(tr("Append Default Swatches…"), QStringLiteral("swatches.appendDefaults"))->setEnabled(presets_);
        command(tr("Import Swatches…"), QStringLiteral("swatches.load"))->setEnabled(presets_);
        command(tr("Export Selected Swatches…"), QStringLiteral("swatches.exportSelected"))->setEnabled(presets_);
        command(tr("Export Swatches for Exchange…"), QStringLiteral("swatches.exportExchange"))->setEnabled(presets_);

        const quint64 targetId = target >= 0 ? grid_->swatches().at(target).presetId : 0;
        menu.addAction(group.isEmpty() ? tr("Rename Swatch…") : tr("Rename Group…"),
            this, [this, target, targetId, group] {
                QTimer::singleShot(0, this, [this, target, targetId, group] {
                    if (!group.isEmpty()) {
                        renameGroup(group);
                        return;
                    }
                    if (targetId == 0) {
                        renameSwatch(target);
                        return;
                    }
                    const auto& swatches = grid_->swatches();
                    const auto item = std::find_if(swatches.cbegin(), swatches.cend(),
                        [targetId](const Swatch& swatch) { return swatch.presetId == targetId; });
                    if (item != swatches.cend()) renameSwatch(int(item - swatches.cbegin()));
                });
            });
        command(group.isEmpty() ? tr("Delete Swatch…") : tr("Delete Group…"), QStringLiteral("swatches.delete"));
        menu.addSeparator();
    }

    command(tr("New Swatch Preset…"), QStringLiteral("swatches.new"));
    command(tr("New Swatch Group…"), QStringLiteral("swatches.newGroup"))->setEnabled(presets_);
    if (!itemMenu) {
        menu.addSeparator();
        menu.addAction(tr("Reset Swatches"), this, [this] {
            if (presets_) runPresetCommand(QStringLiteral("swatches.reset"));
            else resetSwatches();
        });
    }
    menu.exec(grid_->mapToGlobal(at));
}

} // namespace pictura

#include "moc_swatches_panel.cpp"
