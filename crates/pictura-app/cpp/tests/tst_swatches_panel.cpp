#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QPoint>
#include <QtCore/QPointer>
#include <QtCore/QScopeGuard>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QColor>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QToolButton>

#include "panels/color_panel.h"
#include "panels/panel_group.h"
#include "panels/swatches_panel.h"
#include "preset_manager.h"

#include "frame.h"
#include "preset_store.h"
#include "qt_test_support.h"

#include <functional>

namespace {

using pictura::PresetRow;
using pictura::PresetRows;
using pictura::PresetStore;
using pictura::PresetType;
constexpr auto kSwatches = PresetType::Swatches;

QMenu* swatchesMenu(pictura::PicturaMainWindow& window)
{
    const QString key = QStringLiteral("swatchesPanel");
    for (auto* group : window.findChildren<pictura::PanelGroup*>()) {
        if (group->containsPanel(key)) {
            group->setCurrentPanel(key);
            break;
        }
    }
    auto* button = window.findChild<QToolButton*>(QStringLiteral("panelWidgetMenu_swatchesPanel"));
    QMenu* menu = button ? button->menu() : nullptr;
    if (menu) {
        QMetaObject::invokeMethod(menu, "aboutToShow");
    }
    return menu;
}

QAction* byLabel(QMenu* menu, const QString& text)
{
    if (!menu) {
        return nullptr;
    }
    for (auto* action : menu->actions()) {
        if (action->text() == text) {
            return action;
        }
        if (auto* found = byLabel(action->menu(), text)) {
            return found;
        }
    }
    return nullptr;
}

QStringList panelNames(const pictura::SwatchesPanel& panel)
{
    QStringList names;
    for (const auto& swatch : panel.grid()->swatches()) {
        names.append(swatch.name);
    }
    return names;
}

class DialogDriver {
public:
    QStringList files;
    QStringList choices;
    std::function<void(const QString&)> acceptedFile;
    std::function<bool()> completed;

    DialogDriver()
    {
        QObject::connect(&timer_, &QTimer::timeout, &timer_, [this] { tick(); });
        QObject::connect(&watchdog_, &QTimer::timeout, &watchdog_, [this] {
            timedOut_ = true;
            if (auto* dialog = openDialog()) {
                if (auto* file = qobject_cast<QFileDialog*>(dialog); file && !files.isEmpty()) {
                    qWarning() << "Expected file selection" << files.constFirst()
                               << "but got" << file->selectedFiles();
                }
                dialog->reject();
            }
        });
        timer_.start(8);
        watchdog_.setSingleShot(true);
        watchdog_.start(6000);
    }

    bool waitForCompletion()
    {
        // Swatches queues the manager until the panel menu's popup has unwound.
        return QTest::qWaitFor([this] { return finished_ || timedOut_; }, 6500) && finished_;
    }

private:
    static QDialog* openDialog()
    {
        if (auto* modal = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            return modal;
        }
        QDialog* manager = nullptr;
        for (auto* window : QApplication::topLevelWidgets()) {
            if (!window->isVisible()) {
                continue;
            }
            if (auto* file = qobject_cast<QFileDialog*>(window)) {
                return file;
            }
            if (window->objectName() == QStringLiteral("presetManagerDialog")) {
                manager = qobject_cast<QDialog*>(window);
            }
        }
        return manager;
    }

