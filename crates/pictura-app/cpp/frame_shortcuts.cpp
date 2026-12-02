#include "frame_includes.h"
#include "panels/actions_panel.h"
#include "panels/channels_panel.h"
#include "shortcut_set_controller.h"

#include <QtGui/QShortcut>

namespace pictura {

// Runs before the menus and the toolbox are built, so both pick the
// overrides up as they are created. The hooks only reach the panels when
// called, so the controller can exist before they do.
void PicturaMainWindow::applyShortcutOverrides(const Preferences& prefs)
{
    ShortcutSetController::Hooks shortcutHooks;
    shortcutHooks.dialogParent = this;
    shortcutHooks.shadowedCommandIds = [this]() {
        return panels_ && panels_->actionsPanel() ? panels_->actionsPanel()->shadowedCommandIds()
                                                  : QSet<QString>();
    };
    shortcutHooks.setChannelsLegacy = [this](bool on) {
        if (panels_ && panels_->channelsPanel()) {
            panels_->channelsPanel()->setLegacyChannelShortcuts(on);
        }
    };
    shortcutHooks.refreshToolShortcuts = [this]() {
        rebuildToolShortcuts();
        rebuildQuickFillShortcuts();
        if (toolbox_) {
            toolbox_->refreshToolShortcuts();
        }
    };
    shortcutHooks.saveSession = [this]() { saveSession(); };
    shortcutHooks.showMessage = [this](const QString& message, int ms) {
        statusBar()->showMessage(message, ms);
    };
    shortcutSets_ = std::make_unique<ShortcutSetController>(commandRegistry(), std::move(shortcutHooks));

    shortcutSets_->applyPreferences(prefs);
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

} // namespace pictura
