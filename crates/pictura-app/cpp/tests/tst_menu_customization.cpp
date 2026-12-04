// Menu customization (ui/menu-customization): Edit > Menus, the Menus tab,
// hidden and coloured items in the menu bar and panel flyouts, Show All Menu
// Items, menu sets, persistence and workspaces that capture a menu set.

#include <QtTest/QtTest>

#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtGui/QImage>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QToolButton>

#include <functional>
#include <memory>

#include "commands.h"
#include "frame.h"
#include "keyboard_shortcuts_dialog.h"
#include "menu_customization.h"
#include "menu_set_controller.h"
#include "menu_sets.h"
#include "menus_tab.h"
#include "panels/panel_group.h"
#include "preferences.h"
#include "preferences_dialog.h"
#include "shortcut_sets.h"
#include "workspace_store.h"

#include "qt_test_support.h"

using pictura::KeyboardShortcutsDialog;
using pictura::MenusTab;
using Scope = MenusTab::Scope;

namespace {

const QString kNew = QString::fromLatin1(pictura::command_ids::FileNew);
const QString kCopy = QString::fromLatin1(pictura::command_ids::EditCopy);
const QString kNewKey = pictura::appMenuKey(kNew);
const QString kCopyKey = pictura::appMenuKey(kCopy);
const QString kNewLayerKey =
    pictura::panelMenuKey(QStringLiteral("layersPanel"), {QStringLiteral("New Layer…")});

std::unique_ptr<pictura::CommandRegistry> makeRegistry()
{
    auto registry = std::make_unique<pictura::CommandRegistry>();
    pictura::addDefaultCommands(*registry);
    return registry;
}

// Answers the next matching modal widget from a timer, as the nested exec
// loop hides the caller; start it before the action that opens the modal.
void answerModal(std::function<bool(QWidget*)> handler)
{
    auto* timer = new QTimer(qApp);
    auto busy = std::make_shared<bool>(false);
    timer->setInterval(5);
    QObject::connect(timer, &QTimer::timeout, timer, [timer, busy, handler]() {
        QWidget* modal = QApplication::activeModalWidget();
        if (!modal || *busy) {
            return;
        }
        *busy = true;
        if (handler(modal)) {
            timer->stop();
            timer->deleteLater();
        } else {
            *busy = false;
        }
    });
    timer->start();
}

void answerName(const QString& name)
{
    answerModal([name](QWidget* modal) {
        auto* input = qobject_cast<QInputDialog*>(modal);
        if (!input) {
            return false;
        }
        input->setTextValue(name);
        input->accept();
        return true;
    });
}

void answerBox(QMessageBox::StandardButton button)
{
    answerModal([button](QWidget* modal) {
        auto* box = qobject_cast<QMessageBox*>(modal);
        if (!box || !box->button(button)) {
            return false;
        }
        box->button(button)->click();
        return true;
    });
}

void click(QWidget& parent, const char* name)
{
    auto* button = parent.findChild<QPushButton*>(QLatin1String(name));
    QVERIFY2(button, name);
    QVERIFY2(button->isEnabled(), name);
    button->click();
}

// Dispatches `command`, runs `body` on the dialog it opens, then OK or Cancel.
bool runDialog(pictura::PicturaMainWindow& window, const char* command,
               const std::function<void(KeyboardShortcutsDialog&)>& body, bool accept = true)
{
    bool ran = false;
    answerModal([&](QWidget* modal) {
        auto* dialog = qobject_cast<KeyboardShortcutsDialog*>(modal);
        if (!dialog || ran) {
            return false;
        }
        ran = true;
        body(*dialog);
        click(*dialog, accept ? "shortcutsOk" : "shortcutsCancel");
        return true;
    });
    window.registry()->dispatch(QString::fromLatin1(command));
    return ran;
}

bool runMenusTab(pictura::PicturaMainWindow& window, const std::function<void(MenusTab&)>& body,
                 bool accept = true)
{
    return runDialog(window, pictura::command_ids::EditMenus,
                     [&](KeyboardShortcutsDialog& dialog) { body(*dialog.menusTab()); }, accept);
}

void chooseSet(MenusTab& tab, const QString& name)
{
    QComboBox* combo = tab.setComboForTest();
    const int index = combo->findData(name);
    QVERIFY2(index >= 0, qPrintable(name));
    combo->setCurrentIndex(index);
}

void openMenu(QMenu* menu)
{
    QVERIFY(menu);
    menu->popup(QPoint(20, 20));
    QTRY_VERIFY(menu->isVisible());
}

QAction* keyedAction(const QMenu* menu, const QString& key)
{
    for (QAction* action : menu->findChildren<QAction*>()) {
        if (action->property(pictura::MenuCustomization::kMenuKeyProperty).toString() == key) {
            return action;
        }
    }
    return nullptr;
}

QMenu* layersFlyout(pictura::PicturaMainWindow& window)
{
    for (pictura::PanelGroup* group : window.findChildren<pictura::PanelGroup*>()) {
        if (group->setCurrentPanel(QStringLiteral("layersPanel"))) {
            QToolButton* button = group->headerMenuButtonForTest();
            return button ? button->menu() : nullptr;
        }
    }
    return nullptr;
}

pictura::MenuSet makeSet(const QString& name, const QString& key, bool visible,
                         const QString& colour = QString())
{
    pictura::MenuSet set;
    set.name = name;
    set.items.insert(key, {visible, colour});
    return set;
}

pictura::WorkspaceRecord recordNamed(const QString& name)
{
    pictura::WorkspaceStore store;
    if (pictura::loadWorkspaceStore(&store)) {
        for (const pictura::WorkspaceRecord& record : store.workspaces) {
            if (record.name == name) {
                return record;
            }
        }
    }
    return {};
}

// Whether `action` is listed and shown in `menu` (a hidden item leaves it).
bool shown(const QMenu* menu, const QAction* action)
{
    return menu->actions().contains(const_cast<QAction*>(action)) && action->isVisible();
}

bool reddish(const QColor& c)
{
    return c.red() > c.green() + 30 && c.red() > c.blue() + 30;
}

} // namespace

class MenuCustomizationTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void editMenusOpensMenusTab();
    void editMenusHasDefaultShortcut();
    void applicationItemsGroupedByMenu();
    void panelItemsGroupedByPanel();
    void menusAndShortcutsStayVisible();
    void hiddenApplicationItemLeavesMenu();
    void hiddenPanelItemLeavesFlyout();
    void emptySubmenuHides();
    void showAllAppearsOnlyWithHiddenItems();
    void showAllRevealsForOneOpening();
    void ctrlOpeningReveals();
    void colourIsDrawn();
    void showMenuColorsOffDrawsNoColour();
    void setMenuListsMenuSets();
    void switchingLoadsMenuSet();
    void switchingModifiedSetAsks();
    void editMarksMenuSetModified();
    void saveSaveAsAndDelete();
    void invalidNamesRefused();
    void customizationSurvivesRelaunch();
    void missingMenuSetFallsBack();
    void workspaceCapturesMenuSet();
    void captureSavesEditedMenus();
    void switchingWorkspaceAppliesMenuSet();
    void missingCapturedMenuSetFallsBack();
    void essentialsRestoresDefaultMenus();

private:
    std::unique_ptr<pictura::test::ScopedStateHome> home_;
};

void MenuCustomizationTest::init()
{
    home_ = std::make_unique<pictura::test::ScopedStateHome>();
    QVERIFY(home_->isValid());
    // The offscreen platform keeps the modifiers of the last synthesized key
    // event, so a Ctrl shortcut press would leave every later menu revealed.
    pictura::MenuCustomization::setModifiersForTest([] { return Qt::NoModifier; });
}