    void tick()
    {
        auto* dialog = openDialog();
        if (!dialog) {
            return;
        }
        if (timedOut_) {
            dialog->reject();
            return;
        }
        if (auto* file = qobject_cast<QFileDialog*>(dialog); file && !files.isEmpty()) {
            const QString selected = files.constFirst();
            if (selected.isEmpty()) {
                files.removeFirst();
                file->reject();
            } else {
                auto* name = file->findChild<QLineEdit*>(QStringLiteral("fileNameEdit"));
                if (!name) {
                    return;
                }
                const QFileInfo target(selected);
                name->setText(selected);
                QString expected = target.absoluteFilePath();
                if (target.suffix().isEmpty() && !file->defaultSuffix().isEmpty()) {
                    expected += QLatin1Char('.') + file->defaultSuffix();
                }
                if (file->selectedFiles() != QStringList{expected}) {
                    return;
                }
                const auto onAccepted = QObject::connect(file, &QDialog::accepted, file,
                    [this, selected] {
                        files.removeFirst();
                        if (acceptedFile) {
                            acceptedFile(selected);
                        }
                    });
                // Complete the test selection without the asynchronous file model's validation dialog.
                file->QDialog::accept();
                QObject::disconnect(onAccepted);
            }
        } else if (auto* message = qobject_cast<QMessageBox*>(dialog); message && !choices.isEmpty()) {
            const QString& choice = choices.constFirst();
            for (auto* button : message->buttons()) {
                if (QString(button->text()).remove(QLatin1Char('&')) == choice) {
                    choices.removeFirst();
                    button->click();
                    return;
                }
            }
            message->reject();
        } else if (files.isEmpty() && choices.isEmpty() && (!completed || completed())
                   && dialog->objectName() == QStringLiteral("presetManagerDialog")) {
            timer_.stop();
            watchdog_.stop();
            dialog->reject();
            finished_ = true;
        }
    }

    QTimer timer_;
    QTimer watchdog_;
    bool finished_ = false;
    bool timedOut_ = false;
};

void chooseRename(pictura::SwatchGrid* grid, const QString& name, bool accept)
{
    QTimer::singleShot(0, [name, accept] {
        auto* prompt = qobject_cast<QInputDialog*>(QApplication::activeModalWidget());
        if (!prompt) {
            return;
        }
        prompt->setTextValue(name);
        if (accept) {
            prompt->accept();
        } else {
            prompt->reject();
        }
    });
    QTest::mouseDClick(grid, Qt::LeftButton, Qt::NoModifier, QPoint(3, 3));
}

} // namespace

class SwatchesPanelTest : public QObject {
    Q_OBJECT

private slots:
    void gridReflowsToWidth();
    void indexAtMapsPointToSwatch();
    void clickModifiersSetColorsAndDelete();
    void footerNewAddsSwatch();
    void newSwatchUsesGeneratedName();
    void freshStoreUsesDefaultPalette();
    void addedSwatchesSurviveARestart();
    void emptyPanelSurvivesARestart();
    void resetRestoresDefaults();
    void presetManagerOpensAfterTheMenu();
    void blockedFrameClickRaisesPresetManager();
    void displayModesPreserveSelection();
    void displayModePersists();
    void renamePreservesNativeSwatch();
    void renameCanBeCancelled();
    void librariesAppendAndReplace();
    void replaceSavesPreviousLibrary();
    void replaceRefusesStaleOrFailedSave();
    void saveFormats();
    void namedLibrariesAndReset();
};

void SwatchesPanelTest::gridReflowsToWidth()
{
    pictura::SwatchGrid grid;
    QCOMPARE(grid.swatches().size(), 48);
    QCOMPARE(grid.swatches().at(0).color.name(), QStringLiteral("#ff0000"));
    QCOMPARE(grid.swatches().at(35).name, QStringLiteral("Dark Rose"));
    QCOMPARE(grid.swatches().at(35).color.name(), QColor::fromHsv(330, 255, 160).name());
    QCOMPARE(grid.columnsForWidth(20), 1);
    QCOMPARE(grid.columnsForWidth(3 + 5 * 18), 5);
    QVERIFY2(grid.heightFor(20) > grid.heightFor(3 + 5 * 18), "narrower needs more rows");
}

void SwatchesPanelTest::indexAtMapsPointToSwatch()
{
    pictura::SwatchGrid grid;
    grid.resize(3 + 5 * 18, grid.heightFor(3 + 5 * 18));
    QCOMPARE(grid.indexAt(QPoint(3, 3)), 0);
    QCOMPARE(grid.indexAt(QPoint(2 + 4 * 18 + 3, 3)), 4);
    QCOMPARE(grid.indexAt(QPoint(3, 2 + 18 + 3)), 5);
    QCOMPARE(grid.indexAt(QPoint(3, 2 + 10 * 18)), -1);
}

