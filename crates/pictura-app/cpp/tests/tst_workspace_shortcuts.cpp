// User workspaces as registry commands (#1714): their commands, Rename
// Workspace, shortcuts that survive relaunch and rename, the Menus tab, and the
// delete scrub of every saved shortcut and menu set.

#include <QtTest/QtTest>

#include <QtCore/QFile>
#include <QtCore/QJsonArray>
#include <QtCore/QPointer>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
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
#include "preferences.h"
#include "shortcut_sets.h"
#include "tools.h"
#include "workspace_store.h"

#include "qt_test_support.h"

using pictura::KeyboardShortcutsDialog;
using pictura::MenusTab;

namespace {

const QString kNew = QString::fromLatin1(pictura::command_ids::FileNew);
const QString kRename = QString::fromLatin1(pictura::command_ids::WindowWorkspaceRename);
const QString kAlpha = QStringLiteral("Alpha");
const QString kGamma = QStringLiteral("Gamma");
const QString kEssentials = QStringLiteral("Essentials");

QKeySequence key(const char* text) { return QKeySequence(QLatin1String(text)); }

QMenu* workspaceMenu(pictura::PicturaMainWindow& window)
{
    return window.registry()->menu({QStringLiteral("Window"), QStringLiteral("Workspace")});
}

bool inRegistry(pictura::PicturaMainWindow& window, const QString& id, pictura::CommandInfo* out = nullptr)
{
    for (const pictura::CommandInfo& info : window.registry()->describe()) {
        if (info.id == id) {
            if (out) {
                *out = info;
            }
            return true;
        }
    }
    return false;
}

// The named user workspace's registry command id (empty when none).
QString commandIdFor(pictura::PicturaMainWindow& window, const QString& name)
{
    for (const pictura::CommandInfo& info : window.registry()->describe()) {
        if (info.id.startsWith(QStringLiteral("window.workspace.user-")) && info.label == name) {
            return info.id;
        }
    }
    return QString();
}

QStringList menuTexts(pictura::PicturaMainWindow& window)
{
    QStringList texts;
    for (QAction* action : workspaceMenu(window)->actions()) {
        texts.append(action->isSeparator() ? QStringLiteral("---") : action->text());
    }
    return texts;
}

QByteArray readBytes(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// Answers the next modal widget a handler accepts, from a timer: the nested
// exec loop of the dialog hides the caller.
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

// Runs Window > Workspace > Rename Workspace…: picks `name` in the chooser
// and enters `newName`. Returns false when a warning refused the name; the
// chooser's choices go to `choices`.
bool renameViaMenu(pictura::PicturaMainWindow& window, const QString& name, const QString& newName,
                   QStringList* choices = nullptr)
{
    int step = 0;
    bool refused = false;
    QPointer<QWidget> handled;
    auto* timer = new QTimer(qApp);
    timer->setInterval(5);
    QObject::connect(timer, &QTimer::timeout, timer, [&]() {
        QWidget* modal = QApplication::activeModalWidget();
        if (!modal || modal == handled) {
            return;
        }
        handled = modal;
        if (auto* input = qobject_cast<QInputDialog*>(modal)) {
            if (step == 0 && choices) {
                *choices = input->comboBoxItems();
            }
            input->setTextValue(step == 0 ? name : newName);
            ++step;
            input->accept();
        } else if (auto* box = qobject_cast<QMessageBox*>(modal)) {
            refused = true;
            box->accept();
        }
    });
    timer->start();
    window.registry()->dispatch(QString::fromLatin1(pictura::command_ids::WindowWorkspaceRename));
    timer->stop();
    timer->deleteLater();
    return step == 2 && !refused;
}

void click(KeyboardShortcutsDialog& dialog, const char* button)
{
    QPushButton* found = dialog.buttonForTest(QLatin1String(button));
    QVERIFY2(found, button);
    QVERIFY2(found->isEnabled(), button);
    found->click();
}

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

bool runShortcuts(pictura::PicturaMainWindow& window,
                  const std::function<void(KeyboardShortcutsDialog&)>& body, bool accept = true)
{
    return runDialog(window, pictura::command_ids::EditKeyboardShortcuts, body, accept);
}

bool runMenusTab(pictura::PicturaMainWindow& window, const std::function<void(MenusTab&)>& body)
{
    return runDialog(window, pictura::command_ids::EditMenus,
                     [&](KeyboardShortcutsDialog& dialog) { body(*dialog.menusTab()); });
}

// Binds `command` to Ctrl+Shift+F8 in the dialog and accepts it.
void bindF8(KeyboardShortcutsDialog& dialog, const QString& command)
{
    QVERIFY(dialog.selectRowForTest(command));
    QWidget* field = dialog.captureFieldForTest();
    QVERIFY(field);
    QTest::keyClick(field, Qt::Key_F8, Qt::ControlModifier | Qt::ShiftModifier);
    click(dialog, "shortcutsAccept");
}

void chooseSet(KeyboardShortcutsDialog& dialog, const QString& name)
{
    QComboBox* combo = dialog.setComboForTest();
    const int index = combo->findData(name);
    QVERIFY2(index >= 0, qPrintable(name));
    combo->setCurrentIndex(index);
}

void pressF8(pictura::PicturaMainWindow& window)
{
    window.show();
    window.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&window));
    QTest::keyClick(&window, Qt::Key_F8, Qt::ControlModifier | Qt::ShiftModifier);
}

