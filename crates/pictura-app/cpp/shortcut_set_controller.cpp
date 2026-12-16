#include "shortcut_set_controller.h"

#include "commands.h"
#include "keyboard_shortcuts_dialog.h"
#include "shortcut_sets.h"
#include "tools.h"

#include <QtCore/QCoreApplication>
#include <QtWidgets/QDialog>
#include <QtWidgets/QMessageBox>

namespace pictura {

ShortcutSetController::ShortcutSetController(CommandRegistry* commands, Hooks hooks)
    : commands_(commands), hooks_(std::move(hooks))
{
}

void ShortcutSetController::registerHandlers(CommandRegistry& registry)
{
    registry.setHandler(command_ids::EditKeyboardShortcuts, [this]() { showDialog(); });
    registry.setHandler(command_ids::WindowWorkspaceKeyboardShortcuts, [this]() { showDialog(); });
    registry.setHandler(command_ids::EditMenus, [this]() { showDialog(true); });
}

// Runs before the menus and the toolbox are built, so both pick the
// overrides up as they are created.
void ShortcutSetController::applyPreferences(const Preferences& prefs)
{
    // The flag first: the bindings below derive View > 100% from it, so the
    // registry matches the stored choice even when prefs.shortcuts lacks the move.
    setLegacy(prefs.legacyChannelShortcuts);
    applyBindings(prefs.shortcuts, prefs.toolShortcuts);
    name_ = shortcutSetExists(prefs.shortcutSet) ? prefs.shortcutSet : QString();
}

// Every command and tool goes back to its catalogue default, then the
// overrides are laid over it. An id or tool this build no longer has is
// dropped, losing only its override.
void ShortcutSetController::applyBindings(const CommandShortcutOverrides& commands,
                                          const ToolShortcutOverrides& tools)
{
    for (const CommandInfo& info : commands_->describe()) {
        const QList<QKeySequence> defaults = commands_->defaultShortcuts(info.id);
        if (commands_->shortcuts(info.id) != defaults) {
            commands_->setShortcuts(info.id, defaults);
        }
    }
    const QString legacyScale = QStringLiteral("edit.seam.aware.scale");
    const QString contentAwareScale = QStringLiteral("edit.content.aware.scale");
    for (auto it = commands.cbegin(); it != commands.cend(); ++it) {
        const bool legacy = it.key() == legacyScale;
        if (legacy && commands.contains(contentAwareScale)) {
            continue;
        }
        QList<QKeySequence> bindings;
        for (const QString& binding : it.value()) {
            const QKeySequence sequence(binding, QKeySequence::PortableText);
            if (!sequence.isEmpty()) {
                bindings << sequence;
            }
        }
        commands_->setShortcuts(legacy ? contentAwareScale : it.key(), bindings);
    }
    if (legacy_) {
        // The legacy 100% move is derived from the flag, not read from a set.
        ShortcutBindings all;
        ShortcutBindings defaults;
        for (const CommandInfo& info : commands_->describe()) {
            all.insert(info.id, commands_->shortcuts(info.id));
            defaults.insert(info.id, commands_->defaultShortcuts(info.id));
        }
        ShortcutBindings moved = all;
        if (applyLegacyActualPixels(&moved, true, defaults)) {
            for (auto it = moved.cbegin(); it != moved.cend(); ++it) {
                if (it.value() != all.value(it.key())) {
                    commands_->setShortcuts(it.key(), it.value());
                }
            }
        }
    }
    resetToolShortcuts();
    for (auto it = tools.cbegin(); it != tools.cend(); ++it) {
        for (ToolId id : allToolIds()) {
            if (toolIdName(id) == it.key()) {
                setToolShortcut(id, it.value().isEmpty() ? QChar() : it.value().at(0).toUpper());
                break;
            }
        }
    }
    // ponytail: an Action's F-key keeps the commands it shadowed unbound; they
    // get the Action panel's remembered bindings back when the Action is
    // removed, not the set's.
    for (const QString& id : hooks_.shadowedCommandIds()) {
        commands_->setShortcuts(id, {});
    }
}

namespace {

constexpr int kMaxShortcutSetName = 64;

// "<base> shortcuts", then "<base> shortcuts 2" and so on, the first that is
// valid and unused. The base is truncated, never the suffix, to stay within
// the name limit.
QString uniqueShortcutSetName(const QString& base)
{
    for (int n = 1;; ++n) {
        const QString suffix = n == 1 ? QCoreApplication::translate("pictura::ShortcutSets", " shortcuts")
                                      : QCoreApplication::translate("pictura::ShortcutSets", " shortcuts %1").arg(n);
        const QString name =
            (base.trimmed().left(qMax(0, kMaxShortcutSetName - int(suffix.size()))).trimmed() + suffix)
                .trimmed();
        if (shortcutSetNameError(name).isEmpty() && !shortcutSetExists(name)) {
            return name;
        }
    }
}

} // namespace

// The live bindings as a set named after the workspace, unless they match the
// active set, which the workspace then just names.
QString ShortcutSetController::capture(const QString& workspaceName)
{
    const QSet<QString> shadowed = hooks_.shadowedCommandIds();
    ShortcutSet live;
    // The legacy 100% move is not part of a set: undo it before diffing.
    ShortcutBindings current;
    ShortcutBindings defaults;
    for (const CommandInfo& info : commands_->describe()) {
        current.insert(info.id, commands_->shortcuts(info.id));
        defaults.insert(info.id, commands_->defaultShortcuts(info.id));
    }
    if (legacy_) {
        applyLegacyActualPixels(&current, false, defaults);
    }
    for (auto it = current.cbegin(); it != current.cend(); ++it) {
        if (shadowed.contains(it.key()) || it.value() == defaults.value(it.key())) {
            continue;
        }
        QStringList bindings;
        for (const QKeySequence& binding : it.value()) {
            bindings << binding.toString(QKeySequence::PortableText);
        }
        live.commands.insert(it.key(), bindings);
    }
    const QMap<ToolId, QChar> toolOverrides = toolShortcutOverrides();
    for (auto it = toolOverrides.cbegin(); it != toolOverrides.cend(); ++it) {
        live.tools.insert(toolIdName(it.key()), it.value().isNull() ? QString() : QString(it.value()));
    }
    ShortcutSet active;
    if (!name_.isEmpty()) {
        loadShortcutSet(name_, &active);
    }
    if (live.commands == active.commands && live.tools == active.tools) {
        return name_;
    }
    QString name = workspaceName.trimmed().left(kMaxShortcutSetName).trimmed();
    if (!shortcutSetNameError(name).isEmpty()) {
        name = uniqueShortcutSetName(name);
    } else if (shortcutSetExists(name) && name != name_
               && QMessageBox::question(
                      hooks_.dialogParent, tr("Replace Shortcut Set"),
                      tr("A shortcut set named \"%1\" already exists. Replace it with this workspace's shortcuts?")
                          .arg(name))
                   != QMessageBox::Yes) {
        name = uniqueShortcutSetName(name);
    }
    live.name = name;
    QString error;
    if (!saveShortcutSet(live, &error)) {
        hooks_.showMessage(
            tr("The shortcut set \"%1\" could not be saved: %2").arg(name, error), 8000);
        return name_;
    }
    name_ = name;
    hooks_.saveSession();
    return name;
}

void ShortcutSetController::applyByName(const QString& name)
{
    ShortcutSet set;
    QString applied = name;
    if (!name.isEmpty() && !loadShortcutSet(name, &set)) {
        applied.clear();
        if (!missingWarned_.contains(name)) {
            missingWarned_.insert(name);
            hooks_.showMessage(
                tr("The shortcut set \"%1\" was not found; Photoshop Defaults are used.").arg(name),
                5000);
        }
    }
    applyBindings(set.commands, set.tools);
    name_ = applied;
    hooks_.refreshToolShortcuts();
    hooks_.saveSession();
}

void ShortcutSetController::forgetCommand(const QString& id)
{
    const QStringList failed = removeCommandFromShortcutSets(id);
    if (!failed.isEmpty()) {
        hooks_.showMessage(tr("The shortcut sets %1 could not be updated.")
                               .arg(failed.join(QStringLiteral(", "))),
                           8000);
    }
    hooks_.saveSession();
}

void ShortcutSetController::setLegacy(bool on)
{
    legacy_ = on;
    hooks_.setChannelsLegacy(on);
}

void ShortcutSetController::showDialog(bool menus)
{
    KeyboardShortcutsDialog dialog(commands_, hooks_.dialogParent);
    dialog.setActiveSet(name_);
    dialog.setLegacyChannelShortcuts(legacy_);
    if (hooks_.setUpMenus) {
        hooks_.setUpMenus(dialog);
    }
    if (menus) {
        dialog.showMenusTab();
    }
    const bool accepted = dialog.exec() == QDialog::Accepted;
    if (hooks_.finishMenus) {
        hooks_.finishMenus(dialog, accepted);
    }
    if (!accepted) {
        return;
    }
    name_ = dialog.activeSet();
    setLegacy(dialog.legacyChannelShortcuts());
    hooks_.refreshToolShortcuts();
    hooks_.saveSession();
}

} // namespace pictura
