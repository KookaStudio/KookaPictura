#include "preferences.h"
// The panel host seam: panels, columns, toggles and a workspace layout can be
// driven with a stub shell and no PicturaMainWindow.

#include <QtTest/QtTest>

#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtCore/QScopeGuard>
#include <QtGui/QScreen>
#include <QtGui/QWindow>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QWidget>

#include <memory>

#include "commands.h"
#include "icons.h"
#include "document_registry.h"
#include "panel_host.h"
#include "panels/color_panel.h"
#include "panels/layers_panel_test_access.h"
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

struct DockWindow {
    QMainWindow shell;
    pictura::DocumentRegistry documents{stubDocumentHooks(&shell), &shell};
    pictura::CommandRegistry commands{&shell};
    pictura::ColorState colors;
    pictura::PanelHost host;

    static pictura::PanelHost::Hooks hooks()
    {
        pictura::PanelHost::Hooks result;
        result.saveSession = []() {};
        result.activeView = []() -> pictura::PictureView* { return nullptr; };
        result.activeCanvas = []() -> pictura::ImageView* { return nullptr; };
        return result;
    }

    explicit DockWindow(bool left, bool rtl = false)
        : host(&shell, &documents, &commands, &colors, nullptr, hooks())
    {
        shell.setLayoutDirection(rtl ? Qt::RightToLeft : Qt::LeftToRight);
        pictura::SessionState state;
        host.applyFreshSessionDefault(state, host.buildPanels(state, pictura::loadPreferences()));
        const auto column = [left = left != rtl](int index, int width, QJsonArray groups) {
            return QJsonObject{{"side", left ? "left" : "right"},
                               {"order", left ? 2 - index : index}, {"width", width},
                               {"railMode", index == 1 ? "iconic" : "normal"},
                               {"stripWidth", 42}, {"groups", groups}};
        };
        host.applyWorkspaceLayout({
            column(0, 300, {panelGroup({"layersPanel"})}),
            column(1, 360, {panelGroup({"historyPanel"})}),
            column(2, 320, {panelGroup({"colorPanel"}), panelGroup({"propertiesPanel"})})});
        shell.resize(1400, 900);
        shell.show();
        QApplication::processEvents();
    }

    QList<pictura::PanelColumn*> columns() const
    {
        return {host.columnForPanel("layersPanel"), host.columnForPanel("historyPanel"),
                host.columnForPanel("colorPanel")};
    }
};

} // namespace

class PanelHostTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void buildColumnsToggleAndWorkspace();
    void explicitRefreshAfterBind();
    void menuPlacement_data();
    void menuPlacement();
    void restorePlacement_data();
    void restorePlacement();
    void workspacePlacement();
    void dividerDrag_data();
    void dividerDrag();
    void preferredWidths();
    void railFlyoutTracksColumn_data();
    void railFlyoutTracksColumn();

private:
    pictura::test::ScopedStateHome stateHome_;
};

void PanelHostTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
}

