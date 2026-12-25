#include "preferences.h"
// The panel host seam: panels, columns, toggles and a workspace layout can be
// driven with a stub shell and no PicturaMainWindow.

#include <QtTest/QtTest>

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QWidget>

#include <memory>

#include "commands.h"
#include "document_registry.h"
#include "panel_host.h"
#include "panels/color_panel.h"
#include "panels/layers_panel.h"
#include "panels/panel_column.h"
#include "panels/panel_group.h"
#include "qt_test_support.h"
#include "session.h"

namespace {

pictura::DocumentRegistry::Hooks stubDocumentHooks(QWidget* shell)
{
    pictura::DocumentRegistry::Hooks hooks;
    hooks.shellWidget = [shell]() -> QWidget* { return shell; };
    hooks.openDocumentsAsTabs = []() { return true; };
    hooks.floatingDocumentDocking = []() { return true; };
    hooks.fullScreen = []() { return false; };
    hooks.requestRefresh = []() {};
    hooks.requestPanelRefresh = []() {};
    hooks.stopPanelRefreshTimer = []() {};
    hooks.activateShellWindow = []() {};
    hooks.raisePanelOverlays = []() {};
    hooks.retargetPanels = []() {};
    hooks.closeWindowRequested = [](pictura::DocWindow*) {};
    hooks.setupCanvas = [](pictura::DocWindow&) {};
    hooks.wireCanvas = [](pictura::DocWindow&) {};
    hooks.wireDocument = [](pictura::DocEntry&) {};
    hooks.applyViewSettings = [](pictura::PictureView*) {};
    hooks.wireOpenSignals = [](pictura::PictureView*) {};
    hooks.rememberRecent = [](const QString&) {};
    hooks.forgetToolView = [](pictura::PictureView*) {};
    hooks.forgetCanvas = [](pictura::ImageView*) {};
    hooks.openDelayForTest = []() -> quint64 { return 0; };
    hooks.loadingPageColor = []() { return QColor(Qt::white); };
    hooks.scrollAllWindows = []() { return false; };
    hooks.toolCanvas = []() -> pictura::ImageView* { return nullptr; };
    return hooks;
}

QJsonObject panelGroup(const QStringList& panels)
{
    QJsonObject group;
    group.insert(QStringLiteral("order"), QJsonArray::fromStringList(panels));
    group.insert(QStringLiteral("visible"), QJsonArray::fromStringList(panels));
    group.insert(QStringLiteral("minimized"), false);
    group.insert(QStringLiteral("collapsed"), false);
    return group;
}

} // namespace

class PanelHostTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void buildColumnsToggleAndWorkspace();
    void menuPlacement_data();
    void menuPlacement();

private:
    pictura::test::ScopedStateHome stateHome_;
};

void PanelHostTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
}