void SwatchesPanelTest::clickModifiersSetColorsAndDelete()
{
    pictura::ColorState state;
    pictura::SwatchesPanel panel(&state);
    pictura::SwatchGrid* grid = panel.grid();
    grid->resize(3 + 5 * 18, grid->heightFor(3 + 5 * 18));
    const QColor first = grid->swatches().at(0).color;

    QTest::mouseClick(grid, Qt::LeftButton, Qt::NoModifier, QPoint(3, 3));
    QCOMPARE(state.foreground().name(), first.name());

    QTest::mouseClick(grid, Qt::LeftButton, Qt::ControlModifier, QPoint(3, 3));
    QCOMPARE(state.background().name(), first.name());

    const int before = grid->swatches().size();
    QTest::mouseClick(grid, Qt::LeftButton, Qt::AltModifier, QPoint(3, 3));
    QCOMPARE(grid->swatches().size(), before - 1);
}

void SwatchesPanelTest::footerNewAddsSwatch()
{
    pictura::ColorState state;
    state.setForeground(QColor(1, 2, 3));
    pictura::SwatchesPanel panel(&state);
    pictura::SwatchGrid* grid = panel.grid();
    const int before = grid->swatches().size();

    panel.addSwatchFromForeground();
    QCOMPARE(grid->swatches().size(), before + 1);
    QCOMPARE(grid->swatches().last().color.name(), QStringLiteral("#010203"));
    QVERIFY2(panel.findChild<QToolButton*>(QStringLiteral("swatchesNew")) != nullptr,
             "footer New button present");
}

void SwatchesPanelTest::newSwatchUsesGeneratedName()
{
    pictura::ColorState state;
    pictura::SwatchesPanel panel(&state);
    pictura::SwatchGrid* grid = panel.grid();

    panel.addSwatchFromForeground();
    QCOMPARE(grid->swatches().last().name, QStringLiteral("Swatch 1"));
    panel.addSwatchFromForeground();
    QCOMPARE(grid->swatches().last().name, QStringLiteral("Swatch 2"));
}

void SwatchesPanelTest::freshStoreUsesDefaultPalette()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());

    auto window = pictura::test::makeMainWindow();
    auto* panel = window->findChild<pictura::SwatchesPanel*>(QStringLiteral("swatchesPanel"));
    QVERIFY(panel);
    QCOMPARE(panel->grid()->swatches().size(), 48);
}

void SwatchesPanelTest::addedSwatchesSurviveARestart()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());

    {
        auto window = pictura::test::makeMainWindow();
        auto* panel = window->findChild<pictura::SwatchesPanel*>(QStringLiteral("swatchesPanel"));
        auto* colors = window->findChild<pictura::ColorState*>();
        QVERIFY(panel && colors);
        colors->setForeground(QColor(1, 2, 3));
        panel->addSwatchFromForeground();
        QCOMPARE(panel->grid()->swatches().size(), 49);
        QCOMPARE(panel->grid()->swatches().last().name, QStringLiteral("Swatch 1"));
    }

    {
        auto window = pictura::test::makeMainWindow();
        auto* panel = window->findChild<pictura::SwatchesPanel*>(QStringLiteral("swatchesPanel"));
        QVERIFY(panel);
        QCOMPARE(panel->grid()->swatches().size(), 49);
        QCOMPARE(panel->grid()->swatches().last().color, QColor(1, 2, 3));
        QCOMPARE(panel->grid()->swatches().last().name, QStringLiteral("Swatch 1"));
    }
}

void SwatchesPanelTest::emptyPanelSurvivesARestart()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());

    {
        auto window = pictura::test::makeMainWindow();
        auto* panel = window->findChild<pictura::SwatchesPanel*>(QStringLiteral("swatchesPanel"));
        QVERIFY(panel);
        panel->grid()->setSwatches({});
        QCOMPARE(panel->grid()->swatches().size(), 0);
    }

    {
        auto window = pictura::test::makeMainWindow();
        auto* panel = window->findChild<pictura::SwatchesPanel*>(QStringLiteral("swatchesPanel"));
        QVERIFY(panel);
        QCOMPARE(panel->grid()->swatches().size(), 0);
    }
}