void PanelHostTest::explicitRefreshAfterBind()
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

    pictura::SessionState state;
    host.applyFreshSessionDefault(state, host.buildPanels(state, pictura::loadPreferences()));
    host.retargetDock();
    const int binds = host.dockRetargetCount();
    QVERIFY(host.layersPanel());
    const int initial = layersTest(*host.layersPanel()).refreshCountForTest();
    host.schedulePanelRefresh();
    host.refreshPanels();
    QCOMPARE(layersTest(*host.layersPanel()).refreshCountForTest(), initial + 1);
    // negative window: the scheduled pass must not repeat an explicit refresh
    QTest::qWait(250);
    QCOMPARE(layersTest(*host.layersPanel()).refreshCountForTest(), initial + 1);
    QCOMPARE(host.dockRetargetCount(), binds);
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

    const int slot = source->indexOfPanel(channels);
    if (mode != "visible") {
        host.setPanelVisible(channels, false);
        QVERIFY(!host.isPanelVisible(channels));
    }
    host.setPanelVisible(channels, true);
    QVERIFY(host.isPanelVisible(channels));
    QCOMPARE(source->currentPanelName(), channels);
    QCOMPARE(source->indexOfPanel(channels), slot);
    QVERIFY(!target->containsPanel(channels));

    // Notes was omitted from the layout. Only unassigned pages follow input.
    const QString notes = QStringLiteral("notesPanel");
    QVERIFY(host.columnForPanel(notes));
    auto* overflow = host.columnForPanel(notes)->groupForPanel(notes);
    QVERIFY(overflow && !host.isPanelVisible(notes));
    host.setPanelVisible(notes, true);
    QVERIFY(host.isPanelVisible(notes));
    if (mode == "fallback" || mode == "railFallback") {
        QCOMPARE(overflow->currentPanelName(), notes);
        return;
    }
    QVERIFY(!overflow->containsPanel(notes));
    QCOMPARE(target->currentPanelName(), notes);
    if (mode == "drop") {
        QCOMPARE(target->indexOfPanel(notes), 3);
        return;
    }
    QCOMPARE(target->indexOfPanel(color), 0);
    QCOMPARE(target->indexOfPanel(swatches), 1);
    QCOMPARE(target->indexOfPanel(notes), 2);
    if (mode == "rail") {
        QCOMPARE(destination->iconFlyoutGroupForTest(), target);
        QCOMPARE(destination->activeIconNameForTest(), notes);
        QVERIFY(destination->stripOrderForTest().contains(notes));
        host.togglePanelPresentation(color);
        QCOMPARE(target->currentPanelName(), color);
        QCOMPARE(destination->activeIconNameForTest(), color);
    } else if (mode == "floating") {
        QCOMPARE(destination->floatForPanel(notes), destination->floatForPanel(color));
        QVERIFY(destination->floatForPanel(notes));
        destination->setRailMode(true);
        host.togglePanelPresentation(color);
        QCOMPARE(target->currentPanelName(), color);
        QVERIFY(!destination->iconFlyoutGroupForTest());
    } else if (mode == "workspace") {
        QVERIFY(destination != origin);
        host.applyWorkspaceLayout(host.workspaceLayout());
        auto* restored = host.columnForPanel(notes);
        QVERIFY(restored && restored != host.columnForPanel(layers));
        QCOMPARE(restored->groupForPanel(notes), restored->groupForPanel(color));
        QVERIFY(restored->isPanelVisible(notes));
    }
}

void PanelHostTest::restorePlacement_data()
{
    QTest::addColumn<QString>("mode");
    for (const char* mode : {"docked", "rail", "left", "floating", "individualFloat",
                             "legacyHidden", "adjacent", "reverse", "legacyReset"}) {
        QTest::newRow(mode) << QString::fromLatin1(mode);
    }
}