void PanelHostTest::buildColumnsToggleAndWorkspace()
{
    QMainWindow shell;
    auto documents = std::make_unique<pictura::DocumentRegistry>(stubDocumentHooks(&shell),
                                                                &shell);
    pictura::CommandRegistry commands(&shell);
    pictura::ColorState colors;
    pictura::PanelHost::Hooks hooks;
    hooks.saveSession = []() {};
    hooks.activeView = []() -> pictura::PictureView* { return nullptr; };
    hooks.activeCanvas = []() -> pictura::ImageView* { return nullptr; };
    pictura::PanelHost host(&shell, documents.get(), &commands, &colors, nullptr, hooks);

    // Build the panel set from a fresh session and apply the factory layout.
    pictura::SessionState state;
    const QList<pictura::PanelGroup*> staged = host.buildPanels(state, pictura::loadPreferences());
    QVERIFY(host.panelColumn() != nullptr);
    QVERIFY(host.layersPanel() != nullptr);
    QVERIFY(host.panelObjectNames().contains(QStringLiteral("layersPanel")));
    host.applyFreshSessionDefault(state, staged);
    QVERIFY(host.columnCount() >= 2);
    QVERIFY(host.columnForPanel(QStringLiteral("layersPanel")) != nullptr);

    // Create a left column and move it beside the primary column.
    const int before = host.columnCount();
    pictura::PanelColumn* left = host.createPanelColumn(pictura::PanelSide::Left, nullptr);
    QVERIFY(left != nullptr);
    QCOMPARE(host.columnCount(), before + 1);
    QCOMPARE(host.sideOf(left), pictura::PanelSide::Left);
    QVERIFY(host.movePanelColumn(left, 1, host.panelColumn()));
    QCOMPARE(host.sideOf(left), pictura::PanelSide::Right);

    // Toggle a panel through the host, as the Window > Panels commands do.
    pictura::PanelColumn* owner = host.columnForPanel(QStringLiteral("layersPanel"));
    QVERIFY(owner != nullptr);
    QVERIFY(owner->isPanelVisible(QStringLiteral("layersPanel")));
    host.togglePanel(QStringLiteral("layersPanel"));
    QVERIFY(!owner->isPanelVisible(QStringLiteral("layersPanel")));
    host.togglePanel(QStringLiteral("layersPanel"));
    QVERIFY(owner->isPanelVisible(QStringLiteral("layersPanel")));

    // Apply a workspace-shaped layout: the named panels land in a column.
    QJsonObject column;
    column.insert(QStringLiteral("side"), QStringLiteral("right"));
    column.insert(QStringLiteral("order"), 0);
    column.insert(QStringLiteral("width"), pictura::PanelColumn::defaultNormalWidth());
    column.insert(QStringLiteral("railMode"), QStringLiteral("normal"));
    column.insert(QStringLiteral("groups"),
                  QJsonArray{panelGroup({QStringLiteral("layersPanel"),
                                         QStringLiteral("channelsPanel")}),
                             panelGroup({QStringLiteral("brushPanel")})});
    host.applyWorkspaceLayout(QJsonArray{column});
    QVERIFY(host.columnForPanel(QStringLiteral("layersPanel")) != nullptr);
    QVERIFY(host.columnForPanel(QStringLiteral("brushPanel")) != nullptr);
}

void PanelHostTest::menuPlacement_data()
{
    QTest::addColumn<QString>("mode");
    for (const char* mode : {"docked", "fallback", "visible", "rail", "floating", "workspace",
                             "menuKeys", "railFallback", "drop"}) {
        QTest::newRow(mode) << QString::fromLatin1(mode);
    }
}