void SwatchesPanelTest::resetRestoresDefaults()
{
    pictura::ColorState state;
    pictura::SwatchesPanel panel(&state);
    pictura::SwatchGrid* grid = panel.grid();

    panel.addSwatchFromForeground();
    QVERIFY(grid->removeSwatch(0));
    QCOMPARE(grid->swatches().size(), 48);

    panel.resetSwatches();
    QCOMPARE(grid->swatches().size(), 48);
    QCOMPARE(grid->swatches().at(0).color.name(), QStringLiteral("#ff0000"));
}

// The panel menu triggers Preset Manager from inside its popup loop; the dialog
// starts once that loop has unwound and can be opened again after it closes,
// where a nested run left the menu button dead on macOS (#1784).
void SwatchesPanelTest::presetManagerOpensAfterTheMenu()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());
    auto window = pictura::test::makeMainWindow();
    window->show();
    auto* panel = window->findChild<pictura::SwatchesPanel*>(QStringLiteral("swatchesPanel"));
    QVERIFY(panel);

    const auto openManager = []() -> pictura::PresetManager* {
        for (QWidget* top : QApplication::topLevelWidgets()) {
            if (auto* manager = qobject_cast<pictura::PresetManager*>(top);
                manager && manager->isVisible()) {
                return manager;
            }
        }
        return nullptr;
    };
    int opened = 0;
    bool inCaller = false;
    bool openedInCaller = false;
    QTimer closer;
    closer.setInterval(10);
    connect(&closer, &QTimer::timeout, this, [&]() {
        if (pictura::PresetManager* manager = openManager()) {
            ++opened;
            openedInCaller = openedInCaller || inCaller;
            manager->reject();
        }
    });
    closer.start();
    for (int round = 1; round <= 2; ++round) {
        inCaller = true;
        panel->runPresetCommand(QStringLiteral("swatches.manager"));
        inCaller = false;
        QTRY_COMPARE(opened, round);
        QVERIFY2(!openedInCaller, "the dialog must not run inside the caller");
    }
}

// While Preset Manager runs, the frame's input is blocked. When the dialog
// falls behind the frame (macOS does this as a native file panel closes), a
// click on the frame brings it forward instead of the frame looking dead (#1784).
void SwatchesPanelTest::blockedFrameClickRaisesPresetManager()
{
    pictura::test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());
    auto window = pictura::test::makeMainWindow();
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    auto* panel = window->findChild<pictura::SwatchesPanel*>(QStringLiteral("swatchesPanel"));
    QVERIFY(panel);

    QPointer<pictura::PresetManager> manager;
    bool frameWasActive = false;
    bool dialogReturned = false;
    int step = 0;
    QTimer driver;
    driver.setInterval(50);
    connect(&driver, &QTimer::timeout, this, [&]() {
        if (!manager) {
            for (QWidget* top : QApplication::topLevelWidgets()) {
                if (auto* found = qobject_cast<pictura::PresetManager*>(top);
                    found && found->isVisible()) {
                    manager = found;
                }
            }
            return;
        }
        switch (step++) {
        case 0:
            window->raise();
            window->activateWindow();
            break;
        case 4:
            frameWasActive = QApplication::activeWindow() == window.get();
            QTest::mouseClick(window->centralWidget(), Qt::LeftButton);
            break;
        case 8:
            dialogReturned = QApplication::activeWindow() == manager.data();
            manager->reject();
            break;
        default:
            break;
        }
    });
    driver.start();
    panel->runPresetCommand(QStringLiteral("swatches.manager"));
    QTRY_VERIFY(step > 8);
    QVERIFY2(frameWasActive, "the frame took activation from the dialog");
    QVERIFY2(dialogReturned, "a blocked click brings the dialog forward");
}

