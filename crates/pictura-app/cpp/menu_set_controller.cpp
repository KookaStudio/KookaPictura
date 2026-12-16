#include "menu_set_controller.h"

#include "commands.h"
#include "menus_tab.h"
#include "shortcut_sets.h"

#include <QtGui/QAction>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMessageBox>

namespace pictura {

namespace {

constexpr int kMaxMenuSetName = 64;

// "<base> menus", then "<base> menus 2" and so on, the first that is valid and
// unused; the base is truncated, never the suffix.
QString uniqueMenuSetName(const QString& base)
{
    for (int n = 1;; ++n) {
        const QString suffix = n == 1 ? MenuSetController::tr(" menus")
                                      : MenuSetController::tr(" menus %1").arg(n);
        const QString name =
            (base.trimmed().left(qMax(0, kMaxMenuSetName - int(suffix.size()))).trimmed() + suffix)
                .trimmed();
        if (shortcutSetNameError(name).isEmpty() && !menuSetExists(name)) {
            return name;
        }
    }
}

} // namespace

MenuSetController::MenuSetController(CommandRegistry* commands, Hooks hooks)
    : commands_(commands), hooks_(std::move(hooks))
{
}

void MenuSetController::applyPreferences(const Preferences& prefs)
{
    customization_.setShowColours(prefs.showMenuColors);
    // A named set whose file is gone takes its edits with it: Photoshop Defaults.
    const bool missing = !prefs.menuSet.isEmpty() && !menuSetExists(prefs.menuSet);
    customization_.setItems(missing ? MenuItems() : menuItemsFromPreferences(prefs.menuItems));
    name_ = missing ? QString() : prefs.menuSet;
}

void MenuSetController::attachMenuBar(QMenuBar* menuBar)
{
    customization_.setShortcutHost(menuBar->window());
    const auto keyActions = [this]() {
        for (const CommandInfo& info : commands_->describe()) {
            if (QAction* action = commands_->action(info.id)) {
                action->setProperty(MenuCustomization::kMenuKeyProperty, appMenuKey(info.id));
            }
        }
    };
    keyActions();
    // A user workspace created later gets its menu action then.
    if (!keysRuntimeCommands_) {
        keysRuntimeCommands_ = true;
        QObject::connect(commands_, &CommandRegistry::commandsChanged, commands_, keyActions);
    }
    for (QAction* top : menuBar->actions()) {
        if (QMenu* menu = top->menu()) {
            customization_.attach(menu);
        }
    }
}

QString MenuSetController::capture(const QString& workspaceName)
{
    MenuSet active;
    if (!name_.isEmpty()) {
        loadMenuSet(name_, &active);
    }
    if (customization_.items() == active.items) {
        return name_;
    }
    QString name = workspaceName.trimmed().left(kMaxMenuSetName).trimmed();
    if (!shortcutSetNameError(name).isEmpty()) {
        name = uniqueMenuSetName(name);
    } else if (menuSetExists(name) && name != name_
               && QMessageBox::question(
                      hooks_.dialogParent, tr("Replace Menu Set"),
                      tr("A menu set named \"%1\" already exists. Replace it with this workspace's menus?")
                          .arg(name))
                   != QMessageBox::Yes) {
        name = uniqueMenuSetName(name);
    }
    MenuSet live{name, customization_.items()};
    QString error;
    if (!saveMenuSet(live, &error)) {
        hooks_.showMessage(tr("The menu set \"%1\" could not be saved: %2").arg(name, error), 8000);
        return name_;
    }
    name_ = name;
    hooks_.saveSession();
    return name;
}

void MenuSetController::applyByName(const QString& name)
{
    MenuSet set;
    QString applied = name;
    if (!name.isEmpty() && !loadMenuSet(name, &set)) {
        applied.clear();
        if (!missingWarned_.contains(name)) {
            missingWarned_.insert(name);
            hooks_.showMessage(
                tr("The menu set \"%1\" was not found; Photoshop Defaults are used.").arg(name), 5000);
        }
    }
    customization_.setItems(set.items);
    name_ = applied;
    hooks_.saveSession();
}

void MenuSetController::forgetCommand(const QString& id)
{
    const QString key = appMenuKey(id);
    if (customization_.items().contains(key)) {
        MenuItems items = customization_.items();
        items.remove(key);
        customization_.setItems(items);
    }
    const QStringList failed = removeItemFromMenuSets(key);
    if (!failed.isEmpty()) {
        hooks_.showMessage(
            tr("The menu sets %1 could not be updated.").arg(failed.join(QStringLiteral(", "))), 8000);
    }
    hooks_.saveSession();
}

void MenuSetController::setUpTab(MenusTab& tab) const
{
    tab.setState(name_, customization_.items());
}

void MenuSetController::accept(const MenusTab& tab)
{
    name_ = tab.activeSet();
    customization_.setItems(tab.items());
    hooks_.saveSession();
}

void MenuSetController::reject()
{
    if (!name_.isEmpty() && !menuSetExists(name_)) {
        name_.clear();
        hooks_.saveSession();
    }
}

} // namespace pictura
