#include "frame_includes.h"

#include "keyboard_shortcuts_dialog.h"
#include "panels/actions_panel.h"
#include "panels/channels_panel.h"
#include "shortcut_sets.h"

#include <QtGui/QShortcut>

namespace pictura {

void PicturaMainWindow::registerShortcutHandlers()
{
    commandRegistry()->setHandler(command_ids::EditKeyboardShortcuts, [this]() { showKeyboardShortcuts(); });
    commandRegistry()->setHandler(command_ids::WindowWorkspaceKeyboardShortcuts,
                          [this]() { showKeyboardShortcuts(); });
}

// Runs before the menus and the toolbox are built, so both pick the
// overrides up as they are created.
void PicturaMainWindow::applyShortcutOverrides(const Preferences& prefs)
{
    // The flag first: the bindings below derive View > 100% from it, so the
    // registry matches the stored choice even when prefs.shortcuts lacks the move.
    setLegacyChannelShortcuts(prefs.legacyChannelShortcuts);
    applyShortcutBindings(prefs.shortcuts, prefs.toolShortcuts);
    shortcutSetName_ = shortcutSetExists(prefs.shortcutSet) ? prefs.shortcutSet : QString();
}

// Every command and tool goes back to its catalogue default, then the
// overrides are laid over it. An id or tool this build no longer has is
// dropped, losing only its override.
void PicturaMainWindow::applyShortcutBindings(const CommandShortcutOverrides& commands,
                                              const ToolShortcutOverrides& tools)
{
    for (const CommandInfo& info : commandRegistry()->describe()) {
        const QList<QKeySequence> defaults = commandRegistry()->defaultShortcuts(info.id);
        if (commandRegistry()->shortcuts(info.id) != defaults) {
            commandRegistry()->setShortcuts(info.id, defaults);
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
        commandRegistry()->setShortcuts(legacy ? contentAwareScale : it.key(), bindings);
    }
    if (legacyChannelShortcuts_) {
        // The legacy 100% move is derived from the flag, not read from a set.
        ShortcutBindings all;
        ShortcutBindings defaults;
        for (const CommandInfo& info : commandRegistry()->describe()) {
            all.insert(info.id, commandRegistry()->shortcuts(info.id));
            defaults.insert(info.id, commandRegistry()->defaultShortcuts(info.id));
        }
        ShortcutBindings moved = all;
        if (applyLegacyActualPixels(&moved, true, defaults)) {
            for (auto it = moved.cbegin(); it != moved.cend(); ++it) {
                if (it.value() != all.value(it.key())) {
                    commandRegistry()->setShortcuts(it.key(), it.value());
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
    if (panels_ && panels_->actionsPanel()) {
        for (const QString& id : panels_->actionsPanel()->shadowedCommandIds()) {
            commandRegistry()->setShortcuts(id, {});
        }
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
QString PicturaMainWindow::captureShortcutSet(const QString& workspaceName)
{
    const QSet<QString> shadowed =
        panels_ && panels_->actionsPanel() ? panels_->actionsPanel()->shadowedCommandIds()
                                           : QSet<QString>();
    ShortcutSet live;
    // The legacy 100% move is not part of a set: undo it before diffing.
    ShortcutBindings current;
    ShortcutBindings defaults;
    for (const CommandInfo& info : commandRegistry()->describe()) {
        current.insert(info.id, commandRegistry()->shortcuts(info.id));
        defaults.insert(info.id, commandRegistry()->defaultShortcuts(info.id));
    }
    if (legacyChannelShortcuts_) {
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
    if (!shortcutSetName_.isEmpty()) {
        loadShortcutSet(shortcutSetName_, &active);
    }
    if (live.commands == active.commands && live.tools == active.tools) {
        return shortcutSetName_;
    }
    QString name = workspaceName.trimmed().left(kMaxShortcutSetName).trimmed();
    if (!shortcutSetNameError(name).isEmpty()) {
        name = uniqueShortcutSetName(name);
    } else if (shortcutSetExists(name) && name != shortcutSetName_
               && QMessageBox::question(
                      this, tr("Replace Shortcut Set"),
                      tr("A shortcut set named \"%1\" already exists. Replace it with this workspace's shortcuts?")
                          .arg(name))
                   != QMessageBox::Yes) {
        name = uniqueShortcutSetName(name);
    }
    live.name = name;
    QString error;
    if (!saveShortcutSet(live, &error)) {
        statusBar()->showMessage(
            tr("The shortcut set \"%1\" could not be saved: %2").arg(name, error), 8000);
        return shortcutSetName_;
    }
    shortcutSetName_ = name;
    saveSession();
    return name;
}

void PicturaMainWindow::applyShortcutSetByName(const QString& name)
{
    ShortcutSet set;
    QString applied = name;
    if (!name.isEmpty() && !loadShortcutSet(name, &set)) {
        applied.clear();
        if (!missingShortcutSetsWarned_.contains(name)) {
            missingShortcutSetsWarned_.insert(name);
            statusBar()->showMessage(
                tr("The shortcut set \"%1\" was not found; Photoshop Defaults are used.").arg(name),
                5000);
        }
    }
    applyShortcutBindings(set.commands, set.tools);
    shortcutSetName_ = applied;
    rebuildToolShortcuts();
    rebuildQuickFillShortcuts();
    if (toolbox_) {
        toolbox_->refreshToolShortcuts();
    }
    saveSession();
}

void PicturaMainWindow::setLegacyChannelShortcuts(bool on)
{
    legacyChannelShortcuts_ = on;
    if (panels_ && panels_->channelsPanel()) {
        panels_->channelsPanel()->setLegacyChannelShortcuts(on);
    }
}

// One plain and one Shift shortcut per distinct slot letter; the toolbox
// resolves the letter to its group and honours `Use Shift Key For Tool
// Switch`. A key a menu command holds stays the command's: two shortcuts on
// one key are ambiguous and neither fires. (The shortcut editor prevents
// this; a store from an older build may not have.)
void PicturaMainWindow::rebuildToolShortcuts()
{
    qDeleteAll(toolKeyShortcuts_);
    toolKeyShortcuts_.clear();
    for (const QChar key : toolShortcutKeys()) {
        for (const bool shift : {false, true}) {
            const QKeySequence sequence = shift
                ? QKeySequence(Qt::SHIFT | Qt::Key(key.toUpper().unicode()))
                : QKeySequence(QString(key));
            if (!commandRegistry()->commandForShortcut(sequence).isEmpty()) {
                continue;
            }
            auto* shortcut = new QShortcut(sequence, this);
            if (!shift && key.toUpper() == QLatin1Char('H')) {
                shortcut->setAutoRepeat(false);
            }
            connect(shortcut, &QShortcut::activated, this, [this, key, shift]() {
                // The active Crop tool's own keys (P, H, O) outrank the tool letters.
                if (tools_ && tools_->handleCropKey(key.toUpper().unicode(), shift)) {
                    return;
                }
                if (!shift && key.toUpper() == QLatin1Char('H') && armBirdsEyeShortcut()) {
                    return;
                }
                if (toolbox_) {
                    toolbox_->handleToolKey(key, shift);
                }
            });
            toolKeyShortcuts_ << shortcut;
        }
    }
}

void PicturaMainWindow::showKeyboardShortcuts()
{
    KeyboardShortcutsDialog dialog(commandRegistry(), this);
    dialog.setActiveSet(shortcutSetName_);
    dialog.setLegacyChannelShortcuts(legacyChannelShortcuts_);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    shortcutSetName_ = dialog.activeSet();
    setLegacyChannelShortcuts(dialog.legacyChannelShortcuts());
    rebuildToolShortcuts();
    rebuildQuickFillShortcuts();
    if (toolbox_) {
        toolbox_->refreshToolShortcuts();
    }
    saveSession();
}

} // namespace pictura
