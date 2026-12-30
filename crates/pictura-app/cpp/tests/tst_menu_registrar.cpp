#include <QtTest/QtTest>

#include <algorithm>

#include <QtCore/QScopeGuard>
#include <QtGui/QAction>
#include <QtGui/QColor>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QTreeWidget>
#include <QtWidgets/QWidget>

#include "commands.h"
#include "keyboard_shortcuts_dialog.h"
#include "localization.h"
#include "menu_registrar.h"
#include "menus_tab.h"
#include "search_index.h"

namespace {

const QString kUnits = QStringLiteral("edit.preferences.unitsRulers");

QString escaped(QString label)
{
    return label.replace(QLatin1Char('&'), QStringLiteral("&&"));
}

QList<pictura::CommandInfo> ampersandCommands(const pictura::CommandRegistry& registry)
{
    QList<pictura::CommandInfo> found;
    for (const pictura::CommandInfo& info : registry.describe()) {
        if (info.label.contains(QLatin1Char('&'))) {
            found.append(info);
        }
    }
    return found;
}

bool listsUnitsOnce(const QWidget& page)
{
    const auto trees = page.findChildren<QTreeWidget*>();
    return std::any_of(trees.cbegin(), trees.cend(), [](const QTreeWidget* tree) {
        return tree->findItems(QStringLiteral("Units & Rulers"),
                               Qt::MatchExactly | Qt::MatchRecursive).size() == 1;
    });
}

} // namespace

class MenuRegistrarTest : public QObject {
    Q_OBJECT

private slots:
    void buildsMenuWithoutFrame();
    void menusShowAmpersands();
    void translatedMenusShowAmpersands();
    void dynamicLabelsAreEscapedOnce();
    void panelActionsShowAmpersands();
    void commandListsShowPlainNames();
};

// The registrar owns the command table and builds the menu bar from its
// collaborators and runtime; a stub chrome registration stands in for the
// frame-owned commands.
void MenuRegistrarTest::buildsMenuWithoutFrame()
{
    QWidget shell;
    QMenuBar bar(&shell);

    bool frameHandlerCalled = false;
    pictura::MenuRegistrar::Runtime runtime;
    runtime.requestRefresh = []() {};
    runtime.showStatus = [](const QString&, int) {};
    runtime.dialogParent = [&shell]() -> QWidget* { return &shell; };
    runtime.uiScalePercent = []() { return 100; };
    runtime.foregroundColor = []() { return QColor(Qt::black); };

    pictura::MenuRegistrar registrar(
        [&frameHandlerCalled](pictura::CommandRegistry& commands) {
            commands.setImplemented(pictura::command_ids::FileNew, true);
            commands.setHandler(pictura::command_ids::FileNew,
                                [&frameHandlerCalled]() { frameHandlerCalled = true; });
            commands.setCheckedProvider(pictura::command_ids::ViewScreenModeStandard,
                                        []() { return true; });
        },
        runtime);

    registrar.registerHandlers();
    registrar.buildMenus(&bar);

    QVERIFY(registrar.commands() != nullptr);
    const QStringList expected = {
        QStringLiteral("File"),   QStringLiteral("Edit"),   QStringLiteral("Image"),
        QStringLiteral("Layer"),  QStringLiteral("Type"),   QStringLiteral("Select"),
        QStringLiteral("Filter"), QStringLiteral("View"),   QStringLiteral("Window"),
        QStringLiteral("Help")};
    QCOMPARE(registrar.commands()->topLevelTitles(), expected);
    QVERIFY(!bar.actions().isEmpty());

    QAction* newDocument = registrar.commands()->action(
        QString::fromLatin1(pictura::command_ids::FileNew));
    QVERIFY(newDocument != nullptr);
    registrar.commands()->refresh();
    QVERIFY2(newDocument->isEnabled(), "the stub chrome command is live");
    newDocument->trigger();
    QVERIFY2(frameHandlerCalled, "the chrome registration's handler runs");

    QAction* standard = registrar.commands()->action(
        QString::fromLatin1(pictura::command_ids::ViewScreenModeStandard));
    QVERIFY(standard != nullptr);
    QVERIFY2(standard->isChecked(), "a checked provider reaches the menu action");

    QAction* autoOptions = registrar.commands()->action(
        QString::fromLatin1(pictura::command_ids::PanelPropertiesAutoOptions));
    QVERIFY(autoOptions);
    QVERIFY(!autoOptions->isEnabled());
}

