#include <QtTest/QtTest>

#include <QtCore/QPoint>
#include <QtGui/QColor>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtWidgets/QApplication>
#include <QtWidgets/QToolButton>

#include "panels/color_panel.h"
#include "panels/swatches_panel.h"
#include "preset_manager.h"

#include "frame.h"
#include "qt_test_support.h"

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

PICTURA_QT_TEST_MAIN(SwatchesPanelTest)
#include "tst_swatches_panel.moc"