void PanelHostTest::restorePlacement()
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
    const QString color = QStringLiteral("colorPanel");
    const QString swatches = QStringLiteral("swatchesPanel");
    const QString styles = QStringLiteral("stylesPanel");
    const bool left = mode == "left";
    const bool floating = mode == "floating" || mode == "individualFloat" || mode == "legacyReset";
    const bool legacy = mode == "legacyHidden";
    const bool adjacent = mode == "adjacent" || mode == "reverse";
    const bool rail = mode == "rail" || left || legacy;
    const QString brush = QStringLiteral("brushPanel");
    auto hiddenGroup = panelGroup({color, styles, swatches});
    if (legacy) {
        hiddenGroup.insert(QStringLiteral("visible"), QJsonArray{});
    }
    const QJsonObject primary{{"side", "right"}, {"order", 0},
                              {"groups", QJsonArray{panelGroup({layers})}}};
    const QJsonObject other{{"side", left ? "left" : "right"}, {"order", 1},
                            {"railMode", rail ? "iconic" : "normal"},
                            {"groups", QJsonArray{hiddenGroup}}};
    QJsonArray layout{primary, other};
    if (adjacent) {
        layout.append(QJsonObject{{"side", "right"}, {"order", 2},
                                  {"groups", QJsonArray{panelGroup({brush})}}});
    }
    host.applyWorkspaceLayout(layout);
    shell.resize(1100, 700);
    shell.show();
    QApplication::processEvents();
    auto* owner = host.columnForPanel(color);
    QVERIFY(owner && (legacy || owner != host.panelColumn()));
    auto* group = owner->groupForPanel(color);
    QVERIFY(group);
    host.setPanelVisible(styles, false);
    QRect original;
    if (floating) {
        QVERIFY(owner->tearOffForTest(color));
        owner = host.columnForPanel(color);
        auto* overlay = owner->floatForPanel(color);
        QVERIFY(overlay);
        original = QRect(overlay->mapToGlobal(QPoint()), overlay->size());
    }
    if (mode == "individualFloat") {
        host.setPanelVisible(color, false);
        host.setPanelVisible(swatches, false);
    } else if (!legacy) {
        owner->closeGroup(group);
    }
    if (adjacent) {
        host.setPanelVisible(brush, false);
        QCOMPARE(host.columnForPanel(brush), host.panelColumn());
    }
    QVERIFY(!host.isPanelVisible(color));
    QVERIFY(!host.isPanelVisible(swatches));
    QCOMPARE(host.columnForPanel(color), host.panelColumn());
    if (mode == "legacyReset") {
        host.applyPanelSession(pictura::SessionState{});
        auto* primaryColumn = host.panelColumn();
        QVERIFY(primaryColumn->showPanel(swatches, true));
        QCOMPARE(primaryColumn->groupForPanel(swatches), group);
        QVERIFY(!host.isPanelVisible(color));
        QCOMPARE(primaryColumn->floatCountForTest(), 0);
        QVERIFY(primaryColumn->tearOffForTest(swatches));
        QCOMPARE(primaryColumn->floatCountForTest(), 1);
        QCOMPARE(primaryColumn->floatForTest(0)->group(), group);
        return;
    }
    pictura::SessionState saved;
    host.saveState(saved);
    host.applyPanelSession(saved);
    QVERIFY(!host.isPanelVisible(swatches));
    QVERIFY(host.columnForPanel(color));
    QVERIFY(!host.columnForPanel(color)->floatForPanel(color));
    host.activatePanelGroup(host.panelColumn()->groupForPanel(layers));
    if (mode == "reverse") {
        host.setPanelVisible(brush, true);
    }
    host.setPanelVisible(swatches, true);
    if (mode == "adjacent") {
        host.setPanelVisible(brush, true);
    }
    owner = host.columnForPanel(swatches);
    QVERIFY(owner);
    group = owner->resolveFlyoutGroup(swatches);
    QVERIFY(group);
    QCOMPARE(group->currentPanelName(), swatches);
    QCOMPARE(group->indexOfPanel(color), 0);
    QCOMPARE(group->indexOfPanel(styles), 1);
    QCOMPARE(group->indexOfPanel(swatches), 2);
    QVERIFY(!host.isPanelVisible(styles));
    QCOMPARE(host.isPanelVisible(color), !legacy && mode != "individualFloat");
    QVERIFY(host.isPanelVisible(swatches));
    if (floating) {
        auto* overlay = owner->floatForPanel(swatches);
        QVERIFY(overlay);
        QCOMPARE(QRect(overlay->mapToGlobal(QPoint()), overlay->size()), original);
    } else {
        QVERIFY(owner != host.panelColumn());
        QCOMPARE(owner->side(), left ? pictura::PanelSide::Left : pictura::PanelSide::Right);
        QCOMPARE(owner->railMode(), rail);
        QCOMPARE(host.panelColumns().indexOf(owner) < host.panelColumns().indexOf(host.panelColumn()),
                 left);
        if (adjacent) {
            const auto columns = host.panelColumns();
            QCOMPARE(columns.indexOf(host.columnForPanel(brush)), columns.indexOf(owner) + 1);
        }
        if (rail) {
            QCOMPARE(owner->iconFlyoutGroupForTest(), group);
            QCOMPARE(owner->activeIconNameForTest(), swatches);
        }
    }
}

