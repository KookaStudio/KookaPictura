#include "keyboard_shortcuts_dialog.h"
#include "menus_tab.h"

#include "command_ids.h"
#include "commands.h"
#include "dialogs.h"
#include "protected_output.h"
#include "shortcut_sets.h"
#include "tools.h"

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>

#include <algorithm>

namespace pictura {

namespace {

bool toolForName(const QString& name, ToolId* out)
{
    for (ToolId id : allToolIds()) {
        if (toolIdName(id) == name) {
            *out = id;
            return true;
        }
    }
    return false;
}

QString commandPathOf(const CommandRegistry* registry, const QString& id)
{
    for (const CommandInfo& info : registry->describe()) {
        if (info.id == id) {
            return info.path.join(QStringLiteral(" > "));
        }
    }
    return id;
}

} // namespace

QString KeyboardShortcutsDialog::panelGroupName(const CommandInfo& info)
{
    QString group;
    if (info.id.startsWith(QLatin1String("panel."))) {
        const QStringList parts = info.id.split(QLatin1Char('.'));
        group = parts.size() >= 2 ? parts.at(1) : QString();
    } else {
        group = info.id.section(QLatin1Char('.'), 0, 0);
    }
    if (group.isEmpty()) {
        group = QStringLiteral("Panel");
    } else {
        group[0] = group.at(0).toUpper();
    }
    return group + QStringLiteral(" Panel");
}

KeyboardShortcutsDialog::Snapshot KeyboardShortcutsDialog::snapshotForSet(const QString& name) const
{
    Snapshot snapshot;
    for (const CommandInfo& info : registry_->describe()) {
        snapshot.commands.insert(info.id, registry_->defaultShortcuts(info.id));
    }
    for (ToolId id : allToolIds()) {
        snapshot.tools.insert(int(id), toolInfo(id).shortcut);
    }
    ShortcutSet set;
    if (name.isEmpty() || !loadShortcutSet(name, &set)) {
        return snapshot;
    }
    const QString legacyScale = QStringLiteral("edit.seam.aware.scale");
    const QString contentAwareScale = QStringLiteral("edit.content.aware.scale");
    for (auto it = set.commands.cbegin(); it != set.commands.cend(); ++it) {
        const bool legacy = it.key() == legacyScale;
        if (legacy && set.commands.contains(contentAwareScale)) {
            continue;
        }
        const QString id = legacy ? contentAwareScale : it.key();
        if (!snapshot.commands.contains(id)) {
            continue;
        }
        QList<QKeySequence> bindings;
        for (const QString& text : it.value()) {
            const QKeySequence sequence(text, QKeySequence::PortableText);
            if (!sequence.isEmpty()) {
                bindings << sequence;
            }
        }
        snapshot.commands.insert(id, bindings);
    }
    for (auto it = set.tools.cbegin(); it != set.tools.cend(); ++it) {
        ToolId id;
        if (toolForName(it.key(), &id)) {
            snapshot.tools.insert(int(id), it.value().isEmpty() ? QChar() : it.value().at(0).toUpper());
        }
    }
    return snapshot;
}

ShortcutSet KeyboardShortcutsDialog::sparse(const Snapshot& snapshot) const
{
    const Snapshot defaults = snapshotForSet(QString());
    // The 100% move belongs to the legacy option, never to a saved set.
    ShortcutBindings commands = snapshot.commands;
    if (snapshot.legacy) {
        applyLegacyActualPixels(&commands, false, defaults.commands);
    }
    ShortcutSet set;
    for (auto it = commands.cbegin(); it != commands.cend(); ++it) {
        if (it.value() != defaults.commands.value(it.key())) {
            QStringList texts;
            for (const QKeySequence& binding : it.value()) {
                texts << binding.toString(QKeySequence::PortableText);
            }
            set.commands.insert(it.key(), texts);
        }
    }
    for (ToolId id : allToolIds()) {
        const QChar letter = snapshot.tools.value(int(id));
        if (letter != defaults.tools.value(int(id))) {
            set.tools.insert(toolIdName(id), letter.isNull() ? QString() : QString(letter));
        }
    }
    return set;
}

bool KeyboardShortcutsDialog::modified() const
{
    return working_.commands != baseline_.commands || working_.tools != baseline_.tools;
}

void KeyboardShortcutsDialog::populateSetCombo()
{
    const QSignalBlocker blocker(setCombo_);
    setCombo_->clear();
    setCombo_->addItem(defaultShortcutSetLabel(), QString());
    for (const QString& name : shortcutSetNames()) {
        setCombo_->addItem(name, name);
    }
    const int index = setCombo_->findData(activeSet_);
    setCombo_->setCurrentIndex(index < 0 ? 0 : index);
    refreshSetCombo();
}

void KeyboardShortcutsDialog::refreshSetCombo()
{
    const int index = setCombo_->findData(activeSet_);
    if (index >= 0) {
        const QString label =
            activeSet_.isEmpty() ? defaultShortcutSetLabel() : activeSet_;
        setCombo_->setItemText(index, modified() ? label + tr(" (modified)") : label);
    }
    deleteSetButton_->setEnabled(!activeSet_.isEmpty());
}

QString KeyboardShortcutsDialog::setLabelForTest() const { return setCombo_->currentText(); }

void KeyboardShortcutsDialog::showMenusTab() { tabs_->setCurrentWidget(menusTab_); }

bool KeyboardShortcutsDialog::menusTabCurrent() const { return tabs_->currentWidget() == menusTab_; }

void KeyboardShortcutsDialog::setActiveSet(const QString& name)
{
    activeSet_ = shortcutSetExists(name) ? name : QString();
    baseline_ = snapshotForSet(activeSet_);
    if (working_.legacy) {
        applyLegacyActualPixels(&baseline_.commands, true, snapshotForSet(QString()).commands);
    }
    populateSetCombo();
}

void KeyboardShortcutsDialog::setLegacyChannelShortcuts(bool on)
{
    working_.legacy = on;
    if (on) {
        applyLegacyActualPixels(&baseline_.commands, true, snapshotForSet(QString()).commands);
    }
    const QSignalBlocker blocker(legacyCheck_);
    legacyCheck_->setChecked(on);
    refreshSetCombo();
}

bool KeyboardShortcutsDialog::legacyChannelShortcuts() const { return working_.legacy; }

void KeyboardShortcutsDialog::chooseSet(int index)
{
    const QString target = setCombo_->itemData(index).toString();
    if (target == activeSet_) {
        return;
    }
    commitPending();
    if (modified()) {
        QMessageBox box(QMessageBox::Question, windowTitle(),
                        tr("Save changes to the current set of shortcuts?"),
                        QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel, this);
        box.button(QMessageBox::Discard)->setText(tr("Don't Save"));
        const int answer = box.exec();
        if (answer == QMessageBox::Cancel || (answer == QMessageBox::Save && !saveSet())) {
            const QSignalBlocker blocker(setCombo_);
            setCombo_->setCurrentIndex(qMax(0, setCombo_->findData(activeSet_)));
            return;
        }
    }
    loadSet(target);
}

void KeyboardShortcutsDialog::loadSet(const QString& name)
{
    const bool legacy = working_.legacy;
    working_ = snapshotForSet(name);
    working_.legacy = legacy;
    if (legacy) {
        applyLegacyActualPixels(&working_.commands, true, snapshotForSet(QString()).commands);
    }
    baseline_ = working_;
    activeSet_ = name;
    undoStack_.clear();
    addingKey_.clear();
    populateSetCombo();
    buildRows();
}

bool KeyboardShortcutsDialog::saveSet()
{
    commitPending();
    if (activeSet_.isEmpty()) {
        return saveSetAs();
    }
    ShortcutSet set = sparse(working_);
    set.name = activeSet_;
    QString error;
    if (!saveShortcutSet(set, &error)) {
        setNotice(error, true);
        return false;
    }
    baseline_ = working_;
    refreshSetCombo();
    return true;
}

bool KeyboardShortcutsDialog::saveSetAs()
{
    commitPending();
    bool ok = false;
    const QString current = activeSet_.isEmpty() ? defaultShortcutSetLabel() : activeSet_;
    const QString name = QInputDialog::getText(this, tr("Save Set As"), tr("Set name:"),
                                               QLineEdit::Normal, tr("%1 copy").arg(current), &ok)
                             .trimmed();
    if (!ok) {
        return false;
    }
    const QString refusal = shortcutSetNameError(name);
    if (!refusal.isEmpty()) {
        setNotice(refusal, true);
        return false;
    }
    if (shortcutSetExists(name)
        && QMessageBox::question(this, windowTitle(),
                                 tr("Replace the existing set \"%1\"?").arg(name))
            != QMessageBox::Yes) {
        return false;
    }
    ShortcutSet set = sparse(working_);
    set.name = name;
    QString error;
    if (!saveShortcutSet(set, &error)) {
        setNotice(error, true);
        return false;
    }
    activeSet_ = name;
    baseline_ = working_;
    populateSetCombo();
    return true;
}

void KeyboardShortcutsDialog::deleteSet()
{
    if (activeSet_.isEmpty()
        || QMessageBox::question(this, windowTitle(),
                                 tr("Delete the shortcut set \"%1\"?").arg(activeSet_))
            != QMessageBox::Yes) {
        return;
    }
    deleteShortcutSet(activeSet_);
    loadSet(QString());
}

void KeyboardShortcutsDialog::summarize()
{
    commitPending();
    const QString label = activeSet_.isEmpty() ? defaultShortcutSetLabel() : activeSet_;
    QString safe = label;
    safe.replace(QLatin1Char('/'), QLatin1Char('_'));
    const QString path = getSaveFileName(
        this, tr("Summarize"), defaultFileDialogDirectory() + QLatin1Char('/') + safe + QStringLiteral(".htm"),
        {tr("HTML (*.htm *.html)")}, nullptr);
    if (path.isEmpty()) {
        return;
    }

    ShortcutSummarySection menus{tr("Application Menus"), {}};
    ShortcutSummarySection panels{tr("Panel Menus"), {}};
    ShortcutSummarySection tools{tr("Tools"), {}};
    for (const CommandInfo& info : registry_->describe()) {
        ShortcutSummaryRow row;
        for (const QKeySequence& binding : working_.commands.value(info.id)) {
            row.shortcuts << binding.toString(QKeySequence::NativeText);
        }
        if (info.path.isEmpty()) {
            row.group = panelGroupName(info);
            row.command = info.label;
            panels.rows << row;
        } else {
            row.group = info.path.first();
            row.command = info.path.size() > 1 ? info.path.mid(1).join(QStringLiteral(" > ")) : info.label;
            menus.rows << row;
        }
    }
    std::stable_sort(panels.rows.begin(), panels.rows.end(),
                     [](const ShortcutSummaryRow& a, const ShortcutSummaryRow& b) {
                         return a.group < b.group;
                     });
    for (ToolId id : allToolIds()) {
        const QChar letter = working_.tools.value(int(id));
        tools.rows << ShortcutSummaryRow{QString(), QString::fromLatin1(toolInfo(id).label),
                                         letter.isNull() ? QStringList() : QStringList{QString(letter)}};
    }

    ProtectedOutput file(path);
    const QByteArray html = summarizeShortcutsHtml(label, {menus, panels, tools}).toUtf8();
    if (!file.open(QIODevice::WriteOnly) || file.write(html) < 0 || !file.commit()) {
        setNotice(tr("The summary could not be written."), true);
    }
}

void KeyboardShortcutsDialog::toggleLegacy(bool on)
{
    commitPending();
    pushUndo();
    working_.legacy = on;
    const QString id = QString::fromLatin1(command_ids::ViewActualPixels);
    const QKeySequence actual(Qt::CTRL | Qt::Key_1);
    const QKeySequence moved(Qt::CTRL | Qt::ALT | Qt::Key_0);
    const QKeySequence from = on ? actual : moved;
    const QKeySequence to = on ? moved : actual;
    const QString key = pending_.key;
    const int binding = pending_.binding;
    QList<QKeySequence>& own = working_.commands[id];
    const qsizetype at = own.indexOf(from);
    if (at >= 0) {
        for (auto it = working_.commands.begin(); it != working_.commands.end(); ++it) {
            if (it.key() != id) {
                it.value().removeAll(to);
            }
        }
        own.removeAll(to);
        own.replace(own.indexOf(from), to);
    }
    reselect(key, binding);
    if (at >= 0) {
        setNotice(tr("%1 moved to %2.")
                      .arg(commandPathOf(registry_, id), to.toString(QKeySequence::NativeText)),
                  false);
    }
}

} // namespace pictura