// Opens Window, then Window > Workspace, so the menu customization prepares both.
void openWorkspaceMenu(pictura::PicturaMainWindow& window)
{
    QMenu* top = window.registry()->menu({QStringLiteral("Window")});
    QVERIFY(top);
    top->popup(QPoint(20, 20));
    QTRY_VERIFY(top->isVisible());
    top->hide();
    QMenu* menu = workspaceMenu(window);
    QVERIFY(menu);
    menu->popup(QPoint(20, 20));
    QTRY_VERIFY(menu->isVisible());
}

bool shown(const QMenu* menu, const QAction* action)
{
    return action && menu->actions().contains(const_cast<QAction*>(action)) && action->isVisible();
}

pictura::ShortcutSet bindingSet(const QString& name, const QMap<QString, QString>& bindings)
{
    pictura::ShortcutSet set;
    set.name = name;
    for (auto it = bindings.cbegin(); it != bindings.cend(); ++it) {
        set.commands.insert(it.key(), {it.value()});
    }
    return set;
}

} // namespace

class WorkspaceShortcutsTest : public QObject {
    Q_OBJECT

private Q_SLOTS:
    void init();
    void cleanup();

    void creatingWorkspaceAddsCommand();
    void commandSwitchesWorkspace();
    void deletingWorkspaceRemovesCommand();
    void commandExistsAfterRestart();
    void renameKeepsPositionAndId();
    void renamingActiveWorkspaceUpdatesChrome();
    void invalidRenameIsRefused();
    void renameNeedsUserWorkspace();
    void renameSurvivesRestart();
    void shortcutsDialogListsUserWorkspace();
    void userWorkspaceTakesShortcut();
    void bindingSurvivesRelaunch();
    void bindingFollowsRename();
    void shortcutSetCarriesBinding();
    void deleteFreesLiveBinding();
    void deleteScrubsSavedShortcutSets();
    void reusedIdStartsUnbound();
    void menusTabListsUserWorkspace();
    void hiddenUserWorkspaceLeavesMenu();
    void deleteScrubsMenuSets();

private:
    std::unique_ptr<pictura::test::ScopedStateHome> home_;
};

void WorkspaceShortcutsTest::init()
{
    home_ = std::make_unique<pictura::test::ScopedStateHome>();
    QVERIFY(home_->isValid());
    pictura::MenuCustomization::setModifiersForTest([] { return Qt::NoModifier; });
}

void WorkspaceShortcutsTest::cleanup()
{
    pictura::MenuCustomization::setModifiersForTest({});
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        if (auto* menu = qobject_cast<QMenu*>(widget)) {
            menu->hide();
        }
    }
    pictura::resetToolShortcuts();
    home_.reset();
}