void MenuCustomizationTest::cleanup()
{
    pictura::MenuCustomization::setModifiersForTest({});
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        if (auto* menu = qobject_cast<QMenu*>(widget)) {
            menu->hide();
        }
    }
    home_.reset();
}

// [mc_open]
void MenuCustomizationTest::editMenusOpensMenusTab()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runDialog(*window, pictura::command_ids::EditMenus, [](KeyboardShortcutsDialog& dialog) {
        auto* tabs = dialog.findChild<QTabWidget*>(QStringLiteral("shortcutsTabs"));
        QVERIFY(tabs);
        QVERIFY(tabs->isTabEnabled(1));
        QVERIFY(dialog.menusTabCurrent());
    }, false));
    QVERIFY(runDialog(*window, pictura::command_ids::EditKeyboardShortcuts,
                      [](KeyboardShortcutsDialog& dialog) { QVERIFY(!dialog.menusTabCurrent()); },
                      false));
}

// [mc_shortcut]
void MenuCustomizationTest::editMenusHasDefaultShortcut()
{
    auto registry = makeRegistry();
    const QString id = QString::fromLatin1(pictura::command_ids::EditMenus);
    QCOMPARE(registry->defaultShortcuts(id),
             QList<QKeySequence>{QKeySequence(Qt::CTRL | Qt::ALT | Qt::SHIFT | Qt::Key_M)});
    bool implemented = false;
    for (const pictura::CommandInfo& info : registry->describe()) {
        if (info.id == id) {
            implemented = info.implemented;
        }
    }
    QVERIFY(implemented);
}

// [mc_app_list]
void MenuCustomizationTest::applicationItemsGroupedByMenu()
{
    auto registry = makeRegistry();
    MenusTab tab(registry.get());
    QVERIFY(tab.hasRowForTest(kCopyKey));
    QCOMPARE(tab.rowGroupForTest(kCopyKey), QStringLiteral("Edit"));
    QVERIFY(tab.rowVisibleForTest(kCopyKey));
    QVERIFY(tab.rowColourForTest(kCopyKey).isEmpty());
}

// [mc_panel_list]
void MenuCustomizationTest::panelItemsGroupedByPanel()
{
    auto registry = makeRegistry();
    MenusTab tab(registry.get());
    QVERIFY(!tab.hasRowForTest(kNewLayerKey));
    tab.setScopeForTest(Scope::PanelMenus);
    QVERIFY(tab.hasRowForTest(kNewLayerKey));
    QCOMPARE(tab.rowGroupForTest(kNewLayerKey), QStringLiteral("Layers"));
    QVERIFY(!tab.hasRowForTest(kCopyKey));
}

// [mc_locked]
void MenuCustomizationTest::menusAndShortcutsStayVisible()
{
    auto registry = makeRegistry();
    MenusTab tab(registry.get());
    for (const char* id : {pictura::command_ids::EditMenus, pictura::command_ids::EditKeyboardShortcuts}) {
        const QString key = pictura::appMenuKey(QString::fromLatin1(id));
        QVERIFY2(tab.hasRowForTest(key), id);
        QVERIFY2(!tab.visibilityEditableForTest(key), id);
        QVERIFY2(tab.rowVisibleForTest(key), id);
    }
    QVERIFY(tab.visibilityEditableForTest(kCopyKey));
}

// [mc_hide_app]
void MenuCustomizationTest::hiddenApplicationItemLeavesMenu()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runMenusTab(*window, [](MenusTab& tab) { tab.setRowVisibleForTest(kNewKey, false); }));
    QMenu* file = window->registry()->menu({QStringLiteral("File")});
    openMenu(file);
    QAction* newAction = window->registry()->action(kNew);
    QVERIFY(newAction);
    QVERIFY(!shown(file, newAction));
    file->hide();

    int ran = 0;
    window->registry()->setHandler(kNew, [&ran]() { ++ran; });
    window->registry()->refresh();
    window->show();
    QVERIFY(QTest::qWaitForWindowActive(window.get()));
    QTest::keyClick(window.get(), Qt::Key_N, Qt::ControlModifier);
    QCOMPARE(ran, 1);
}