void SwatchesPanelTest::displayModesPreserveSelection()
{
    pictura::test::ScopedStateHome home;
    QVERIFY(home.isValid());
    auto window = pictura::test::makeMainWindow();
    auto* panel = window->findChild<pictura::SwatchesPanel*>();
    auto* colors = window->findChild<pictura::ColorState*>();
    QVERIFY(panel && colors);
    auto* grid = panel->grid();
    QTest::mouseClick(grid, Qt::LeftButton, Qt::NoModifier, QPoint(3, 3));
    const auto names = panelNames(*panel);
    const auto smallColumns = grid->columnsForWidth(180);
    const auto smallHeight = grid->heightFor(180);
    QMenu* menu = swatchesMenu(*window);
    QVERIFY(menu);
    for (const QString& name : {QStringLiteral("Large Thumbnail"), QStringLiteral("Small List"),
                                QStringLiteral("Large List"), QStringLiteral("Text Only"),
                                QStringLiteral("Small Thumbnail")}) {
        QAction* action = byLabel(menu, name);
        QVERIFY(action && action->isEnabled());
        action->trigger();
        QMetaObject::invokeMethod(menu, "aboutToShow");
        QVERIFY(action->isChecked());
        QCOMPARE(panelNames(*panel), names);
        QCOMPARE(grid->current(), 0);
        if (name.endsWith(QStringLiteral("List")) || name == QLatin1String("Text Only")) {
            QCOMPARE(grid->columnsForWidth(180), 1);
            QVERIFY(grid->heightFor(180) > smallHeight);
            QTest::mouseClick(grid, Qt::LeftButton, Qt::ControlModifier, QPoint(3, 3));
            QCOMPARE(colors->background().toRgb(), grid->swatches().first().color.toRgb());
        } else if (name == QLatin1String("Large Thumbnail")) {
            QVERIFY(grid->columnsForWidth(180) < smallColumns);
        }
    }
}

void SwatchesPanelTest::displayModePersists()
{
    pictura::test::ScopedStateHome home;
    QVERIFY(home.isValid());
    QStringList original;
    {
        auto window = pictura::test::makeMainWindow();
        auto* panel = window->findChild<pictura::SwatchesPanel*>();
        QVERIFY(panel);
        original = panelNames(*panel);
        QAction* display = byLabel(swatchesMenu(*window), QStringLiteral("Large List"));
        QVERIFY(display);
        display->trigger();
        QCOMPARE(panel->grid()->columnsForWidth(180), 1);
    }
    auto window = pictura::test::makeMainWindow();
    auto* panel = window->findChild<pictura::SwatchesPanel*>();
    QAction* display = byLabel(swatchesMenu(*window), QStringLiteral("Large List"));
    QVERIFY(panel && display && display->isChecked());
    QCOMPARE(panel->grid()->columnsForWidth(180), 1);
    QCOMPARE(panelNames(*panel), original);
}

void SwatchesPanelTest::renamePreservesNativeSwatch()
{
    pictura::test::ScopedStateHome home;
    QVERIFY(home.isValid());
    auto& store = PresetStore::current();
    const auto cmyk = pictura::readPresetLibrary(kSwatches, QStringLiteral("aco"),
        QByteArray::fromHex("0001000100020000ffffffffffff"));
    QVERIFY(cmyk.ok && cmyk.rows.size() == 1);
    QVERIFY(!cmyk.rows.first().native.isEmpty());
    auto imported = cmyk.rows;
    imported.append(pictura::makeSwatchPreset(QStringLiteral("Second"), QColor(22, 33, 44)));
    QVERIFY(store.replace(kSwatches, imported));
    auto window = pictura::test::makeMainWindow();
    auto* panel = window->findChild<pictura::SwatchesPanel*>();
    QVERIFY(panel);
    const auto old = store.rows(kSwatches).first();
    chooseRename(panel->grid(), QStringLiteral("Production cyan"), true);
    QCOMPARE(panelNames(*panel), QStringList({QStringLiteral("Production cyan"),
                                              QStringLiteral("Second")}));
    const auto edited = store.rows(kSwatches).first();
    QCOMPARE(edited.id, old.id);
    QCOMPARE(edited.color, old.color);
    QCOMPARE(edited.native, old.native);
    PresetStore reloaded;
    const auto& durable = reloaded.rows(kSwatches).first();
    QCOMPARE(durable.name, QStringLiteral("Production cyan"));
    QCOMPARE(durable.color, old.color);
    QCOMPARE(reloaded.rows(kSwatches).at(1).name, QStringLiteral("Second"));
    QTemporaryDir files;
    QVERIFY(files.isValid());
    const QString path = files.filePath(QStringLiteral("named-cmyk.ase"));
    QVERIFY(pictura::savePresetFile(path, kSwatches, {durable}));
    QFile exported(path);
    QVERIFY(exported.open(QIODevice::ReadOnly));
    QVERIFY(exported.readAll().contains("CMYK"));
}