void PanelHostTest::workspacePlacement()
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

    pictura::SessionState state;
    host.applyFreshSessionDefault(state, host.buildPanels(state, pictura::loadPreferences()));
    shell.resize(1100, 700);
    shell.show();
    host.initWorkspaces(false);
    host.switchWorkspace(QStringLiteral("Essentials"));
    host.resetWorkspace();
    const QString history = QStringLiteral("historyPanel");
    const QString navigator = QStringLiteral("navigatorPanel");
    const QString layers = QStringLiteral("layersPanel");
    auto* rail = host.columnForPanel(history);
    QVERIFY(rail && rail == host.panelColumn());
    host.setPanelVisible(history, false);
    QVERIFY(rail->isHidden());
    host.applyWorkspaceLayout(host.workspaceLayout());
    host.setPanelsHidden(true);
    host.setPanelsHidden(false);
    QVERIFY(rail->isHidden());
    host.activatePanelGroup(host.columnForPanel(layers)->groupForPanel(layers));
    host.setPanelVisible(navigator, true);
    QCOMPARE(host.columnForPanel(navigator), rail);
    QVERIFY(rail->isVisible());
    QCOMPARE(rail->iconFlyoutGroupForTest(), rail->groupForPanel(navigator));
    rail->closeFlyout();
    const QString actions = QStringLiteral("actionsPanel");
    host.setPanelVisible(history, true);
    host.setPanelVisible(actions, true);
    rail->setAutoShowHidden(true);
    rail->closeGroup(rail->groupForPanel(history));
    QVERIFY(!host.isPanelVisible(history));
    QVERIFY(!host.isPanelVisible(actions));
    QVERIFY(rail->openIconFlyoutForTest(actions));
    QVERIFY(host.isPanelVisible(history));
    QVERIFY(host.isPanelVisible(actions));
    QVERIFY(rail->iconFlyoutGroupForTest());
    QCOMPARE(rail->iconFlyoutGroupForTest()->currentPanelName(), actions);
    rail->closeFlyout();
    rail->setAutoShowHidden(false);

    // An older layout omitted Navigator and Actions, but did place History.
    const QJsonObject oldRail{{"side", "right"}, {"order", 0}, {"railMode", "iconic"},
                              {"groups", QJsonArray{panelGroup({history})}}};
    const QJsonObject main{{"side", "right"}, {"order", 1},
                           {"groups", QJsonArray{panelGroup({layers})}}};
    // With no rail at all, request the second rail group before the first.
    host.applyWorkspaceLayout(QJsonArray{main});
    auto* originalMain = host.columnForPanel(layers);
    QVERIFY(originalMain);
    host.setPanelVisible(navigator, true);
    auto* createdRail = host.columnForPanel(navigator);
    QVERIFY(createdRail && createdRail->railMode());
    QCOMPARE(host.columnForPanel(layers), originalMain);
    QCOMPARE(host.panelColumns().indexOf(createdRail) + 1, host.panelColumns().indexOf(originalMain));
    host.setPanelVisible(history, true);
    QCOMPARE(host.columnForPanel(history), createdRail);
    QCOMPARE(createdRail->groups().indexOf(createdRail->groupForPanel(history)), 0);
    QCOMPARE(createdRail->groups().indexOf(createdRail->groupForPanel(navigator)), 1);

    host.applyWorkspaceLayout(QJsonArray{oldRail, main});
    host.activatePanelGroup(host.columnForPanel(layers)->groupForPanel(layers));
    host.setPanelVisible(navigator, true);
    QCOMPARE(host.columnForPanel(navigator), rail);
    QVERIFY(rail->groupForPanel(navigator));
    QVERIFY(rail->groupForPanel(navigator) != rail->groupForPanel(history));
    host.setPanelVisible(actions, true);
    QCOMPARE(rail->groupForPanel(actions), rail->groupForPanel(history));
    host.setPanelVisible(actions, false);
    host.setPanelVisible(history, false);
    rail->closeFlyout();
    rail->setRailMode(false);
    host.switchWorkspace(QStringLiteral("Painting"));
    auto* painting = host.columnForPanel(navigator);
    QVERIFY(painting && !painting->railMode());
    QVERIFY(painting->groupForPanel(navigator)->containsPanel(QStringLiteral("swatchesPanel")));
    host.switchWorkspace(QStringLiteral("Essentials"));
    QVERIFY(!host.columnForPanel(navigator)->railMode());
    QVERIFY(host.isPanelVisible(navigator));
    QVERIFY(!host.isPanelVisible(history));
    host.resetWorkspace();
    QVERIFY(host.columnForPanel(navigator)->railMode());
    QVERIFY(!host.isPanelVisible(navigator));
    QVERIFY(host.isPanelVisible(history));
}

void PanelHostTest::dividerDrag_data()
{
    QTest::addColumn<bool>("left");
    QTest::addColumn<bool>("rtl");
    QTest::addColumn<QString>("panel");
    for (bool left : {false, true}) {
        for (const QString& name : {QStringLiteral("colorPanel"), QStringLiteral("propertiesPanel")}) {
            const auto row = (left ? "left-" : "right-") + name;
            QTest::newRow(qPrintable(row)) << left << false << name;
            QTest::newRow(qPrintable(row + "-rtl")) << left << true << name;
        }
    }
}