// [mc_hide_panel]
void MenuCustomizationTest::hiddenPanelItemLeavesFlyout()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runMenusTab(*window, [](MenusTab& tab) {
        tab.setScopeForTest(Scope::PanelMenus);
        tab.setRowVisibleForTest(kNewLayerKey, false);
    }));
    QMenu* flyout = layersFlyout(*window);
    openMenu(flyout);
    QAction* newLayer = keyedAction(flyout, kNewLayerKey);
    QVERIFY(newLayer);
    QVERIFY(!shown(flyout, newLayer));
    QVERIFY(flyout->actions().contains(pictura::MenuCustomization::showAllAction(flyout)));
}

// [mc_empty_submenu]
void MenuCustomizationTest::emptySubmenuHides()
{
    auto window = pictura::test::makeMainWindow();
    QStringList modeKeys;
    for (const pictura::CommandInfo& info : window->registry()->describe()) {
        if (info.path.size() == 3 && info.path.at(0) == QStringLiteral("Image")
            && info.path.at(1) == QStringLiteral("Mode")) {
            modeKeys << pictura::appMenuKey(info.id);
        }
    }
    QVERIFY(!modeKeys.isEmpty());
    QVERIFY(runMenusTab(*window, [&modeKeys](MenusTab& tab) {
        for (const QString& key : modeKeys) {
            tab.setRowVisibleForTest(key, false);
        }
    }));
    QMenu* image = window->registry()->menu({QStringLiteral("Image")});
    QMenu* mode = window->registry()->menu({QStringLiteral("Image"), QStringLiteral("Mode")});
    QVERIFY(mode);
    openMenu(image);
    QVERIFY(!mode->menuAction()->isVisible());
    image->hide();

    // One shown item brings the submenu back.
    QVERIFY(runMenusTab(*window, [&modeKeys](MenusTab& tab) {
        tab.setRowVisibleForTest(modeKeys.first(), true);
    }));
    openMenu(image);
    QVERIFY(mode->menuAction()->isVisible());
}

// [mc_show_all_item]
void MenuCustomizationTest::showAllAppearsOnlyWithHiddenItems()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runMenusTab(*window, [](MenusTab& tab) { tab.setRowVisibleForTest(kCopyKey, false); }));
    QMenu* edit = window->registry()->menu({QStringLiteral("Edit")});
    QMenu* file = window->registry()->menu({QStringLiteral("File")});
    openMenu(edit);
    QAction* showAll = pictura::MenuCustomization::showAllAction(edit);
    QVERIFY(showAll);
    QCOMPARE(edit->actions().last(), showAll);
    edit->hide();
    openMenu(file);
    QAction* fileShowAll = pictura::MenuCustomization::showAllAction(file);
    QVERIFY(!fileShowAll || !file->actions().contains(fileShowAll));
}

// [mc_show_all]
void MenuCustomizationTest::showAllRevealsForOneOpening()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runMenusTab(*window, [](MenusTab& tab) { tab.setRowVisibleForTest(kCopyKey, false); }));
    QMenu* edit = window->registry()->menu({QStringLiteral("Edit")});
    QAction* copy = window->registry()->action(kCopy);
    openMenu(edit);
    QVERIFY(!shown(edit, copy));
    QAction* showAll = pictura::MenuCustomization::showAllAction(edit);
    edit->hide();
    showAll->trigger();
    QTRY_VERIFY(edit->isVisible());
    QVERIFY(shown(edit, copy));
    QVERIFY(!edit->actions().contains(showAll));
    edit->hide();
    openMenu(edit);
    QVERIFY(!shown(edit, copy));
    QCOMPARE(edit->actions().last(), showAll);
}

