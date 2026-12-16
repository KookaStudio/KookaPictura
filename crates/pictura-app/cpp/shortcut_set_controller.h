#pragma once

#include "preferences.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QSet>
#include <QtCore/QString>
#include <functional>

class QWidget;

namespace pictura {

class CommandRegistry;
class KeyboardShortcutsDialog;

// Owns the active keyboard shortcut set, the Use Legacy Channel Shortcuts flag
// and the set-capture/apply logic, so the main window only forwards to it. It
// reaches the shell through the narrow callbacks in Hooks.
class ShortcutSetController {
    Q_DECLARE_TR_FUNCTIONS(pictura::ShortcutSetController)
public:
    struct Hooks {
        QWidget* dialogParent = nullptr;
        // Commands an Action's F-key shadows; they stay unbound.
        std::function<QSet<QString>()> shadowedCommandIds;
        // Tells the Channels panel the legacy flag changed.
        std::function<void(bool)> setChannelsLegacy;
        // Rebuilds the tool-key shortcuts, Quick Fill shortcuts and the toolbox.
        std::function<void()> refreshToolShortcuts;
        std::function<void()> saveSession;
        std::function<void(const QString&, int)> showMessage;
        // The dialog's Menus tab belongs to the menu sets: set it up before
        // the dialog runs and hand it back after (accepted or not).
        std::function<void(KeyboardShortcutsDialog&)> setUpMenus;
        std::function<void(KeyboardShortcutsDialog&, bool)> finishMenus;
    };

    ShortcutSetController(CommandRegistry* commands, Hooks hooks);

    // The active set's name; empty is Photoshop Defaults.
    const QString& name() const { return name_; }
    bool legacyChannelShortcuts() const { return legacy_; }

    // Edit > Keyboard Shortcuts, Edit > Menus and Window > Workspace >
    // Keyboard Shortcuts & Menus.
    void registerHandlers(CommandRegistry& registry);
    // Restores the stored flag, bindings and set name before the menus are built.
    void applyPreferences(const Preferences& prefs);
    // Saves the live bindings as a set named after the workspace (unless they
    // match the active set) and returns the name the workspace remembers.
    QString capture(const QString& workspaceName);
    void applyByName(const QString& name);
    // A command that no longer exists (a deleted user workspace): drop it
    // from every saved set, so a later command with its id starts unbound.
    void forgetCommand(const QString& id);
    // Edit > Keyboard Shortcuts, or Edit > Menus on the Menus tab.
    void showDialog(bool menus = false);

private:
    void applyBindings(const CommandShortcutOverrides& commands, const ToolShortcutOverrides& tools);
    void setLegacy(bool on);

    CommandRegistry* commands_;
    Hooks hooks_;
    QString name_;
    bool legacy_ = false;
    QSet<QString> missingWarned_;
};

} // namespace pictura
