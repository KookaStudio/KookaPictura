#include "frame_includes.h"

#include "keyboard_shortcuts_dialog.h"

#include <QtGui/QShortcut>

namespace pictura {

void PicturaMainWindow::registerShortcutHandlers()
{
    commandRegistry()->setHandler(command_ids::EditKeyboardShortcuts, [this]() { showKeyboardShortcuts(); });
    commandRegistry()->setHandler(command_ids::WindowWorkspaceKeyboardShortcuts,
                          [this]() { showKeyboardShortcuts(); });
}

// Runs before the menus and the toolbox are built, so both pick the
// overrides up as they are created. An id or tool this build no longer has
// is dropped, losing only its override.
void PicturaMainWindow::applyShortcutOverrides(const Preferences& prefs)
{
    const QString legacyScale = QStringLiteral("edit.seam.aware.scale");
    const QString contentAwareScale = QStringLiteral("edit.content.aware.scale");
    for (auto it = prefs.shortcuts.cbegin(); it != prefs.shortcuts.cend(); ++it) {
        const bool legacy = it.key() == legacyScale;
        if (legacy && prefs.shortcuts.contains(contentAwareScale)) {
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
    resetToolShortcuts();
    for (auto it = prefs.toolShortcuts.cbegin(); it != prefs.toolShortcuts.cend(); ++it) {
        for (ToolId id : allToolIds()) {
            if (toolIdName(id) == it.key()) {
                setToolShortcut(id, it.value().isEmpty() ? QChar() : it.value().at(0).toUpper());
                break;
            }
        }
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
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    rebuildToolShortcuts();
    rebuildQuickFillShortcuts();
    if (toolbox_) {
        toolbox_->refreshToolShortcuts();
    }
    saveSession();
}

} // namespace pictura