void PanelHostTest::dividerDrag()
{
    QFETCH(bool, left);
    QFETCH(bool, rtl);
    QFETCH(QString, panel);
    DockWindow window(left, rtl);
    auto& shell = window.shell;
    auto* splitter = window.host.centerSplitter();
    const auto columns = window.columns();
    QVERIFY(!columns.contains(nullptr));
    auto* group = columns.last()->groupForPanel(panel);
    QVERIFY(group && group->isVisible());
    const int y = group->mapTo(&shell, group->rect().center()).y();
    const QList<int> growth{100, 48, 80};
    for (int i = 0; i < columns.size(); ++i) {
        auto* owner = columns[i];
        auto* grip = owner->findChild<QWidget*>("panelResizeGrip");
        QVERIFY(grip && grip->isVisible());
        QCOMPARE(grip->height(), owner->height());
        const int edge = left ? owner->width() - 1 : 0;
        const QPoint start(owner->mapTo(&shell, QPoint(edge, 0)).x(), y);
        QTest::mouseMove(shell.windowHandle(), start);
        QCOMPARE(shell.childAt(start), grip);
        QVERIFY(grip->cursor() == pictura::cursor(Qt::SizeHorCursor));
        const auto before = splitter->sizes();
        QList<int> positions;
        for (auto* column : columns) {
            positions.append(column->x());
        }
        const int delta = qMin(growth[i], pictura::PanelColumn::maxNormalWidth() - owner->width());
        QVERIFY(delta > 0);
        const QPoint move(left ? delta : -delta, 0);
        QTest::mousePress(shell.windowHandle(), Qt::LeftButton, Qt::NoModifier, start);
        QTest::mouseMove(shell.windowHandle(), start + move / 2);
        QTest::mouseMove(shell.windowHandle(), start + move);
        QTest::mouseRelease(shell.windowHandle(), Qt::LeftButton, Qt::NoModifier, start + move);
        QApplication::processEvents();
        QCOMPARE(shell.childAt(start + move), grip);
        const auto after = splitter->sizes();
        for (int k = 0; k < splitter->count(); ++k) {
            auto* pane = splitter->widget(k);
            const int change = pane == owner ? delta
                : qobject_cast<pictura::PanelColumn*>(pane) ? 0 : -delta;
            QCOMPARE(after[k], before[k] + change);
        }
        for (int k = 0; k < columns.size(); ++k) {
            const bool moves = k < i || (k == i && !left);
            QCOMPARE(columns[k]->x(), positions[k] + (moves ? move.x() : 0));
        }
        QCOMPARE(columns[1]->iconLabelsShownForTest(), i == 1);
        owner->setPreferredWidth(before[splitter->indexOf(owner)]);
        QApplication::processEvents();
    }
}