void SwatchesPanelTest::renameCanBeCancelled()
{
    pictura::SwatchesPanel panel(nullptr);
    const auto before = panel.grid()->swatches().first();
    chooseRename(panel.grid(), QStringLiteral("Cancel this"), false);
    QCOMPARE(panel.grid()->swatches().first().name, before.name);
    QCOMPARE(panel.grid()->swatches().first().color, before.color);
}

void SwatchesPanelTest::librariesAppendAndReplace()
{
    pictura::test::ScopedStateHome home;
    QTemporaryDir files;
    QVERIFY(home.isValid() && files.isValid());
    auto& store = PresetStore::current();
    QVERIFY(store.replace(kSwatches, {pictura::makeSwatchPreset(QStringLiteral("Prior"), Qt::black)}));
    const QString aco = files.filePath(QStringLiteral("load.aco"));
    const QString ase = files.filePath(QStringLiteral("replace.ase"));
    QVERIFY(pictura::savePresetFile(aco, kSwatches,
        {pictura::makeSwatchPreset(QStringLiteral("Source ACO"), Qt::red)}));
    QVERIFY(pictura::savePresetFile(ase, kSwatches,
        {pictura::makeSwatchPreset(QStringLiteral("Source ASE"), Qt::blue)}));
    auto window = pictura::test::makeMainWindow();
    auto* panel = window->findChild<pictura::SwatchesPanel*>();
    QMenu* menu = swatchesMenu(*window);
    QAction* load = byLabel(menu, QStringLiteral("Load Swatches…"));
    QAction* replace = byLabel(menu, QStringLiteral("Replace Swatches…"));
    QVERIFY(panel && load && replace);
    {
        DialogDriver driver;
        driver.files = {aco};
        driver.completed = [&] { return panelNames(*panel).size() == 2; };
        load->trigger();
        QVERIFY(driver.waitForCompletion());
        QVERIFY(driver.files.isEmpty());
    }
    const QStringList prior = {QStringLiteral("Prior"), QStringLiteral("Source ACO")};
    QCOMPARE(panelNames(*panel), prior);
    for (const QString& choice : {QStringLiteral("Cancel"), QStringLiteral("Discard")}) {
        DialogDriver driver;
        driver.files = {ase};
        driver.choices = {choice};
        driver.completed = [&] {
            return choice == QLatin1String("Cancel") || panelNames(*panel).size() == 1;
        };
        replace->trigger();
        QVERIFY(driver.waitForCompletion());
        QVERIFY(driver.files.isEmpty() && driver.choices.isEmpty());
        QCOMPARE(panelNames(*panel), choice == QLatin1String("Cancel")
            ? prior : QStringList({QStringLiteral("Source ASE")}));
    }
}