// [mcl_catalogue]
void MenuRegistrarTest::menusShowAmpersands()
{
    QMenuBar bar;
    pictura::CommandRegistry registry;
    pictura::addDefaultCommands(registry);
    registry.buildMenuBar(&bar);

    const auto commands = ampersandCommands(registry);
    QCOMPARE(commands.size(), 9);
    for (const pictura::CommandInfo& info : commands) {
        QCOMPARE(registry.action(info.id)->text(), escaped(info.label));
    }
    QCOMPARE(registry.action(kUnits)->text(), QStringLiteral("Units && Rulers"));
}

// [mcl_translated]
void MenuRegistrarTest::translatedMenusShowAmpersands()
{
    const auto restore = qScopeGuard([] {
        pictura::applyPreparedUiTranslation(pictura::prepareUiTranslation(QStringLiteral("en")));
    });
    QMenuBar bar;
    pictura::CommandRegistry registry;
    pictura::addDefaultCommands(registry);
    registry.buildMenuBar(&bar);

    for (const char* code : {"ar", "de", "fi", "he"}) {
        const QString language = QString::fromLatin1(code);
        QVERIFY2(pictura::applyPreparedUiTranslation(pictura::prepareUiTranslation(language)), code);
        registry.retranslate();
        for (const pictura::CommandInfo& info : ampersandCommands(registry)) {
            QCOMPARE(registry.action(info.id)->text(),
                     escaped(pictura::commandDisplayText(info.label)));
        }
        if (language == QStringLiteral("ar") || language == QStringLiteral("he")) {
            const QString units = registry.action(kUnits)->text();
            QVERIFY2(units != QStringLiteral("Units && Rulers"), code);
            QVERIFY2(units.contains(QStringLiteral("&&")), code);
        }
    }
}

// [mcl_dynamic]
void MenuRegistrarTest::dynamicLabelsAreEscapedOnce()
{
    QMenuBar bar;
    pictura::CommandRegistry registry;
    pictura::addDefaultCommands(registry);
    registry.buildMenuBar(&bar);

    pictura::CommandSpec spec;
    spec.id = QStringLiteral("test.user.label");
    spec.path = {QStringLiteral("Window"), QStringLiteral("Workspace"), QStringLiteral("R&D")};
    spec.label = QStringLiteral("R&D");
    registry.insertAfter(spec, QString::fromLatin1(pictura::command_ids::WindowWorkspaceEssentials));
    QAction* action = registry.action(spec.id);
    QVERIFY(action);
    const auto shows = [&](const QString& text) {
        const bool before = action->text() == text;
        registry.refresh();
        registry.refresh();
        return before && action->text() == text;
    };
    QVERIFY2(shows(QStringLiteral("R&&D")), qPrintable(action->text()));

    registry.setLabel(spec.id, QStringLiteral("Q&A"));
    QVERIFY2(shows(QStringLiteral("Q&&A")), qPrintable(action->text()));

    registry.setLabelProvider(spec.id, [] { return QStringLiteral("A & B"); });
    registry.refresh();
    QVERIFY2(shows(QStringLiteral("A && B")), qPrintable(action->text()));
}

// [mcl_detached]
void MenuRegistrarTest::panelActionsShowAmpersands()
{
    pictura::CommandRegistry registry;
    pictura::addDefaultCommands(registry);
    QObject owner;
    QAction* action = registry.detachedAction(kUnits, &owner);
    QVERIFY(action);
    QCOMPARE(action->text(), QStringLiteral("Units && Rulers"));
    registry.applyState(action);
    registry.applyState(action);
    QCOMPARE(action->text(), QStringLiteral("Units && Rulers"));
}

// [mcl_lists]
void MenuRegistrarTest::commandListsShowPlainNames()
{
    QMenuBar bar;
    pictura::CommandRegistry registry;
    pictura::addDefaultCommands(registry);
    registry.buildMenuBar(&bar);

    const auto index = pictura::buildSearchIndex(registry);
    const auto entry = std::find_if(index.cbegin(), index.cend(), [](const auto& candidate) {
        return candidate.command == kUnits;
    });
    QVERIFY(entry != index.cend());
    QCOMPARE(entry->label(), QStringLiteral("Units & Rulers"));

    pictura::KeyboardShortcutsDialog dialog(&registry);
    dialog.setScopeForTest(pictura::KeyboardShortcutsDialog::Scope::ApplicationMenus);
    QCOMPARE(dialog.rowLabelForTest(kUnits), QStringLiteral("Units & Rulers"));
    pictura::MenusTab tab(&registry);
    tab.setScopeForTest(pictura::MenusTab::Scope::ApplicationMenus);
    QVERIFY(listsUnitsOnce(tab));
}

#include "qt_test_support.h"

PICTURA_QT_TEST_MAIN(MenuRegistrarTest)
#include "tst_menu_registrar.moc"
