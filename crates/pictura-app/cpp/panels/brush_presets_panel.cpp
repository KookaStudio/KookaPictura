#include "brush_preset_picker.h"
#include "preset_store.h"

#include <QtCore/QFileInfo>
#include <QtGui/QActionGroup>
#include <QtGui/QPainter>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <cmath>

namespace pictura {
namespace {

constexpr auto brushes = PresetType::Brushes;

// Approximate the stroke with repeated dabs without touching the live tool.
QPixmap stroke(const PresetRow& row, int width)
{
    QPixmap result(width, 44);
    result.fill(Qt::transparent);
    QPainter painter(&result);
    const auto tip = BrushPresetPicker::libraryIcon(row, 24);
    const int step = qBound(1, row.values.value(QStringLiteral("spacing")).toInt(25) / 5, 24);
    for (int x = 12; x < width - 12; x += step) {
        const int y = 22 + qRound(8 * std::sin(x * 6.28 / width));
        painter.drawPixmap(x - tip.width() / 2, y - tip.height() / 2, tip);
    }
    return result;
}

void display(QListWidget* list, int mode)
{
    const int selected = list->currentRow();
    list->clear();
    const bool tiles = mode == 1 || mode == 2;
    const int edge = mode == 2 || mode == 4 ? 48 : 25;
    list->setViewMode(tiles ? QListView::IconMode : QListView::ListMode);
    list->setMovement(QListView::Static);
    list->setResizeMode(QListView::Adjust);
    list->setIconSize(mode == 5 ? QSize(160, 44) : QSize(edge, edge));
    for (const auto& row : PresetStore::current().rows(brushes)) {
        auto* item = new QListWidgetItem(tiles || mode == 5 ? QString() : row.name, list);
        item->setToolTip(row.name);
        item->setData(Qt::AccessibleTextRole, row.name);
        if (mode == 5) {
            item->setIcon(QIcon(stroke(row, 160)));
        } else if (mode != 0) {
            item->setIcon(QIcon(BrushPresetPicker::libraryIcon(row, edge)));
        }
    }
    list->setCurrentRow(selected);
}

void load(QWidget* panel, const QString& file, bool replace)
{
    if (file.isEmpty()) return;
    const auto report = readPresetFile(file, brushes);
    if (!report.ok || report.rows.isEmpty()) {
        QMessageBox::warning(panel, QObject::tr("Load Brushes"),
                             report.diagnostics.isEmpty() ? QObject::tr("No brushes found.") : report.diagnostics);
        return;
    }
    if (!report.diagnostics.isEmpty()
        && QMessageBox::question(panel, QObject::tr("Load supported brushes?"), report.diagnostics,
                                 QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes) {
        return;
    }
    QString error;
    if (!PresetStore::current().commitImport(brushes, report, replace, true, &error)) {
        QMessageBox::warning(panel, QObject::tr("Load Brushes"), error);
    }
}

void chooseLibrary(QWidget* panel, const QString& file)
{
    QMessageBox dialog(QMessageBox::Question, QObject::tr("Brush Presets"),
                       QObject::tr("Replace the current brushes with %1?")
                           .arg(file.isEmpty() ? QObject::tr("the defaults") : QFileInfo(file).completeBaseName()),
                       QMessageBox::Ok | QMessageBox::Cancel, panel);
    auto* append = dialog.addButton(QObject::tr("Append"), QMessageBox::ActionRole);
    dialog.exec();
    const bool add = dialog.clickedButton() == append;
    if (!add && dialog.standardButton(dialog.clickedButton()) != QMessageBox::Ok) return;
    if (file.isEmpty()) {
        QString error;
        if (!PresetStore::current().reset(brushes, add, &error)) {
            QMessageBox::warning(panel, QObject::tr("Reset Brushes"), error);
        }
    } else {
        load(panel, file, !add);
    }
}

} // namespace

void BrushPresetPicker::bindPanel(QWidget* panel)
{
    auto* layout = new QVBoxLayout(panel);
    layout->setContentsMargins(4, 4, 4, 4);
    auto* bar = new QHBoxLayout;
    layout->addLayout(bar);
    auto* add = new QPushButton(tr("New Brush…"), panel);
    bar->addWidget(add);
    auto* remove = new QPushButton(tr("Delete"), panel);
    bar->addWidget(remove);
    bar->addStretch();
    auto* button = new QToolButton(panel);
    button->setText(tr("Menu"));
    button->setPopupMode(QToolButton::InstantPopup);
    bar->addWidget(button);
    auto* menu = new QMenu(button);
    button->setMenu(menu);
    auto* list = new QListWidget(panel);
    list->setObjectName(QStringLiteral("brushPresetsList"));
    list->setMouseTracking(true);
    list->setSpacing(2);
    layout->addWidget(list, 1);
    auto* preview = new QLabel(panel);
    preview->setObjectName(QStringLiteral("brushPresetsStroke"));
    preview->setAlignment(Qt::AlignCenter);
    preview->setFixedHeight(46);
    layout->addWidget(preview);

    auto* create = menu->addAction(tr("New Brush Preset…"), this, &BrushPresetPicker::newBrushPreset);
    auto* rename = menu->addAction(tr("Rename Brush…"), this, [this, list] { renameBrush(list->currentRow()); });
    auto* erase = menu->addAction(tr("Delete Brush"), this, [this, list] { deleteBrush(list->currentRow()); });
    connect(add, &QPushButton::clicked, create, &QAction::trigger);
    connect(remove, &QPushButton::clicked, erase, &QAction::trigger);
    auto enable = [rename, erase, remove](int index) {
        rename->setEnabled(index >= 0);
        erase->setEnabled(index >= 0);
        remove->setEnabled(index >= 0);
    };
    enable(-1);
    connect(list, &QListWidget::currentRowChanged, panel, enable);
    connect(list, &QListWidget::itemClicked, this, [this, list](QListWidgetItem* item) {
        const int index = list->row(item);
        if (QApplication::keyboardModifiers().testFlag(Qt::AltModifier)) deleteBrush(index);
        else applyLibraryRow(index);
    });
    connect(list, &QListWidget::itemDoubleClicked, this, [this, list](QListWidgetItem* item) {
        renameBrush(list->row(item));
    });
    connect(list, &QListWidget::itemEntered, panel, [list, preview](QListWidgetItem* item) {
        const auto& rows = PresetStore::current().rows(brushes);
        const int index = list->row(item);
        if (index >= 0 && index < rows.size()) preview->setPixmap(stroke(rows.at(index), 180));
    });
    connect(this, &BrushPresetPicker::presetChosen, list, [list](int index) { list->setCurrentRow(index); });
    menu->addSeparator();
    auto* modes = new QActionGroup(menu);
    int index = 0;
    for (const auto& label : {tr("Text Only"), tr("Small Thumbnail"), tr("Large Thumbnail"),
                              tr("Small List"), tr("Large List"), tr("Stroke Thumbnail")}) {
        auto* action = menu->addAction(label);
        action->setObjectName(QStringLiteral("brushPresetDisplay%1").arg(index));
        modes->addAction(action);
        action->setData(index);
        action->setCheckable(true);
        action->setChecked(index++ == 3);
    }
    auto refresh = [list, modes, preview] {
        preview->clear();
        display(list, modes->checkedAction()->data().toInt());
    };
    connect(modes, &QActionGroup::triggered, panel, refresh);
    connect(&PresetStore::current(), &PresetStore::changed, panel, [refresh](int type) {
        if (type == int(brushes)) refresh();
    });
    refresh();
    menu->addSeparator();
    for (bool replace : {false, true}) {
        const auto label = replace ? tr("Replace Brushes…") : tr("Load Brushes…");
        menu->addAction(label, panel, [panel, label, replace] {
            load(panel, QFileDialog::getOpenFileName(panel, label, presetLibraryFolder(brushes),
                                                       presetFileFilter(brushes, false)), replace);
        });
    }
    menu->addAction(tr("Reset Brushes…"), panel, [panel] { chooseLibrary(panel, {}); });
    menu->addAction(tr("Save Brushes…"), panel, [panel] {
        QString filter;
        auto file = QFileDialog::getSaveFileName(panel, tr("Save Brushes"), presetLibraryFolder(brushes),
                                                 presetFileFilter(brushes, true), &filter);
        if (file.isEmpty()) return;
        if (QFileInfo(file).suffix().isEmpty()) {
            file += filter.contains(QStringLiteral("*.kpset")) ? QStringLiteral(".kpset") : QStringLiteral(".abr");
        }
        QString error;
        if (!savePresetFile(file, brushes, PresetStore::current().rows(brushes), &error)) {
            QMessageBox::warning(panel, tr("Save Brushes"), error);
        }
    });
    menu->addSeparator();
    for (const auto& file : discoveredPresetFiles(brushes)) {
        menu->addAction(QFileInfo(file).completeBaseName(), panel, [panel, file] { chooseLibrary(panel, file); });
    }
}

} // namespace pictura