void PanelHostTest::preferredWidths()
{
    DockWindow window(false);
    auto columns = window.columns();
    QVERIFY(!columns.contains(nullptr));
    columns[0]->setPreferredWidth(1);
    QCOMPARE(columns[0]->persistedWidth(), columns[0]->minimumWidth());
    columns[0]->setPreferredWidth(390);
    columns[2]->setPreferredWidth(380);
    auto* grip = columns[1]->findChild<QWidget*>("panelResizeGrip");
    QVERIFY(grip);
    const QPoint start = grip->mapTo(&window.shell, grip->rect().center());
    auto* handle = window.shell.windowHandle();
    QTest::mousePress(handle, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(handle, start - QPoint(48, 0));
    QTest::mouseRelease(handle, Qt::LeftButton, Qt::NoModifier, start - QPoint(48, 0));
    QCOMPARE(columns[1]->width(), 90);
    window.shell.resize(1250, 900);
    QCOMPARE(columns[0]->width(), 390);
    QCOMPARE(columns[2]->width(), 380);
    window.shell.resize(900, 900);
    QApplication::processEvents();
    QVERIFY(columns[0]->width() + columns[1]->width() + columns[2]->width() < 860);
    for (auto* column : columns) {
        QVERIFY(column->width() >= column->minimumWidth());
    }
    const auto saved = window.host.workspaceLayout();
    window.shell.resize(1400, 900);
    QTRY_COMPARE(columns[0]->width(), 390);
    QCOMPARE(columns[1]->width(), 90);
    QCOMPARE(columns[2]->width(), 380);
    window.shell.resize(900, 900);
    window.host.applyWorkspaceLayout(saved);
    columns = window.columns();
    QVERIFY(!columns.contains(nullptr));
    window.shell.resize(1400, 900);
    QTRY_COMPARE(columns[0]->width(), 390);
    QCOMPARE(columns[1]->width(), 90);
    QCOMPARE(columns[2]->width(), 380);
    columns[1]->setRailMode(false);
    QTRY_COMPARE(columns[1]->width(), 360);
}

void PanelHostTest::railFlyoutTracksColumn_data()
{
    QTest::addColumn<bool>("left");
    QTest::addColumn<bool>("child");
    QTest::newRow("left") << true << false;
    QTest::newRow("right") << false << false;
    QTest::newRow("left-child") << true << true;
    QTest::newRow("right-child") << false << true;
}

void PanelHostTest::railFlyoutTracksColumn()
{
    QFETCH(bool, left);
    QFETCH(bool, child);
    const bool previous = pictura::PanelFloat::childOverlayForcedForTest();
    const auto restore = qScopeGuard([previous] {
        pictura::PanelFloat::setForceChildOverlayForTest(previous);
    });
    pictura::PanelFloat::setForceChildOverlayForTest(child);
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
    const QString color = QStringLiteral("colorPanel");
    const QString swatches = QStringLiteral("swatchesPanel");
    const auto column = [left](int order, const QStringList& panels) {
        return QJsonObject{{QStringLiteral("side"), left ? QStringLiteral("left")
                                                         : QStringLiteral("right")},
                           {QStringLiteral("order"), left ? order : 2 - order},
                           {QStringLiteral("groups"), QJsonArray{panelGroup(panels)}}};
    };
    host.applyWorkspaceLayout(QJsonArray{column(0, {layers}), column(1, {color, swatches}),
                                         column(2, {QStringLiteral("brushPanel")})});
    auto* rail = host.columnForPanel(color);
    auto* outer = host.columnForPanel(layers);
    QVERIFY(rail && outer && rail != outer);
    rail->setRailMode(true);
    shell.resize(1140, 700);
    // Keep the tested edge on screen even with a small offscreen display.
    const QRect screen = shell.screen()->availableGeometry();
    shell.move(left ? screen.left() + 10 : screen.right() - shell.width() - 10, screen.top());
    shell.show();
    QApplication::processEvents();
    QCOMPARE(rail->side(), left ? pictura::PanelSide::Left : pictura::PanelSide::Right);
    QVERIFY(rail->openIconFlyoutForTest(color));
    auto* group = rail->iconFlyoutGroupForTest();
    QVERIFY(group);
    QApplication::processEvents();
    const int initialX = rail->mapToGlobal(QPoint()).x();
    QCOMPARE(group->currentPanelName(), color);
    host.setPanelVisible(color, false);
    QApplication::processEvents();
    QCOMPARE(group->currentPanelName(), swatches);
    QCOMPARE(rail->activeIconNameForTest(), swatches);
    const auto gap = [rail, left, swatches] {
        // Queued layout changes can rebuild the strip between retries.
        auto* button = rail->findChild<QToolButton*>(QStringLiteral("panelIcon_") + swatches);
        const QRect flyout = rail->iconFlyoutGeometryForTest();
        if (!button || !button->isVisible() || !button->isChecked() || !flyout.isValid()) {
            return -1;
        }
        const int x = button->mapToGlobal(QPoint()).x();
        return left ? flyout.left() - x - button->width() : x - flyout.right() - 1;
    };
    auto* grip = outer->findChild<QWidget*>("panelResizeGrip");
    QVERIFY(grip);
    const int stripWidth = rail->width();
    const bool labels = rail->iconLabelsShownForTest();
    const QPoint start = grip->mapTo(&shell, grip->rect().center());
    const QPoint move(left ? 20 : -20, 0);
    QTest::mousePress(shell.windowHandle(), Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(shell.windowHandle(), start + move);
    QTest::mouseRelease(shell.windowHandle(), Qt::LeftButton, Qt::NoModifier, start + move);
    QTRY_COMPARE(rail->mapToGlobal(QPoint()).x(), initialX + move.x());
    QCOMPARE(rail->width(), stripWidth);
    QCOMPARE(rail->iconLabelsShownForTest(), labels);
    QTRY_COMPARE(gap(), 0);
    const int resizedX = rail->mapToGlobal(QPoint()).x();
    auto* closing = outer->groupForPanel(layers);
    QVERIFY(closing);
    outer->closeGroup(closing);
    QTRY_VERIFY(rail->mapToGlobal(QPoint()).x() != resizedX);
    QTRY_COMPARE(gap(), 0);
    QCOMPARE(rail->iconFlyoutGroupForTest(), group);
    const QPoint delta(left ? 18 : -18, 0);
    shell.move(shell.pos() + delta);
    QTRY_COMPARE(gap(), 0);
    shell.move(shell.pos() + delta);
    rail->closeFlyout();
    QApplication::processEvents();
    QVERIFY(!rail->iconFlyoutVisibleForTest());
}

PICTURA_QT_TEST_MAIN(PanelHostTest)
#include "tst_panel_host.moc"