// [wsc_command_added]
void WorkspaceShortcutsTest::creatingWorkspaceAddsCommand()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    const QString id = commandIdFor(*window, kAlpha);
    QVERIFY(id.startsWith(QStringLiteral("window.workspace.user-")));
    pictura::CommandInfo info;
    QVERIFY(inRegistry(*window, id, &info));
    QCOMPARE(info.label, kAlpha);
    QCOMPARE(info.path, (QStringList{QStringLiteral("Window"), QStringLiteral("Workspace"), kAlpha}));
    const QStringList texts = menuTexts(*window);
    QCOMPARE(texts.count(kAlpha), 1);
    QVERIFY(texts.indexOf(kAlpha) > texts.indexOf(QStringLiteral("Typography")));
    QVERIFY(texts.indexOf(kAlpha) < texts.indexOf(QStringLiteral("---")));
}

// [wsc_command_runs]
void WorkspaceShortcutsTest::commandSwitchesWorkspace()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    window->switchWorkspaceForTest(kEssentials);
    const QString id = commandIdFor(*window, kAlpha);
    QVERIFY(window->registry()->dispatch(id));
    QCOMPARE(window->activeWorkspaceForTest(), kAlpha);
    window->registry()->refresh();
    QVERIFY(window->registry()->action(id)->isChecked());
}

// [wsc_command_removed]
void WorkspaceShortcutsTest::deletingWorkspaceRemovesCommand()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    const QString id = commandIdFor(*window, kAlpha);
    window->switchWorkspaceForTest(kEssentials);
    QVERIFY(window->deleteWorkspaceForTest(kAlpha));
    QVERIFY(!inRegistry(*window, id));
    QVERIFY(window->registry()->action(id) == nullptr);
    QVERIFY(!menuTexts(*window).contains(kAlpha));
}

// [wsc_command_restart]
void WorkspaceShortcutsTest::commandExistsAfterRestart()
{
    QString id;
    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window->createWorkspaceForTest(kAlpha));
        id = commandIdFor(*window, kAlpha);
    }
    auto relaunched = pictura::test::makeMainWindow();
    QCOMPARE(commandIdFor(*relaunched, kAlpha), id);
    pictura::CommandInfo info;
    QVERIFY(inRegistry(*relaunched, id, &info));
    QCOMPARE(info.label, kAlpha);
    QCOMPARE(menuTexts(*relaunched).count(kAlpha), 1);
}

// [wsr_rename]
void WorkspaceShortcutsTest::renameKeepsPositionAndId()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Beta")));
    const QString id = commandIdFor(*window, kAlpha);
    const int position = menuTexts(*window).indexOf(kAlpha);
    QVERIFY(renameViaMenu(*window, kAlpha, kGamma));
    const QStringList texts = menuTexts(*window);
    QCOMPARE(texts.indexOf(kGamma), position);
    QVERIFY(!texts.contains(kAlpha));
    QCOMPARE(commandIdFor(*window, kGamma), id);
    pictura::CommandInfo info;
    QVERIFY(inRegistry(*window, id, &info));
    QCOMPARE(info.label, kGamma);
}

// [wsr_active]
void WorkspaceShortcutsTest::renamingActiveWorkspaceUpdatesChrome()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    QCOMPARE(window->activeWorkspaceForTest(), kAlpha);
    QVERIFY(renameViaMenu(*window, kAlpha, kGamma));
    QCOMPARE(window->activeWorkspaceForTest(), kGamma);
    window->registry()->refresh();
    QVERIFY(window->registry()->action(commandIdFor(*window, kGamma))->isChecked());
    auto* switcher = window->findChild<QToolButton*>(QStringLiteral("workspaceSwitcher"));
    QVERIFY(switcher);
    QCOMPARE(switcher->text(), kGamma);
    QCOMPARE(window->registry()
                 ->action(QString::fromLatin1(pictura::command_ids::WindowWorkspaceReset))
                 ->text(),
             QStringLiteral("Reset Gamma"));
}

