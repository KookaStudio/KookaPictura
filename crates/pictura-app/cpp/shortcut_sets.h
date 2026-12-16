#pragma once

#include "preferences.h"

#include <QtCore/QHash>
#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QStringList>
#include <QtGui/QKeySequence>

namespace pictura {

// A named keyboard shortcut set: sparse overrides of the catalogue defaults,
// in the portable text the preferences use. An empty name is Photoshop
// Defaults, which is never written.
struct ShortcutSet {
    QString name;
    CommandShortcutOverrides commands;
    ToolShortcutOverrides tools;
};

// <configurationDirectory()>/shortcuts, one <percent-encoded name>.shortcuts.json each.
QString shortcutSetDirectory();
QString shortcutSetFilePath(const QString& name);
// Saved set names, case-insensitively sorted; unreadable or oversized files are skipped.
QStringList shortcutSetNames();
bool shortcutSetExists(const QString& name);
bool loadShortcutSet(const QString& name, ShortcutSet* out);
bool saveShortcutSet(const ShortcutSet& set, QString* error = nullptr);
bool deleteShortcutSet(const QString& name);
// Drops `commandId` from every saved set that binds it; a set without it is
// not rewritten. Returns the names of the sets that could not be rewritten.
QStringList removeCommandFromShortcutSets(const QString& commandId);
// Empty when `name` may be saved; otherwise the reason it may not.
QString shortcutSetNameError(const QString& name);
QString defaultShortcutSetLabel();

using ShortcutBindings = QHash<QString, QList<QKeySequence>>;
// Use Legacy Channel Shortcuts moves View > 100% from Ctrl+1 to Ctrl+Alt+0,
// taking the key from whoever held it. The move belongs to the legacy flag,
// not to a set. With `legacy` true, derive it (a no-op when 100% does not hold
// Ctrl+1); with false, undo it, handing Ctrl+Alt+0 back to every command in
// `defaults` that lost it. Returns true when a binding changed.
bool applyLegacyActualPixels(ShortcutBindings* commands, bool legacy,
                             const ShortcutBindings& defaults);

struct ShortcutSummaryRow {
    QString group;
    QString command;
    QStringList shortcuts;
};
struct ShortcutSummarySection {
    QString title;
    QList<ShortcutSummaryRow> rows;
};
// The Summarize document: one table per section, every text escaped.
QString summarizeShortcutsHtml(const QString& setName,
                               const QList<ShortcutSummarySection>& sections);

} // namespace pictura