// [mc_ctrl_open]
void MenuCustomizationTest::ctrlOpeningReveals()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runMenusTab(*window, [](MenusTab& tab) { tab.setRowVisibleForTest(kCopyKey, false); }));
    QMenu* edit = window->registry()->menu({QStringLiteral("Edit")});
    QAction* copy = window->registry()->action(kCopy);
    pictura::MenuCustomization::setModifiersForTest([] { return Qt::ControlModifier; });
    openMenu(edit);
    QVERIFY(shown(edit, copy));
    QAction* showAll = pictura::MenuCustomization::showAllAction(edit);
    QVERIFY(!showAll || !edit->actions().contains(showAll));
    edit->hide();
    pictura::MenuCustomization::setModifiersForTest([] { return Qt::NoModifier; });
    openMenu(edit);
    QVERIFY(!shown(edit, copy));
}

// [mc_colour]
void MenuCustomizationTest::colourIsDrawn()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runMenusTab(*window, [](MenusTab& tab) {
        tab.setRowColourForTest(kCopyKey, QStringLiteral("red"));
        QCOMPARE(tab.rowColourForTest(kCopyKey), QStringLiteral("red"));
    }));
    QMenu* edit = window->registry()->menu({QStringLiteral("Edit")});
    QAction* copy = window->registry()->action(kCopy);
    openMenu(edit);
    QCOMPARE(pictura::MenuCustomization::actionColour(copy), pictura::menuColour(QStringLiteral("red")));
    const QRect row = edit->actionGeometry(copy);
    const QImage image = edit->grab().toImage();
    const QColor sample = image.pixelColor(row.left() + 4, row.center().y());
    QVERIFY2(reddish(sample), qPrintable(sample.name()));
}

// [mc_colour_off]
void MenuCustomizationTest::showMenuColorsOffDrawsNoColour()
{
    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(runMenusTab(*window, [](MenusTab& tab) {
            tab.setRowColourForTest(kCopyKey, QStringLiteral("red"));
        }));
        QVERIFY(window->registry()->dispatch(
            QString::fromLatin1(pictura::command_ids::EditPreferencesInterface)));
        auto* dialog = window->findChild<pictura::PreferencesDialog*>();
        QVERIFY(dialog);
        auto* box = dialog->findChild<QCheckBox*>(QStringLiteral("preferences_showMenuColors"));
        QVERIFY(box);
        QVERIFY(box->isChecked());
        box->setChecked(false);
        dialog->close();

        QMenu* edit = window->registry()->menu({QStringLiteral("Edit")});
        QAction* copy = window->registry()->action(kCopy);
        openMenu(edit);
        QVERIFY(!pictura::MenuCustomization::actionColour(copy).isValid());
        const QRect row = edit->actionGeometry(copy);
        const QColor sample = edit->grab().toImage().pixelColor(row.left() + 4, row.center().y());
        QVERIFY2(!reddish(sample), qPrintable(sample.name()));
        edit->hide();
    }
    QVERIFY(!pictura::loadPreferences().showMenuColors);
    auto relaunched = pictura::test::makeMainWindow();
    QVERIFY(!relaunched->menuSetsForTest().customization().showColours());
}

// [mc_set_menu]
void MenuCustomizationTest::setMenuListsMenuSets()
{
    QVERIFY(pictura::saveMenuSet(makeSet(QStringLiteral("Zeta"), kCopyKey, false)));
    QVERIFY(pictura::saveMenuSet(makeSet(QStringLiteral("alpha"), kCopyKey, false)));
    auto registry = makeRegistry();
    MenusTab tab(registry.get());
    QComboBox* combo = tab.setComboForTest();
    QCOMPARE(combo->count(), 3);
    QCOMPARE(combo->itemData(0).toString(), QString());
    QCOMPARE(combo->itemData(1).toString(), QStringLiteral("alpha"));
    QCOMPARE(combo->itemData(2).toString(), QStringLiteral("Zeta"));
    QVERIFY(!tab.findChild<QPushButton*>(QStringLiteral("menusDeleteSet"))->isEnabled());
}