// [wsr_refused]
void WorkspaceShortcutsTest::invalidRenameIsRefused()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Beta")));
    for (const QString& bad : {QString(), QStringLiteral("   "), QStringLiteral("Painting"),
                               QStringLiteral("Beta")}) {
        QVERIFY2(!renameViaMenu(*window, kAlpha, bad), qPrintable(bad));
    }
    QVERIFY(window->userWorkspacesForTest().contains(kAlpha));
    QVERIFY(menuTexts(*window).contains(kAlpha));
    QStringList choices;
    QVERIFY(renameViaMenu(*window, kAlpha, kAlpha, &choices));
    QCOMPARE(choices, (QStringList{kAlpha, QStringLiteral("Beta")}));
}

// [wsr_unavailable]
void WorkspaceShortcutsTest::renameNeedsUserWorkspace()
{
    auto window = pictura::test::makeMainWindow();
    window->registry()->refresh();
    QAction* rename = window->registry()->action(kRename);
    QVERIFY(rename);
    QVERIFY(!rename->isEnabled());
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    window->registry()->refresh();
    QVERIFY(rename->isEnabled());
}

// [wsr_restart]
void WorkspaceShortcutsTest::renameSurvivesRestart()
{
    QJsonArray layout;
    QString recordId;
    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window->createWorkspaceForTest(kAlpha));
        window->switchWorkspaceForTest(kEssentials);
        pictura::WorkspaceStore store;
        QVERIFY(pictura::loadWorkspaceStore(&store));
        for (const pictura::WorkspaceRecord& record : store.workspaces) {
            if (record.name == kAlpha) {
                layout = record.layout;
                recordId = record.id;
            }
        }
        QVERIFY(!recordId.isEmpty());
        QVERIFY(renameViaMenu(*window, kAlpha, kGamma));
    }
    auto relaunched = pictura::test::makeMainWindow();
    QVERIFY(relaunched->userWorkspacesForTest().contains(kGamma));
    QVERIFY(!relaunched->userWorkspacesForTest().contains(kAlpha));
    pictura::WorkspaceStore store;
    QVERIFY(pictura::loadWorkspaceStore(&store));
    bool found = false;
    for (const pictura::WorkspaceRecord& record : store.workspaces) {
        if (record.name == kGamma) {
            found = true;
            QCOMPARE(record.id, recordId);
            QCOMPARE(record.layout, layout);
        }
    }
    QVERIFY(found);
}

// [kss_user_ws_listed]
void WorkspaceShortcutsTest::shortcutsDialogListsUserWorkspace()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    const QString id = commandIdFor(*window, kAlpha);
    QVERIFY(runShortcuts(*window, [&id](KeyboardShortcutsDialog& dialog) {
        QVERIFY(dialog.selectRowForTest(id));
        QCOMPARE(dialog.rowLabelForTest(id), kAlpha);
        QVERIFY(dialog.rowGroupForTest(id).contains(QStringLiteral("Workspace")));
    }, false));
}

// [kss_user_ws_shortcut]
void WorkspaceShortcutsTest::userWorkspaceTakesShortcut()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    const QString id = commandIdFor(*window, kAlpha);
    QVERIFY(runShortcuts(*window, [&id](KeyboardShortcutsDialog& dialog) { bindF8(dialog, id); }));
    QCOMPARE(window->registry()->shortcuts(id), QList<QKeySequence>{key("Ctrl+Shift+F8")});
    window->switchWorkspaceForTest(kEssentials);
    pressF8(*window);
    QCOMPARE(window->activeWorkspaceForTest(), kAlpha);
}

// [kss_user_ws_persisted]
void WorkspaceShortcutsTest::bindingSurvivesRelaunch()
{
    QString id;
    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window->createWorkspaceForTest(kAlpha));
        id = commandIdFor(*window, kAlpha);
        QVERIFY(runShortcuts(*window, [&id](KeyboardShortcutsDialog& dialog) { bindF8(dialog, id); }));
        window->switchWorkspaceForTest(kEssentials);
    }
    pictura::resetToolShortcuts();
    auto relaunched = pictura::test::makeMainWindow();
    QCOMPARE(relaunched->registry()->shortcuts(id), QList<QKeySequence>{key("Ctrl+Shift+F8")});
    QCOMPARE(relaunched->activeWorkspaceForTest(), kEssentials);
    pressF8(*relaunched);
    QCOMPARE(relaunched->activeWorkspaceForTest(), kAlpha);
}