void PanelHostTest::menuPlacement()
{
    QFETCH(QString, mode);
    QMainWindow shell;
    auto documents = std::make_unique<pictura::DocumentRegistry>(stubDocumentHooks(&shell),
                                                                &shell);
    pictura::CommandRegistry commands(&shell);
    pictura::ColorState colors;
    pictura::PanelHost::Hooks hooks;
    hooks.saveSession = []() {};
    hooks.activeView = []() -> pictura::PictureView* { return nullptr; };
    hooks.activeCanvas = []() -> pictura::ImageView* { return nullptr; };
    pictura::PanelHost host(&shell, documents.get(), &commands, &colors, nullptr, hooks);

    pictura::SessionState state;
    host.applyFreshSessionDefault(state, host.buildPanels(state, pictura::loadPreferences()));
    const QString layers = QStringLiteral("layersPanel");
    const QString channels = QStringLiteral("channelsPanel");
    const QString color = QStringLiteral("colorPanel");
    const QString swatches = QStringLiteral("swatchesPanel");
    const QString brush = QStringLiteral("brushPanel");
    const auto sourceSpec = mode == "drop" ? panelGroup({brush, layers, channels})
                                           : panelGroup({layers, channels});
    const auto targetSpec = panelGroup({color, swatches});
    QJsonObject column{{QStringLiteral("side"), QStringLiteral("right")},
                       {QStringLiteral("order"), 0},
                       {QStringLiteral("groups"), QJsonArray{sourceSpec, targetSpec}}};
    if (mode == "workspace") {
        QJsonObject second = column;
        second.insert(QStringLiteral("order"), 1);
        second.insert(QStringLiteral("groups"), QJsonArray{targetSpec});
        column.insert(QStringLiteral("groups"), QJsonArray{sourceSpec});
        host.applyWorkspaceLayout(QJsonArray{column, second});
    } else {
        host.applyWorkspaceLayout(QJsonArray{column});
    }
    shell.resize(1300, 900);
    shell.show();
    QApplication::processEvents();

    auto* origin = host.columnForPanel(channels);
    auto* destination = host.columnForPanel(color);
    QVERIFY(origin && destination);
    auto* source = origin->groupForPanel(channels);
    auto* target = destination->groupForPanel(color);
    QVERIFY(source && target && source != target);
    if (mode == "rail" || mode == "railFallback") {
        destination->setRailMode(true);
        if (mode == "railFallback") {
            host.setPanelVisible(swatches, false);
            host.setPanelVisible(swatches, true);
            QCOMPARE(destination->iconFlyoutGroupForTest(), target);
        } else {
            QVERIFY(destination->openIconFlyoutForTest(color));
        }
    } else if (mode == "drop") {
        auto* bar = source->tabBar();
        QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, bar->tabRect(0).center());
        QVERIFY(origin->beginTabDragForTest(brush));
        auto* targetBar = target->tabBar();
        QVERIFY(origin->dropForTest(targetBar->mapToGlobal(targetBar->tabRect(0).center())));
        QVERIFY(target->containsPanel(brush));
        QVERIFY(source->containsPanel(layers));
    } else if (mode != "fallback") {
        if (mode == "floating") {
            QVERIFY(destination->tearOffForTest(color));
            QVERIFY(destination->floatForPanel(color));
        }
        auto* bar = target->tabBar();
        QTest::mouseClick(bar, Qt::LeftButton, Qt::NoModifier, bar->tabRect(1).center());
        QCOMPARE(target->currentPanelName(), swatches);
        if (mode == "menuKeys") {
            QTest::keyClick(source->tabBar(), Qt::Key_Alt);
            QTest::keyClick(source->tabBar(), Qt::Key_F10);
        }
    }

    if (mode != "visible") {
        host.setPanelVisible(channels, false);
        QVERIFY(!host.isPanelVisible(channels));
    }
    host.setPanelVisible(channels, true);
    QVERIFY(host.isPanelVisible(channels));
    if (mode == "fallback" || mode == "visible" || mode == "railFallback") {
        QCOMPARE(source->currentPanelName(), channels);
        QVERIFY(!target->containsPanel(channels));
        return;
    }
    QVERIFY(!source->containsPanel(channels));
    QCOMPARE(target->currentPanelName(), channels);
    if (mode == "drop") {
        QCOMPARE(target->indexOfPanel(channels), 3);
        return;
    }
    QCOMPARE(target->indexOfPanel(color), 0);
    QCOMPARE(target->indexOfPanel(swatches), 1);
    QCOMPARE(target->indexOfPanel(channels), 2);
    if (mode == "rail") {
        QCOMPARE(destination->iconFlyoutGroupForTest(), target);
        QCOMPARE(destination->activeIconNameForTest(), channels);
        QVERIFY(destination->stripOrderForTest().contains(channels));
        host.togglePanelPresentation(color);
        QCOMPARE(target->currentPanelName(), color);
        QCOMPARE(destination->activeIconNameForTest(), color);
    } else if (mode == "floating") {
        QCOMPARE(destination->floatForPanel(channels), destination->floatForPanel(color));
        QVERIFY(destination->floatForPanel(channels));
        destination->setRailMode(true);
        host.togglePanelPresentation(color);
        QCOMPARE(target->currentPanelName(), color);
        QVERIFY(!destination->iconFlyoutGroupForTest());
    } else if (mode == "workspace") {
        QVERIFY(destination != origin);
        host.applyWorkspaceLayout(host.workspaceLayout());
        auto* restored = host.columnForPanel(channels);
        QVERIFY(restored && restored != host.columnForPanel(layers));
        QCOMPARE(restored->groupForPanel(channels), restored->groupForPanel(color));
        QVERIFY(restored->isPanelVisible(channels));
    }
}

PICTURA_QT_TEST_MAIN(PanelHostTest)
#include "tst_panel_host.moc"
