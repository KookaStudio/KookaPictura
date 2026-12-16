#pragma once

#include "menu_customization.h"
#include "preferences.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QSet>
#include <QtCore/QString>

#include <functional>

class QMenu;
class QMenuBar;
class QWidget;

namespace pictura {

class CommandRegistry;
class MenusTab;

// Owns the active menu set and the live customization (the set plus accepted,
// unsaved edits), applies it to the menu bar and panel flyouts, and captures
// or applies a set for a workspace. The Menus tab of the Keyboard Shortcuts
// and Menus dialog edits a working copy that accept() takes over.
class MenuSetController {
    Q_DECLARE_TR_FUNCTIONS(pictura::MenuSetController)
public:
    struct Hooks {
        QWidget* dialogParent = nullptr;
        std::function<void()> saveSession;
        std::function<void(const QString&, int)> showMessage;
    };

    MenuSetController(CommandRegistry* commands, Hooks hooks);

    // The active set's name; empty is Photoshop Defaults.
    const QString& name() const { return name_; }
    const MenuItems& items() const { return customization_.items(); }
    MenuCustomization& customization() { return customization_; }

    void applyPreferences(const Preferences& prefs);
    void setShowColours(bool on) { customization_.setShowColours(on); }
    // Keys the menu bar's command actions and prepares its menus as they open.
    void attachMenuBar(QMenuBar* menuBar);
    void prepareMenu(QMenu* menu) { customization_.prepare(menu); }

    // Saves the live customization as a set named after the workspace (unless
    // it matches the active set) and returns the name the workspace remembers.
    QString capture(const QString& workspaceName);
    void applyByName(const QString& name);
    // A command that no longer exists (a deleted user workspace): drop its
    // item from the live customization and from every saved set.
    void forgetCommand(const QString& id);

    void setUpTab(MenusTab& tab) const;
    void accept(const MenusTab& tab);
    // After Cancel: a set the tab deleted is no longer active.
    void reject();

private:
    CommandRegistry* commands_;
    Hooks hooks_;
    QString name_;
    MenuCustomization customization_;
    QSet<QString> missingWarned_;
    bool keysRuntimeCommands_ = false;
};

} // namespace pictura