void SwatchesPanelTest::replaceSavesPreviousLibrary()
{
    pictura::test::ScopedStateHome home;
    QTemporaryDir files;
    QVERIFY(home.isValid() && files.isValid());
    auto& store = PresetStore::current();
    QVERIFY(store.replace(kSwatches, {
        pictura::makeSwatchPreset(QStringLiteral("First"), Qt::red),
        pictura::makeSwatchPreset(QStringLiteral("Second"), Qt::green),
    }));
    const QString incoming = files.filePath(QStringLiteral("incoming.ase"));
    const QString saved = files.filePath(QStringLiteral("previous.aco"));
    QVERIFY(pictura::savePresetFile(incoming, kSwatches,
        {pictura::makeSwatchPreset(QStringLiteral("Replacement"), Qt::blue)}));
    auto window = pictura::test::makeMainWindow();
    auto* panel = window->findChild<pictura::SwatchesPanel*>();
    QAction* replace = byLabel(swatchesMenu(*window), QStringLiteral("Replace Swatches…"));
    QVERIFY(panel && replace);
    for (const QString& target : {QString(), saved}) {
        DialogDriver driver;
        driver.files = {incoming, target};
        driver.choices = {QStringLiteral("Save")};
        driver.completed = [&] { return target.isEmpty() || panelNames(*panel).size() == 1; };
        replace->trigger();
        QVERIFY(driver.waitForCompletion());
        QVERIFY(driver.files.isEmpty() && driver.choices.isEmpty());
        const QStringList expected = target.isEmpty()
            ? QStringList({QStringLiteral("First"), QStringLiteral("Second")})
            : QStringList({QStringLiteral("Replacement")});
        QCOMPARE(panelNames(*panel), expected);
    }
    const auto file = pictura::readPresetFile(saved, kSwatches);
    QVERIFY(file.ok);
    QCOMPARE(file.rows.size(), 2);
    QCOMPARE(file.rows.first().name, QStringLiteral("First"));
    QCOMPARE(file.rows.last().name, QStringLiteral("Second"));
}

void SwatchesPanelTest::replaceRefusesStaleOrFailedSave()
{
    pictura::test::ScopedStateHome home;
    QTemporaryDir files;
    QVERIFY(home.isValid() && files.isValid());
    auto& store = PresetStore::current();
    QVERIFY(store.replace(kSwatches, {pictura::makeSwatchPreset(QStringLiteral("Prior"), Qt::red)}));
    const QString incoming = files.filePath(QStringLiteral("incoming.ase"));
    QVERIFY(pictura::savePresetFile(incoming, kSwatches,
        {pictura::makeSwatchPreset(QStringLiteral("Replacement"), Qt::blue)}));
    auto window = pictura::test::makeMainWindow();
    auto* panel = window->findChild<pictura::SwatchesPanel*>();
    QAction* replace = byLabel(swatchesMenu(*window), QStringLiteral("Replace Swatches…"));
    QVERIFY(panel && replace);
    const QString stale = files.filePath(QStringLiteral("stale.aco"));
    {
        DialogDriver driver;
        driver.files = {incoming, stale};
        driver.choices = {QStringLiteral("Save")};
        driver.acceptedFile = [&](const QString& path) {
            if (path == stale) {
                QVERIFY(store.append(kSwatches, {
                    pictura::makeSwatchPreset(QStringLiteral("Concurrent"), Qt::green)}));
            }
        };
        replace->trigger();
        QVERIFY(driver.waitForCompletion());
        QVERIFY(driver.files.isEmpty() && driver.choices.isEmpty());
        QVERIFY(!QFileInfo::exists(stale));
    }
    const QString invalid = files.filePath(QStringLiteral("cannot-write.aco"));
    {
        DialogDriver driver;
        driver.files = {incoming, invalid};
        driver.choices = {QStringLiteral("Save"), QStringLiteral("OK")};
        driver.acceptedFile = [&](const QString& path) {
            if (path == invalid) {
                QVERIFY(QDir().mkpath(invalid));
            }
        };
        replace->trigger();
        QVERIFY(driver.waitForCompletion());
        QVERIFY(driver.files.isEmpty() && driver.choices.isEmpty());
        QVERIFY(QFileInfo(invalid).isDir());
    }
    QCOMPARE(panelNames(*panel), QStringList({QStringLiteral("Prior"), QStringLiteral("Concurrent")}));
}