// [mc_switch]
void MenuCustomizationTest::switchingLoadsMenuSet()
{
    QVERIFY(pictura::saveMenuSet(makeSet(QStringLiteral("Lean"), kCopyKey, false)));
    auto registry = makeRegistry();
    MenusTab tab(registry.get());
    chooseSet(tab, QStringLiteral("Lean"));
    QCOMPARE(tab.activeSet(), QStringLiteral("Lean"));
    QVERIFY(!tab.rowVisibleForTest(kCopyKey));
    QVERIFY(tab.rowVisibleForTest(kNewKey));
    QCOMPARE(tab.setLabelForTest(), QStringLiteral("Lean"));
}

// [mc_switch_prompt]
void MenuCustomizationTest::switchingModifiedSetAsks()
{
    QVERIFY(pictura::saveMenuSet(makeSet(QStringLiteral("Lean"), kCopyKey, false)));
    QVERIFY(pictura::saveMenuSet(makeSet(QStringLiteral("Other"), kNewKey, false)));
    auto registry = makeRegistry();
    MenusTab tab(registry.get());
    tab.setState(QStringLiteral("Lean"), {{kCopyKey, {false, QString()}}});
    tab.setRowColourForTest(kNewKey, QStringLiteral("blue"));
    answerBox(QMessageBox::Cancel);
    chooseSet(tab, QStringLiteral("Other"));
    QCOMPARE(tab.activeSet(), QStringLiteral("Lean"));
    QCOMPARE(tab.rowColourForTest(kNewKey), QStringLiteral("blue"));
    QCOMPARE(tab.setComboForTest()->currentData().toString(), QStringLiteral("Lean"));

    answerBox(QMessageBox::Save);
    chooseSet(tab, QStringLiteral("Other"));
    QCOMPARE(tab.activeSet(), QStringLiteral("Other"));
    pictura::MenuSet lean;
    QVERIFY(pictura::loadMenuSet(QStringLiteral("Lean"), &lean));
    QCOMPARE(lean.items.value(kNewKey).colour, QStringLiteral("blue"));
}

// [mc_modified]
void MenuCustomizationTest::editMarksMenuSetModified()
{
    auto registry = makeRegistry();
    MenusTab tab(registry.get());
    QCOMPARE(tab.setLabelForTest(), pictura::defaultShortcutSetLabel());
    tab.setRowColourForTest(kCopyKey, QStringLiteral("green"));
    QVERIFY2(tab.setLabelForTest().endsWith(QStringLiteral("(modified)")),
             qPrintable(tab.setLabelForTest()));
    tab.setRowColourForTest(kCopyKey, QString());
    QCOMPARE(tab.setLabelForTest(), pictura::defaultShortcutSetLabel());
}

// [mc_save]
void MenuCustomizationTest::saveSaveAsAndDelete()
{
    auto registry = makeRegistry();
    MenusTab tab(registry.get());
    tab.setRowVisibleForTest(kCopyKey, false);
    answerName(QStringLiteral("A"));
    click(tab, "menusSaveSet");
    QCOMPARE(tab.activeSet(), QStringLiteral("A"));
    pictura::MenuSet a;
    QVERIFY(pictura::loadMenuSet(QStringLiteral("A"), &a));
    QCOMPARE(QStringList(a.items.keys()), QStringList{kCopyKey});

    tab.setRowColourForTest(kNewKey, QStringLiteral("violet"));
    answerName(QStringLiteral("B"));
    click(tab, "menusSaveSetAs");
    QCOMPARE(tab.activeSet(), QStringLiteral("B"));
    pictura::MenuSet b;
    QVERIFY(pictura::loadMenuSet(QStringLiteral("B"), &b));
    QCOMPARE(b.items.size(), 2);
    QVERIFY(pictura::loadMenuSet(QStringLiteral("A"), &a));
    QCOMPARE(a.items.size(), 1);

    answerBox(QMessageBox::Yes);
    click(tab, "menusDeleteSet");
    QVERIFY(!pictura::menuSetExists(QStringLiteral("B")));
    QVERIFY(tab.activeSet().isEmpty());
    QVERIFY(tab.items().isEmpty());
    QVERIFY(tab.rowVisibleForTest(kCopyKey));
}