// [kss_user_ws_rename]
void WorkspaceShortcutsTest::bindingFollowsRename()
{
    QString id;
    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window->createWorkspaceForTest(kAlpha));
        id = commandIdFor(*window, kAlpha);
        QVERIFY(runShortcuts(*window, [&id](KeyboardShortcutsDialog& dialog) { bindF8(dialog, id); }));
        QVERIFY(renameViaMenu(*window, kAlpha, kGamma));
        window->switchWorkspaceForTest(kEssentials);
    }
    pictura::resetToolShortcuts();
    auto relaunched = pictura::test::makeMainWindow();
    QCOMPARE(commandIdFor(*relaunched, kGamma), id);
    QVERIFY(runShortcuts(*relaunched, [&id](KeyboardShortcutsDialog& dialog) {
        QCOMPARE(dialog.rowLabelForTest(id), kGamma);
        QCOMPARE(dialog.rowShortcutForTest(id), QStringLiteral("Ctrl+Shift+F8"));
    }, false));
    pressF8(*relaunched);
    QCOMPARE(relaunched->activeWorkspaceForTest(), kGamma);
}

// [kss_user_ws_set]
void WorkspaceShortcutsTest::shortcutSetCarriesBinding()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    const QString id = commandIdFor(*window, kAlpha);
    QVERIFY(pictura::saveShortcutSet(
        bindingSet(QStringLiteral("Keys"), {{id, QStringLiteral("Ctrl+Shift+F8")}})));
    QVERIFY(runShortcuts(*window, [&id](KeyboardShortcutsDialog& dialog) {
        chooseSet(dialog, QString());
        QVERIFY(dialog.rowShortcutForTest(id).isEmpty());
        chooseSet(dialog, QStringLiteral("Keys"));
        QCOMPARE(dialog.rowShortcutForTest(id), QStringLiteral("Ctrl+Shift+F8"));
    }));
    QCOMPARE(window->registry()->shortcuts(id), QList<QKeySequence>{key("Ctrl+Shift+F8")});
}

// [kss_user_ws_delete_live]
void WorkspaceShortcutsTest::deleteFreesLiveBinding()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    const QString id = commandIdFor(*window, kAlpha);
    QVERIFY(runShortcuts(*window, [&id](KeyboardShortcutsDialog& dialog) { bindF8(dialog, id); }));
    QVERIFY(pictura::loadPreferences().shortcuts.contains(id));
    window->switchWorkspaceForTest(kEssentials);
    QVERIFY(window->deleteWorkspaceForTest(kAlpha));
    QVERIFY(window->registry()->commandForShortcut(key("Ctrl+Shift+F8")).isEmpty());
    QVERIFY(!pictura::loadPreferences().shortcuts.contains(id));
}

// [kss_user_ws_delete_sets]
void WorkspaceShortcutsTest::deleteScrubsSavedShortcutSets()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    const QString id = commandIdFor(*window, kAlpha);
    for (const QString& name : {QStringLiteral("One"), QStringLiteral("Two")}) {
        QVERIFY(pictura::saveShortcutSet(bindingSet(
            name, {{id, QStringLiteral("Ctrl+Shift+F8")}, {kNew, QStringLiteral("Ctrl+Alt+N")}})));
    }
    QVERIFY(pictura::saveShortcutSet(
        bindingSet(QStringLiteral("Three"), {{kNew, QStringLiteral("Ctrl+Alt+N")}})));
    const QByteArray three = readBytes(pictura::shortcutSetFilePath(QStringLiteral("Three")));
    QVERIFY(!three.isEmpty());

    window->switchWorkspaceForTest(kEssentials);
    QVERIFY(window->deleteWorkspaceForTest(kAlpha));
    for (const QString& name : {QStringLiteral("One"), QStringLiteral("Two")}) {
        pictura::ShortcutSet set;
        QVERIFY(pictura::loadShortcutSet(name, &set));
        QVERIFY2(!set.commands.contains(id), qPrintable(name));
        QCOMPARE(set.commands.value(kNew), QStringList{QStringLiteral("Ctrl+Alt+N")});
    }
    QCOMPARE(readBytes(pictura::shortcutSetFilePath(QStringLiteral("Three"))), three);
}