void SwatchesPanelTest::saveFormats()
{
    pictura::test::ScopedStateHome home;
    QTemporaryDir files;
    QVERIFY(home.isValid() && files.isValid());
    QVERIFY(PresetStore::current().replace(kSwatches,
        {pictura::makeSwatchPreset(QStringLiteral("Custom"), QColor(20, 40, 80))}));
    auto window = pictura::test::makeMainWindow();
    QMenu* menu = swatchesMenu(*window);
    for (const QString& extension : {QStringLiteral("aco"), QStringLiteral("ase")}) {
        QAction* action = byLabel(menu, extension == QLatin1String("aco")
            ? QStringLiteral("Save Swatches…") : QStringLiteral("Save Swatches For Exchange…"));
        QVERIFY(action);
        const QString path = files.filePath(QStringLiteral("custom-") + extension);
        const QString expected = path + QLatin1Char('.') + extension;
        DialogDriver driver;
        driver.files = {path};
        driver.completed = [&] { return QFileInfo::exists(expected); };
        action->trigger();
        QVERIFY(driver.waitForCompletion());
        QVERIFY(driver.files.isEmpty());
        const auto read = pictura::readPresetFile(expected, kSwatches);
        QVERIFY(read.ok);
        QCOMPARE(read.rows.size(), 1);
        QCOMPARE(read.rows.first().name, QStringLiteral("Custom"));
        QCOMPARE(read.rows.first().color.toRgb(), QColor(20, 40, 80));
    }
}

void SwatchesPanelTest::namedLibrariesAndReset()
{
    pictura::test::ScopedStateHome home;
    QTemporaryDir data;
    QVERIFY(home.isValid() && data.isValid());
    const QByteArray priorData = qgetenv("XDG_DATA_HOME");
    const auto restore = qScopeGuard([&] {
        if (priorData.isNull()) {
            qunsetenv("XDG_DATA_HOME");
        } else {
            qputenv("XDG_DATA_HOME", priorData);
        }
    });
    qputenv("XDG_DATA_HOME", data.path().toUtf8());
    const QString folder = pictura::presetLibraryFolder(kSwatches);
    QVERIFY(QDir().mkpath(folder));
    QVERIFY(PresetStore::current().replace(kSwatches,
        {pictura::makeSwatchPreset(QStringLiteral("Starting Color"), Qt::red)}));
    auto window = pictura::test::makeMainWindow();
    auto* panel = window->findChild<pictura::SwatchesPanel*>();
    QMenu* menu = swatchesMenu(*window);
    QVERIFY(!byLabel(menu, QStringLiteral("Named")));
    QVERIFY(pictura::savePresetFile(folder + QStringLiteral("/Named.ase"), kSwatches,
        {pictura::makeSwatchPreset(QStringLiteral("Named Color"), Qt::blue)}));
    QVERIFY(QMetaObject::invokeMethod(menu, "aboutToShow"));
    QAction* named = byLabel(menu, QStringLiteral("Named"));
    QAction* reset = byLabel(menu, QStringLiteral("Reset Swatches"));
    QVERIFY(panel && named && named->menu() && reset);
    QVERIFY(byLabel(named->menu(), QStringLiteral("Replace")));
    QAction* append = byLabel(named->menu(), QStringLiteral("Append"));
    QVERIFY(append);
    {
        DialogDriver driver;
        driver.completed = [&] { return panelNames(*panel).contains(QStringLiteral("Named Color")); };
        append->trigger();
        QVERIFY(driver.waitForCompletion());
    }
    const QStringList original = {QStringLiteral("Starting Color"), QStringLiteral("Named Color")};
    QCOMPARE(panelNames(*panel), original);
    for (const QString& choice : {QStringLiteral("Cancel"), QStringLiteral("Append")}) {
        DialogDriver driver;
        driver.choices = {choice};
        if (choice == QLatin1String("Cancel")) {
            reset->trigger();
        } else {
            QTimer::singleShot(0, [] {
                auto* context = qobject_cast<QMenu*>(QApplication::activePopupWidget());
                QAction* action = byLabel(context, QStringLiteral("Reset Swatches"));
                QVERIFY(context && action);
                context->close();
                action->trigger();
            });
            QVERIFY(QMetaObject::invokeMethod(panel->grid(), "customContextMenuRequested",
                                              Q_ARG(QPoint, QPoint(3, 3))));
        }
        QVERIFY(driver.waitForCompletion());
        QVERIFY(driver.choices.isEmpty());
        QCOMPARE(panel->grid()->swatches().size(), choice == QLatin1String("Cancel") ? 2 : 50);
        QCOMPARE(panelNames(*panel).mid(0, 2), original);
    }
}

PICTURA_QT_TEST_MAIN(SwatchesPanelTest)
#include "tst_swatches_panel.moc"