// [mc_name_refused]
void MenuCustomizationTest::invalidNamesRefused()
{
    auto registry = makeRegistry();
    MenusTab tab(registry.get());
    tab.setRowVisibleForTest(kCopyKey, false);
    for (const QString& name : {QString(), QString(65, QLatin1Char('x')), QStringLiteral("Photoshop Defaults")}) {
        answerName(name);
        click(tab, "menusSaveSetAs");
        QVERIFY2(!tab.noticeForTest().isEmpty(), qPrintable(name));
        QVERIFY(tab.activeSet().isEmpty());
    }
    QVERIFY(pictura::menuSetNames().isEmpty());
}

// [mc_persisted]
void MenuCustomizationTest::customizationSurvivesRelaunch()
{
    QVERIFY(pictura::saveMenuSet(makeSet(QStringLiteral("Lean"), kNewKey, false)));
    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(runMenusTab(*window, [](MenusTab& tab) {
            chooseSet(tab, QStringLiteral("Lean"));
            tab.setRowVisibleForTest(kCopyKey, false);
        }));
        QCOMPARE(window->menuSetsForTest().name(), QStringLiteral("Lean"));
    }
    QCOMPARE(pictura::loadPreferences().menuSet, QStringLiteral("Lean"));
    auto relaunched = pictura::test::makeMainWindow();
    QCOMPARE(relaunched->menuSetsForTest().name(), QStringLiteral("Lean"));
    QMenu* edit = relaunched->registry()->menu({QStringLiteral("Edit")});
    openMenu(edit);
    QVERIFY(!shown(edit, relaunched->registry()->action(kCopy)));
    edit->hide();
    QVERIFY(runMenusTab(*relaunched, [](MenusTab& tab) {
        QCOMPARE(tab.activeSet(), QStringLiteral("Lean"));
        QVERIFY(tab.setLabelForTest().endsWith(QStringLiteral("(modified)")));
        QVERIFY(!tab.rowVisibleForTest(kNewKey));
        QVERIFY(!tab.rowVisibleForTest(kCopyKey));
    }, false));
}

// [mc_missing_set]
void MenuCustomizationTest::missingMenuSetFallsBack()
{
    QVERIFY(pictura::saveMenuSet(makeSet(QStringLiteral("Lean"), kCopyKey, false)));
    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(runMenusTab(*window, [](MenusTab& tab) { chooseSet(tab, QStringLiteral("Lean")); }));
    }
    QVERIFY(pictura::deleteMenuSet(QStringLiteral("Lean")));
    auto relaunched = pictura::test::makeMainWindow();
    QVERIFY(relaunched->menuSetsForTest().name().isEmpty());
    QMenu* edit = relaunched->registry()->menu({QStringLiteral("Edit")});
    openMenu(edit);
    QVERIFY(shown(edit, relaunched->registry()->action(kCopy)));
}

