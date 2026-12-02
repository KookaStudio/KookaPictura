#pragma once

#include "preferences.h"

#include <QtCore/QList>
#include <QtCore/QString>
#include <QtCore/QStringList>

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
// Empty when `name` may be saved; otherwise the reason it may not.
QString shortcutSetNameError(const QString& name);
QString defaultShortcutSetLabel();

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