// [kss_user_ws_delete_reuse]
void WorkspaceShortcutsTest::reusedIdStartsUnbound()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    const QString id = commandIdFor(*window, kAlpha);
    QVERIFY(runShortcuts(*window, [&id](KeyboardShortcutsDialog& dialog) { bindF8(dialog, id); }));
    QVERIFY(pictura::saveShortcutSet(
        bindingSet(QStringLiteral("Keys"), {{id, QStringLiteral("Ctrl+Shift+F8")}})));
    window->switchWorkspaceForTest(kEssentials);
    QVERIFY(window->deleteWorkspaceForTest(kAlpha));

    QVERIFY(window->createWorkspaceForTest(QStringLiteral("Beta")));
    QCOMPARE(commandIdFor(*window, QStringLiteral("Beta")), id);
    QVERIFY(window->registry()->shortcuts(id).isEmpty());
    QVERIFY(runShortcuts(*window, [&id](KeyboardShortcutsDialog& dialog) {
        chooseSet(dialog, QStringLiteral("Keys"));
        QVERIFY(dialog.rowShortcutForTest(id).isEmpty());
    }, false));
}

// [mc_user_ws_listed]
void WorkspaceShortcutsTest::menusTabListsUserWorkspace()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    const QString itemKey = pictura::appMenuKey(commandIdFor(*window, kAlpha));
    QVERIFY(runMenusTab(*window, [&itemKey](MenusTab& tab) {
        QVERIFY(tab.hasRowForTest(itemKey));
        QVERIFY(tab.rowGroupForTest(itemKey).contains(QStringLiteral("Workspace")));
    }));
}

// [mc_user_ws_hidden]
void WorkspaceShortcutsTest::hiddenUserWorkspaceLeavesMenu()
{
    QString id;
    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window->createWorkspaceForTest(kAlpha));
        window->switchWorkspaceForTest(kEssentials);
        id = commandIdFor(*window, kAlpha);
        const QString itemKey = pictura::appMenuKey(id);
        QVERIFY(runMenusTab(*window, [&itemKey](MenusTab& tab) {
            tab.setRowVisibleForTest(itemKey, false);
        }));
        openWorkspaceMenu(*window);
        QVERIFY(!shown(workspaceMenu(*window), window->registry()->action(id)));
        workspaceMenu(*window)->hide();
    }
    auto relaunched = pictura::test::makeMainWindow();
    openWorkspaceMenu(*relaunched);
    QAction* action = relaunched->registry()->action(id);
    QVERIFY(action);
    QVERIFY(!shown(workspaceMenu(*relaunched), action));
    workspaceMenu(*relaunched)->hide();
}

// [mc_user_ws_delete]
void WorkspaceShortcutsTest::deleteScrubsMenuSets()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->createWorkspaceForTest(kAlpha));
    const QString itemKey = pictura::appMenuKey(commandIdFor(*window, kAlpha));
    const QString newKey = pictura::appMenuKey(kNew);
    pictura::MenuSet set;
    set.name = QStringLiteral("Lean");
    set.items.insert(itemKey, {true, QStringLiteral("red")});
    set.items.insert(newKey, {false, QString()});
    QVERIFY(pictura::saveMenuSet(set));
    window->menuSetsForTest().customization().setItems(set.items);

    window->switchWorkspaceForTest(kEssentials);
    QVERIFY(window->deleteWorkspaceForTest(kAlpha));
    pictura::MenuSet saved;
    QVERIFY(pictura::loadMenuSet(QStringLiteral("Lean"), &saved));
    QVERIFY(!saved.items.contains(itemKey));
    QVERIFY(!saved.items.value(newKey).visible);
    QVERIFY(!window->menuSetsForTest().items().contains(itemKey));
}

PICTURA_QT_TEST_MAIN(WorkspaceShortcutsTest)
#include "tst_workspace_shortcuts.moc"