// [mc_ws_capture]
void MenuCustomizationTest::workspaceCapturesMenuSet()
{
    QVERIFY(pictura::saveMenuSet(makeSet(QStringLiteral("Lean"), kCopyKey, false)));
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runMenusTab(*window, [](MenusTab& tab) { chooseSet(tab, QStringLiteral("Lean")); }));
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Wide"), false, true));
    const pictura::WorkspaceRecord record = recordNamed(QStringLiteral("Wide"));
    QVERIFY(record.capturesMenus);
    QCOMPARE(record.menuSet, QStringLiteral("Lean"));
    QVERIFY(!record.capturesShortcuts);
    QCOMPARE(pictura::menuSetNames(), QStringList{QStringLiteral("Lean")});

    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Plain")));
    QVERIFY(!recordNamed(QStringLiteral("Plain")).capturesMenus);
}

// [mc_ws_capture_modified]
void MenuCustomizationTest::captureSavesEditedMenus()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runMenusTab(*window, [](MenusTab& tab) { tab.setRowVisibleForTest(kCopyKey, false); }));
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Macro"), false, true));
    QCOMPARE(window->menuSetsForTest().name(), QStringLiteral("Macro"));
    QCOMPARE(recordNamed(QStringLiteral("Macro")).menuSet, QStringLiteral("Macro"));
    pictura::MenuSet saved;
    QVERIFY(pictura::loadMenuSet(QStringLiteral("Macro"), &saved));
    QVERIFY(!saved.items.value(kCopyKey).visible);
}

// [mc_ws_switch]
void MenuCustomizationTest::switchingWorkspaceAppliesMenuSet()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runMenusTab(*window, [](MenusTab& tab) { tab.setRowVisibleForTest(kCopyKey, false); }));
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Macro"), false, true));
    window->switchWorkspaceForTest(QStringLiteral("Painting"));
    QVERIFY(runMenusTab(*window, [](MenusTab& tab) { chooseSet(tab, QString()); }));
    QVERIFY(window->menuSetsForTest().items().isEmpty());

    window->switchWorkspaceForTest(QStringLiteral("Macro"));
    QCOMPARE(window->menuSetsForTest().name(), QStringLiteral("Macro"));
    QMenu* edit = window->registry()->menu({QStringLiteral("Edit")});
    openMenu(edit);
    QVERIFY(!shown(edit, window->registry()->action(kCopy)));
}

// [mc_ws_missing]
void MenuCustomizationTest::missingCapturedMenuSetFallsBack()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runMenusTab(*window, [](MenusTab& tab) { tab.setRowVisibleForTest(kCopyKey, false); }));
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Macro"), false, true));
    window->switchWorkspaceForTest(QStringLiteral("Painting"));
    QVERIFY(pictura::deleteMenuSet(QStringLiteral("Macro")));
    window->switchWorkspaceForTest(QStringLiteral("Macro"));
    QVERIFY(window->menuSetsForTest().name().isEmpty());
    QVERIFY(window->menuSetsForTest().items().isEmpty());
    const QString message = window->statusBar()->currentMessage();
    QVERIFY2(message.contains(QStringLiteral("\"Macro\"")), qPrintable(message));
}

// [mc_essentials]
void MenuCustomizationTest::essentialsRestoresDefaultMenus()
{
    QVERIFY(pictura::saveMenuSet(makeSet(QStringLiteral("Lean"), kCopyKey, false)));
    auto window = pictura::test::makeMainWindow();
    QVERIFY(runMenusTab(*window, [](MenusTab& tab) { chooseSet(tab, QStringLiteral("Lean")); }));
    QMenu* edit = window->registry()->menu({QStringLiteral("Edit")});
    QAction* copy = window->registry()->action(kCopy);
    openMenu(edit);
    QVERIFY(!shown(edit, copy));
    edit->hide();
    QVERIFY(window->registry()->dispatch(
        QString::fromLatin1(pictura::command_ids::WindowWorkspaceEssentials)));
    QVERIFY(window->menuSetsForTest().name().isEmpty());
    QVERIFY(window->menuSetsForTest().items().isEmpty());
    openMenu(edit);
    QVERIFY(shown(edit, copy));
}

PICTURA_QT_TEST_MAIN(MenuCustomizationTest)
#include "tst_menu_customization.moc"
