#include "commands.h"

#include <QtCore/QCoreApplication>

#include "pictura_debug_timing.h"

#include "api/engine_bridge.h"
#include "filter_commands.h"

#include <QtCore/QDebug>
#include <QtCore/QEvent>
#include <QtGui/QAction>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDialog>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>

#include <utility>

namespace pictura {

namespace {

QList<QKeySequence> bindingList(const QKeySequence& shortcut)
{
    return shortcut.isEmpty() ? QList<QKeySequence>() : QList<QKeySequence>{shortcut};
}

// A modal replay that falls back to the command's normal handler cannot report
// the entered values yet, but it can still tell an accepted dialog from a
// cancelled one.
class ModalDialogWatcher : public QObject {
public:
    bool sawDialog = false;
    bool accepted = false;

    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Show) {
            if (auto* dialog = qobject_cast<QDialog*>(watched)) {
                sawDialog = true;
                connect(dialog, &QDialog::finished, this,
                        [this](int result) { accepted = result == QDialog::Accepted; });
            }
        }
        return QObject::eventFilter(watched, event);
    }
};

// Menu separators are layout, not commands, so the Rust catalogue does not
// carry them. `beforePath` is the command the separator precedes.
struct SeparatorRow {
    QStringList beforePath;
    QStringList path;
};

const SeparatorRow kSeparators[] = {
    {{QStringLiteral("File"), QStringLiteral("Close")}, {QStringLiteral("File")}},
    {{QStringLiteral("File"), QStringLiteral("Save")}, {QStringLiteral("File")}},
    {{QStringLiteral("File"), QStringLiteral("Place…")}, {QStringLiteral("File")}},
    {{QStringLiteral("File"), QStringLiteral("File Info…")}, {QStringLiteral("File")}},
    {{QStringLiteral("File"), QStringLiteral("Exit")}, {QStringLiteral("File")}},
    {{QStringLiteral("Edit"), QStringLiteral("Fade…")}, {QStringLiteral("Edit")}},
    {{QStringLiteral("Edit"), QStringLiteral("Cut")}, {QStringLiteral("Edit")}},
    {{QStringLiteral("Edit"), QStringLiteral("Check Spelling…")}, {QStringLiteral("Edit")}},
    {{QStringLiteral("Edit"), QStringLiteral("Fill…")}, {QStringLiteral("Edit")}},
    {{QStringLiteral("Edit"), QStringLiteral("Content-Aware Scale")}, {QStringLiteral("Edit")}},
    {{QStringLiteral("Edit"), QStringLiteral("Transform"), QStringLiteral("Scale")}, {QStringLiteral("Edit"), QStringLiteral("Transform")}},
    {{QStringLiteral("Edit"), QStringLiteral("Transform"), QStringLiteral("Rotate 180°")}, {QStringLiteral("Edit"), QStringLiteral("Transform")}},
    {{QStringLiteral("Edit"), QStringLiteral("Transform"), QStringLiteral("Flip Horizontal")}, {QStringLiteral("Edit"), QStringLiteral("Transform")}},
    {{QStringLiteral("Edit"), QStringLiteral("Define Brush Preset…")}, {QStringLiteral("Edit")}},
    {{QStringLiteral("Edit"), QStringLiteral("Purge"), QStringLiteral("Undo")}, {QStringLiteral("Edit")}},
    {{QStringLiteral("Edit"), QStringLiteral("Adobe PDF Presets…")}, {QStringLiteral("Edit")}},
    {{QStringLiteral("Edit"), QStringLiteral("Color Settings…")}, {QStringLiteral("Edit")}},
    {{QStringLiteral("Edit"), QStringLiteral("Keyboard Shortcuts…")}, {QStringLiteral("Edit")}},
    {{QStringLiteral("Image"), QStringLiteral("Mode"), QStringLiteral("8 Bits/Channel")}, {QStringLiteral("Image"), QStringLiteral("Mode")}},
    {{QStringLiteral("Image"), QStringLiteral("Mode"), QStringLiteral("Color Table")}, {QStringLiteral("Image"), QStringLiteral("Mode")}},
    {{QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Invert")}, {QStringLiteral("Image"), QStringLiteral("Adjustments")}},
    {{QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Shadows/Highlights")}, {QStringLiteral("Image"), QStringLiteral("Adjustments")}},
    {{QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Desaturate")}, {QStringLiteral("Image"), QStringLiteral("Adjustments")}},
    {{QStringLiteral("Image"), QStringLiteral("Auto Tone")}, {QStringLiteral("Image")}},
    {{QStringLiteral("Image"), QStringLiteral("Image Size…")}, {QStringLiteral("Image")}},
    {{QStringLiteral("Image"), QStringLiteral("Image Rotation"), QStringLiteral("180°")}, {QStringLiteral("Image")}},
    {{QStringLiteral("Image"), QStringLiteral("Crop")}, {QStringLiteral("Image")}},
    {{QStringLiteral("Image"), QStringLiteral("Variables"), QStringLiteral("Define…")}, {QStringLiteral("Image")}},
    {{QStringLiteral("Image"), QStringLiteral("Trap…")}, {QStringLiteral("Image")}},
    {{QStringLiteral("Layer"), QStringLiteral("Duplicate Layer…")}, {QStringLiteral("Layer")}},
    {{QStringLiteral("Layer"), QStringLiteral("Layer Style"), QStringLiteral("Blending Options…")}, {QStringLiteral("Layer")}},
    {{QStringLiteral("Layer"), QStringLiteral("Layer Style"), QStringLiteral("Copy Layer Style")}, {QStringLiteral("Layer"), QStringLiteral("Layer Style")}},
    {{QStringLiteral("Layer"), QStringLiteral("New Fill Layer"), QStringLiteral("Solid Color…")}, {QStringLiteral("Layer")}},
    {{QStringLiteral("Layer"), QStringLiteral("Layer Mask"), QStringLiteral("Reveal All")}, {QStringLiteral("Layer")}},
    {{QStringLiteral("Layer"), QStringLiteral("Smart Objects"), QStringLiteral("Convert to Smart Object")}, {QStringLiteral("Layer")}},
    {{QStringLiteral("Layer"), QStringLiteral("Smart Objects"), QStringLiteral("Reveal in File Manager")}, {QStringLiteral("Layer"), QStringLiteral("Smart Objects")}},
    {{QStringLiteral("Layer"), QStringLiteral("Smart Objects"), QStringLiteral("Embed Linked")}, {QStringLiteral("Layer"), QStringLiteral("Smart Objects")}},
    {{QStringLiteral("Layer"), QStringLiteral("Smart Objects"), QStringLiteral("Stack Mode"), QStringLiteral("None")}, {QStringLiteral("Layer"), QStringLiteral("Smart Objects")}},
    {{QStringLiteral("Layer"), QStringLiteral("Copy Shape Attributes")}, {QStringLiteral("Layer")}},
    {{QStringLiteral("Layer"), QStringLiteral("Group Layers")}, {QStringLiteral("Layer")}},
    {{QStringLiteral("Layer"), QStringLiteral("Merge"), QStringLiteral("Merge Layers")}, {QStringLiteral("Layer")}},
    {{QStringLiteral("Layer"), QStringLiteral("Matting"), QStringLiteral("Defringe…")}, {QStringLiteral("Layer")}},
    {{QStringLiteral("Select"), QStringLiteral("Reselect")}, {QStringLiteral("Select")}},
    {{QStringLiteral("Select"), QStringLiteral("All Layers")}, {QStringLiteral("Select")}},
    {{QStringLiteral("Select"), QStringLiteral("Color Range…")}, {QStringLiteral("Select")}},
    {{QStringLiteral("Select"), QStringLiteral("Modify"), QStringLiteral("Border…")}, {QStringLiteral("Select")}},
    {{QStringLiteral("Select"), QStringLiteral("Grow")}, {QStringLiteral("Select")}},
    {{QStringLiteral("Select"), QStringLiteral("Transform Selection")}, {QStringLiteral("Select")}},
    {{QStringLiteral("Filter"), QStringLiteral("Filter Gallery…")}, {QStringLiteral("Filter")}},
    {{QStringLiteral("Filter"), QStringLiteral("Artistic"), QStringLiteral("Colored Pencil")}, {QStringLiteral("Filter")}},
    {{QStringLiteral("Filter"), QStringLiteral("Extract…")}, {QStringLiteral("Filter")}},
    {{QStringLiteral("Filter"), QStringLiteral("Browse Filters Online…")}, {QStringLiteral("Filter")}},
    {{QStringLiteral("View"), QStringLiteral("Zoom In")}, {QStringLiteral("View")}},
    {{QStringLiteral("View"), QStringLiteral("Screen Mode"), QStringLiteral("Standard Screen Mode")}, {QStringLiteral("View")}},
    {{QStringLiteral("View"), QStringLiteral("Rulers")}, {QStringLiteral("View")}},
    {{QStringLiteral("View"), QStringLiteral("Lock Slices")}, {QStringLiteral("View")}},
    {{QStringLiteral("View"), QStringLiteral("Show"), QStringLiteral("Selection Edges")}, {QStringLiteral("View")}},
    {{QStringLiteral("View"), QStringLiteral("Tool Hints")}, {QStringLiteral("View")}},
    {{QStringLiteral("Window"), QStringLiteral("Arrange"), QStringLiteral("Cascade")}, {QStringLiteral("Window"), QStringLiteral("Arrange")}},
    {{QStringLiteral("Window"), QStringLiteral("Arrange"), QStringLiteral("Match Zoom")}, {QStringLiteral("Window"), QStringLiteral("Arrange")}},
    {{QStringLiteral("Window"), QStringLiteral("Arrange"), QStringLiteral("New Window For [file]")}, {QStringLiteral("Window"), QStringLiteral("Arrange")}},
    {{QStringLiteral("Window"), QStringLiteral("Workspace"), QStringLiteral("New Workspace…")}, {QStringLiteral("Window"), QStringLiteral("Workspace")}},
    {{QStringLiteral("Window"), QStringLiteral("Workspace"), QStringLiteral("Keyboard Shortcuts & Menus…")}, {QStringLiteral("Window"), QStringLiteral("Workspace")}},
    {{QStringLiteral("Window"), QStringLiteral("Panels"), QStringLiteral("3D")}, {QStringLiteral("Window")}},
    {{QStringLiteral("Window"), QStringLiteral("Options")}, {QStringLiteral("Window")}},
    // Owner-requested live UI scale, post-CS6 (CS6 only has four font sizes).
    {{QStringLiteral("Window"), QStringLiteral("UI Size")}, {QStringLiteral("Window")}},
    {{QStringLiteral("Help"), QStringLiteral("Kooka Pictura Help")}, {QStringLiteral("Help")}},
    {{QStringLiteral("Help"), QStringLiteral("About Plug-in")}, {QStringLiteral("Help")}},
    {{QStringLiteral("Help"), QStringLiteral("About Kooka Pictura")}, {QStringLiteral("Help")}},
    {{QStringLiteral("Help"), QStringLiteral("Developer"), QStringLiteral("Design System...")}, {QStringLiteral("Help")}},
};
constexpr int kSeparatorCount = int(sizeof(kSeparators) / sizeof(kSeparators[0]));

} // namespace

QString escapeMnemonics(QString label)
{
    return label.replace(QLatin1Char('&'), QStringLiteral("&&"));
}

QString commandDisplayText(const QString& source)
{
    const QString translated =
        QCoreApplication::translate("PicturaCommands", source.toUtf8().constData());
    if (translated == source && source.endsWith(QChar(u'…'))) {
        return QCoreApplication::translate("PicturaCommands", source.chopped(1).toUtf8().constData())
            + QChar(u'…');
    }
    return translated;
}

CommandRegistry::CommandRegistry(QObject* parent) : QObject(parent) {}

void CommandRegistry::add(const CommandSpec& spec)
{
    entries_.push_back(Entry{spec, nullptr, bindingList(spec.shortcut),
                             bindingList(spec.shortcut), commandDisplayText(spec.label), true, {}});
}

void CommandRegistry::add(const QString& id, const QStringList& path, const QString& label,
                          const QKeySequence& shortcut, bool implemented)
{
    CommandSpec spec;
    spec.id = id;
    spec.path = path;
    spec.label = label;
    spec.shortcut = shortcut;
    spec.implemented = implemented;
    entries_.push_back(Entry{spec, nullptr, bindingList(shortcut),
                             bindingList(shortcut), commandDisplayText(spec.label), true, {}});
}

void CommandRegistry::addSeparator(const QStringList& path)
{
    CommandSpec spec;
    spec.path = path;
    entries_.push_back(Entry{spec, nullptr, {}, {}, {}, true, {}});
}

void CommandRegistry::setHandler(const QString& id, std::function<void()> handler)
{
    handlers_.insert(id, std::move(handler));
}

void CommandRegistry::setContextHandler(const QString& id,
                                        std::function<void(const CommandContext&)> handler)
{
    contextHandlers_.insert(id, std::move(handler));
}

void CommandRegistry::setExecutor(const QString& id, CommandExecutor executor)
{
    executors_.insert(id, std::move(executor));
}

void CommandRegistry::setRecordingSink(CommandRecordingSink sink)
{
    recordingSink_ = std::move(sink);
}

void CommandRegistry::recordCommand(const QString& id, const CommandParams& params)
{
    if (dispatchDepth_ > 0) {
        dispatchRecorded_ = true;
    }
    if (recordingSink_) {
        recordingSink_(id, params);
    }
}

bool CommandRegistry::executeRecorded(const QString& id, const CommandParams& params,
                                      CommandMode mode)
{
    return executeRecordedImpl(id, params, mode, nullptr);
}

bool CommandRegistry::executeRecorded(const QString& id, CommandParams* params,
                                      CommandMode mode)
{
    if (!params) {
        lastError_ = QStringLiteral("no parameters for command %1").arg(id);
        return false;
    }
    return executeRecordedImpl(id, *params, mode, params);
}

namespace {
QString replayRefusal(const QString& id, const QString& reason)
{
    const QString base = QStringLiteral("command %1 refused replay").arg(id);
    return reason.isEmpty() ? base : QStringLiteral("%1: %2").arg(base, reason);
}
} // namespace

bool CommandRegistry::executeRecordedImpl(const QString& id, const CommandParams& params,
                                          CommandMode mode, CommandParams* editedOut)
{
    if (mode == CommandMode::Modal) {
        auto context = contextHandlers_.find(id);
        if (context != contextHandlers_.end()) {
            CommandParams edited = params;
            bool applied = false;
            context.value()(CommandContext{mode, params, &edited, &applied});
            if (!applied) {
                lastError_ = QStringLiteral("command %1 was cancelled").arg(id);
                qWarning().noquote() << lastError_;
                return false;
            }
            if (editedOut) {
                *editedOut = edited;
            }
            lastError_.clear();
            return true;
        }
        // A handler opens the command's normal dialog. It cannot report a
        // cancel or the entered values yet; commands that need that register a
        // context handler above.
        auto handler = handlers_.find(id);
        if (handler != handlers_.end()) {
            ModalDialogWatcher watcher;
            if (qApp) {
                qApp->installEventFilter(&watcher);
            }
            handler.value()();
            if (qApp) {
                qApp->removeEventFilter(&watcher);
            }
            if (watcher.sawDialog && !watcher.accepted) {
                lastError_ = QStringLiteral("command %1 was cancelled").arg(id);
                qWarning().noquote() << lastError_;
                return false;
            }
            lastError_.clear();
            return true;
        }
        auto executor = executors_.find(id);
        if (executor != executors_.end()) {
            replayReason_.clear();
            if (!executor.value()(params)) {
                lastError_ = replayRefusal(id, replayReason_);
                qWarning().noquote() << lastError_;
                return false;
            }
            lastError_.clear();
            return true;
        }
        lastError_ = QStringLiteral("no modal handler for command %1").arg(id);
        qWarning().noquote() << lastError_;
        return false;
    }
    auto executor = executors_.find(id);
    if (executor == executors_.end()) {
        auto handler = handlers_.find(id);
        if (handler != handlers_.end() && !command_is_modal(id)) {
            handler.value()();
            lastError_.clear();
            return true;
        }
        lastError_ = QStringLiteral("no executor for command %1").arg(id);
        qWarning().noquote() << lastError_;
        return false;
    }
    replayReason_.clear();
    if (!executor.value()(params)) {
        lastError_ = replayRefusal(id, replayReason_);
        qWarning().noquote() << lastError_;
        return false;
    }
    lastError_.clear();
    return true;
}

void CommandRegistry::setImplemented(const QString& id, bool implemented)
{
    for (Entry& entry : entries_) {
        if (!entry.spec.id.isEmpty() && entry.spec.id == id) {
            entry.spec.implemented = implemented;
            return;
        }
    }
}

bool CommandRegistry::hasHandler(const QString& id) const
{
    return handlers_.contains(id) || contextHandlers_.contains(id);
}

void CommandRegistry::setEnabledProvider(const QString& id, std::function<bool()> enabled)
{
    enabledProviders_.insert(id, std::move(enabled));
}

void CommandRegistry::setBlockedProvider(std::function<bool(const CommandSpec&)> blocked)
{
    blockedProvider_ = std::move(blocked);
}

void CommandRegistry::setCheckedProvider(const QString& id, std::function<bool()> checked)
{
    checkedProviders_.insert(id, std::move(checked));
}

void CommandRegistry::setLabelProvider(const QString& id, std::function<QString()> label)
{
    labelProviders_.insert(id, std::move(label));
}

QString CommandRegistry::menuText(const Entry& entry) const
{
    const auto provider = labelProviders_.constFind(entry.spec.id);
    return escapeMnemonics(provider != labelProviders_.cend() ? provider.value()()
                                                              : entry.displayLabel);
}

const CommandRegistry::Entry* CommandRegistry::entry(const QString& id) const
{
    for (const Entry& entry : entries_) {
        if (!entry.spec.id.isEmpty() && entry.spec.id == id) {
            return &entry;
        }
    }
    return nullptr;
}

QAction* CommandRegistry::action(const QString& id) const
{
    const Entry* found = entry(id);
    return found ? found->action : nullptr;
}

QAction* CommandRegistry::detachedAction(const QString& id, QObject* parent) const
{
    const Entry* found = entry(id);
    if (!found) {
        return nullptr;
    }
    auto* action = new QAction(parent);
    action->setText(menuText(*found));
    action->setEnabled(enabled(found->spec, documentState()));
    action->setCheckable(found->spec.checkable);
    if (found->spec.checkable && checkedProviders_.contains(id)) {
        action->setChecked(checkedProviders_.value(id)());
    }
    action->setData(id);
    return action;
}

void CommandRegistry::applyState(QAction* action) const
{
    if (!action) {
        return;
    }
    const QString id = action->data().toString();
    if (id.isEmpty()) {
        return;
    }
    const Entry* found = entry(id);
    if (!found) {
        return;
    }
    const CommandSpec& spec = found->spec;
    action->setEnabled(enabled(spec, documentState()));
    if (spec.checkable && !action->isCheckable()) {
        action->setCheckable(true);
    }
    // A panel row may be checkable while the command is not (Actions > Button
    // Mode); only a provider sets the state, so the panel's own hook can still
    // own it.
    if (checkedProviders_.contains(spec.id)) {
        action->setChecked(checkedProviders_.value(spec.id)());
    }
    action->setText(menuText(*found));
}

QList<QKeySequence> CommandRegistry::shortcuts(const QString& id) const
{
    const Entry* found = entry(id);
    return found ? found->shortcuts : QList<QKeySequence>();
}

QList<QKeySequence> CommandRegistry::defaultShortcuts(const QString& id) const
{
    const Entry* found = entry(id);
    return found ? found->defaults : QList<QKeySequence>();
}

void CommandRegistry::setShortcuts(const QString& id, const QList<QKeySequence>& shortcuts)
{
    for (Entry& entry : entries_) {
        if (!entry.spec.id.isEmpty() && entry.spec.id == id) {
            entry.shortcuts = shortcuts;
            if (entry.action) {
                entry.action->setShortcuts(shortcuts);
            }
            Q_EMIT shortcutsChanged(id);
            return;
        }
    }
}

QString CommandRegistry::commandForShortcut(const QKeySequence& shortcut) const
{
    if (shortcut.isEmpty()) {
        return QString();
    }
    for (const Entry& entry : entries_) {
        if (!entry.spec.id.isEmpty() && entry.shortcuts.contains(shortcut)) {
            return entry.spec.id;
        }
    }
    return QString();
}

QHash<QString, QList<QKeySequence>> CommandRegistry::shortcutOverrides() const
{
    QHash<QString, QList<QKeySequence>> overrides;
    for (const Entry& entry : entries_) {
        if (!entry.spec.id.isEmpty() && entry.shortcuts != entry.defaults) {
            overrides.insert(entry.spec.id, entry.shortcuts);
        }
    }
    return overrides;
}

void CommandRegistry::buildMenuBar(QMenuBar* menuBar)
{
    menuBar_ = menuBar;
    menus_.clear();
    menuPaths_.clear();
    if (!menuBar_) {
        return;
    }

    menuBar->clear();
    const QList<QMenu*> previous = menuBar->findChildren<QMenu*>(Qt::FindDirectChildrenOnly);
    for (QMenu* menu : previous) {
        delete menu;
    }
    for (QAction* action : shortcutActions_) {
        delete action;
    }
    shortcutActions_.clear();

    for (Entry& entry : entries_) {
        entry.action = nullptr;
        const QStringList& path = entry.spec.path;
        if (path.isEmpty()) {
            // A panel-only command still needs an action so its shortcut is
            // live; attach it to the window, never to the menu bar.
            QWidget* owner = menuBar->parentWidget();
            auto* action = new QAction(owner ? static_cast<QObject*>(owner) : menuBar);
            action->setData(entry.spec.id);
            action->setShortcuts(entry.shortcuts);
            action->setCheckable(entry.spec.checkable);
            const QString id = entry.spec.id;
            connect(action, &QAction::triggered, this, [this, id] { dispatch(id); });
            if (owner) {
                owner->addAction(action);
            }
            entry.action = action;
            shortcutActions_.append(action);
            continue;
        }

        const bool separator = entry.spec.id.isEmpty();
        const int menuCount = separator ? path.size() : path.size() - 1;

        QMenu* parent = nullptr;
        QString key;
        for (int i = 0; i < menuCount; ++i) {
            key = (i == 0) ? path.at(0) : key + QChar(u'\x1f') + path.at(i);
            QMenu* menu = menus_.value(key);
            if (!menu) {
                const QString title = escapeMnemonics(commandDisplayText(path.at(i)));
                menu = parent ? parent->addMenu(title) : menuBar->addMenu(title);
                // Keep the explicit menu hierarchy: Qt's macOS text heuristic
                // would otherwise move a submenu titled Preferences into the
                // application menu, removing Edit > Preferences.
                menu->menuAction()->setMenuRole(QAction::NoRole);
                menus_.insert(key, menu);
                menuPaths_.insert(key, path.mid(0, i + 1));
                connect(menu, &QMenu::aboutToShow, this, &CommandRegistry::refresh);
            }
            parent = menu;
        }

        if (!parent) {
            continue;
        }
        if (separator) {
            entry.separator = parent->addSeparator();
            continue;
        }

        entry.action = createMenuAction(entry, parent, nullptr);
    }

    refresh();
}

QAction* CommandRegistry::createMenuAction(Entry& entry, QMenu* menu, QAction* before)
{
    auto* item = new QAction(escapeMnemonics(entry.displayLabel), menu);
    item->setData(entry.spec.id);
    item->setProperty("picturaUserLabel", !entry.translatable);
    item->setShortcuts(entry.shortcuts);
    item->setCheckable(entry.spec.checkable);
    const QString id = entry.spec.id;
    connect(item, &QAction::triggered, this, [this, id] { dispatch(id); });
    menu->insertAction(before, item);
    return item;
}

void CommandRegistry::insertAfter(const CommandSpec& spec, const QString& afterId)
{
    std::size_t index = entries_.size();
    for (std::size_t i = 0; i < entries_.size(); ++i) {
        if (!entries_[i].spec.id.isEmpty() && entries_[i].spec.id == afterId) {
            index = i + 1;
            break;
        }
    }
    const auto inserted = entries_.insert(
        entries_.begin() + static_cast<std::ptrdiff_t>(index),
        Entry{spec, nullptr, bindingList(spec.shortcut), bindingList(spec.shortcut),
              spec.label, false, {}});
    Entry& entry = *inserted;
    const QStringList parentPath = spec.path.mid(0, spec.path.size() - 1);
    if (QMenu* parent = parentPath.isEmpty() ? nullptr : menu(parentPath)) {
        // Before the first later item of this menu that is in it now: menu
        // customization takes hidden items out while the menu is closed, and
        // the separator ending a section is always there.
        QAction* before = nullptr;
        const QList<QAction*> present = parent->actions();
        for (auto it = inserted + 1; it != entries_.end() && !before; ++it) {
            const bool separator = it->spec.id.isEmpty();
            const QStringList itParent = separator ? it->spec.path : it->spec.path.mid(0, it->spec.path.size() - 1);
            if (itParent != parentPath) {
                continue;
            }
            QAction* candidate = separator ? it->separator.data() : it->action;
            if (candidate && present.contains(candidate)) {
                before = candidate;
            }
        }
        entry.action = createMenuAction(entry, parent, before);
    }
    Q_EMIT commandsChanged();
}

void CommandRegistry::remove(const QString& id)
{
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        if (it->spec.id.isEmpty() || it->spec.id != id) {
            continue;
        }
        if (it->action) {
            shortcutActions_.removeAll(it->action);
            delete it->action;
        }
        entries_.erase(it);
        handlers_.remove(id);
        contextHandlers_.remove(id);
        executors_.remove(id);
        enabledProviders_.remove(id);
        checkedProviders_.remove(id);
        labelProviders_.remove(id);
        Q_EMIT commandsChanged();
        return;
    }
}

void CommandRegistry::setLabel(const QString& id, const QString& label)
{
    for (Entry& entry : entries_) {
        if (entry.spec.id.isEmpty() || entry.spec.id != id) {
            continue;
        }
        entry.spec.label = label;
        entry.translatable = false;
        if (!entry.spec.path.isEmpty()) {
            entry.spec.path.last() = label;
        }
        entry.displayLabel = label;
        if (entry.action) {
            entry.action->setProperty("picturaUserLabel", true);
            entry.action->setText(escapeMnemonics(label));
        }
        return;
    }
}

QMenu* CommandRegistry::menu(const QStringList& canonicalPath) const
{
    return menus_.value(canonicalPath.join(QChar(u'\x1f')));
}

void CommandRegistry::setDocumentStateProvider(std::function<CommandDocumentState()> provider)
{
    documentStateProvider_ = std::move(provider);
}

std::optional<CommandDocumentState> CommandRegistry::documentState() const
{
    if (!documentStateProvider_) {
        return std::nullopt;
    }
    return documentStateProvider_();
}

bool CommandRegistry::enabled(const CommandSpec& spec,
                              const std::optional<CommandDocumentState>& state) const
{
    if (!spec.implemented || !hasHandler(spec.id) || (state && !state->satisfies(spec.needs))) {
        return false;
    }
    const auto provider = enabledProviders_.constFind(spec.id);
    if (provider != enabledProviders_.constEnd() && !provider.value()()) {
        return false;
    }
    return !(blockedProvider_ && blockedProvider_(spec));
}

void CommandRegistry::refresh()
{
    ++refreshCount_;
    const std::optional<CommandDocumentState> state = documentState();
    for (Entry& entry : entries_) {
        if (!entry.action) {
            continue;
        }
        const CommandSpec& spec = entry.spec;
        const auto start = std::chrono::steady_clock::now();

        entry.action->setEnabled(enabled(spec, state));

        if (spec.checkable) {
            const bool checked = checkedProviders_.contains(spec.id) && checkedProviders_[spec.id]();
            entry.action->setChecked(checked);
        }

        entry.action->setText(menuText(entry));
        // Name each command whose providers cost a noticeable share of a
        // refresh, so a provider that scans the document shows up by id.
        if (paintTimingLevel() > 0) {
            const double ms = std::chrono::duration<double, std::milli>(
                                  std::chrono::steady_clock::now() - start)
                                  .count();
            if (ms >= 1.0) {
                std::fprintf(stderr, "[paint-timing]   registry %-40s %8.2f ms\n",
                             qPrintable(spec.id), ms);
            }
        }
    }
}

namespace {
// Commands whose recording is reported later (async save/open, a modal tool
// session, or a context handler that owns its own recording).
bool recordsOutsideDispatch(const QString& id)
{
    static const QStringList kExcluded = {
        QStringLiteral("file.open"),
        QStringLiteral("file.openAs"),
        QStringLiteral("file.openAsSmartObject"),
        QStringLiteral("file.place"),
        QStringLiteral("file.save"),
        QStringLiteral("file.saveAs"),
        QStringLiteral("edit.freeTransform"),
        QStringLiteral("edit.puppetWarp"),
        QStringLiteral("edit.content.aware.scale"),
        QStringLiteral("edit.warp"),
        QStringLiteral("edit.transform.selection"),
        QStringLiteral("edit.find.and.replace.text"),
        QStringLiteral("image.adjustments.huesaturation"),
        QStringLiteral("image.adjustments.channel.mixer"),
        QStringLiteral("image.adjustments.levels"),
        QStringLiteral("image.adjustments.curves"),
        QStringLiteral("image.adjustments.color.balance"),
        QStringLiteral("type.warp.text"),
        QStringLiteral("type.load.default.type.styles"),
        QStringLiteral("type.replace.all.missing.fonts"),
    };
    return kExcluded.contains(id) || id.startsWith(QStringLiteral("edit.transform."));
}
} // namespace

void CommandRegistry::retranslate()
{
    for (Entry& entry : entries_) {
        if (entry.spec.id.isEmpty() || !entry.translatable || entry.separator) {
            continue;
        }
        entry.displayLabel = commandDisplayText(entry.spec.label);
    }
    for (auto it = menuPaths_.cbegin(); it != menuPaths_.cend(); ++it) {
        QMenu* menu = menus_.value(it.key());
        if (!menu || it.value().isEmpty()) {
            continue;
        }
        menu->setTitle(escapeMnemonics(commandDisplayText(it.value().last())));
    }
    refresh();
}

bool CommandRegistry::dispatch(const QString& id)
{
    if (blockedProvider_) {
        for (const Entry& entry : entries_) {
            if (entry.spec.id == id && blockedProvider_(entry.spec)) {
                return false;
            }
        }
    }
    const bool autoRecord = recordingSink_ && dispatchDepth_ == 0
        && !contextHandlers_.contains(id) && !recordsOutsideDispatch(id)
        && command_is_recordable(id);
    ModalDialogWatcher watcher;
    if (autoRecord && qApp) {
        qApp->installEventFilter(&watcher);
    }
    const bool outermost = dispatchDepth_ == 0;
    const auto start = std::chrono::steady_clock::now();
    if (dispatchDepth_ == 0) {
        dispatchRecorded_ = false;
    }
    ++dispatchDepth_;
    bool handled = false;
    auto context = contextHandlers_.find(id);
    if (context != contextHandlers_.end()) {
        context.value()(CommandContext{CommandMode::Ui, CommandParams{}});
        handled = true;
    } else {
        auto handler = handlers_.find(id);
        if (handler != handlers_.end()) {
            handler.value()();
            handled = true;
        }
    }
    --dispatchDepth_;
    if (outermost) {
        lastOperationMs_ = std::chrono::duration_cast<std::chrono::milliseconds>(
                               std::chrono::steady_clock::now() - start)
                               .count();
    }
    if (autoRecord && qApp) {
        qApp->removeEventFilter(&watcher);
    }
    if (handled && autoRecord && !dispatchRecorded_
        && !(watcher.sawDialog && !watcher.accepted)) {
        recordingSink_(id, CommandParams{});
    }
    if (outermost) {
        Q_EMIT operationTimed();
    }
    return handled;
}

bool CommandRegistry::isModal(const QString& id) const
{
    if (command_is_modal(id)) {
        return true;
    }
    // Every parameterised filter opens its own dialog. Deriving the set from
    // the filter table keeps a new filter from being forgotten.
    static const QSet<QString> kFilterDialogs = [] {
        QSet<QString> ids;
        for (const FilterCommandSpec& spec : filterCommands()) {
            if (!spec.params.isEmpty()) {
                ids.insert(commandIdForPath(spec.path));
            }
        }
        return ids;
    }();
    return kFilterDialogs.contains(id);
}

QStringList CommandRegistry::topLevelTitles() const
{
    QStringList titles;
    for (const Entry& entry : entries_) {
        if (entry.spec.path.isEmpty()) {
            continue;
        }
        const QString& top = entry.spec.path.first();
        if (!titles.contains(top)) {
            titles.append(top);
        }
    }
    return titles;
}

QList<CommandInfo> CommandRegistry::describe() const
{
    QList<CommandInfo> infos;
    const std::optional<CommandDocumentState> state = documentState();
    for (const Entry& entry : entries_) {
        if (entry.spec.id.isEmpty()) {
            continue;
        }
        CommandInfo info;
        info.id = entry.spec.id;
        info.path = entry.spec.path;
        info.label = entry.spec.label;
        info.implemented = entry.spec.implemented;
        if (entry.action) {
            info.enabled = entry.action->isEnabled();
            info.checked = entry.action->isChecked();
        } else {
            info.enabled = enabled(entry.spec, state);
            info.checked = entry.spec.checkable && checkedProviders_.contains(entry.spec.id)
                           && checkedProviders_.value(entry.spec.id)();
        }
        infos.append(info);
    }
    return infos;
}

void addDefaultCommands(CommandRegistry& registry)
{
    for (const CommandSpecRow& row : command_catalogue()) {
        if (row.extended_only && !edition_is_extended()) {
            continue;
        }
        for (int i = 0; i < kSeparatorCount; ++i) {
            if (kSeparators[i].beforePath == row.path) {
                registry.addSeparator(kSeparators[i].path);
            }
        }
        if (row.id.isEmpty()) {
            continue;
        }
        CommandSpec spec;
        spec.id = row.id;
        spec.path = row.path;
        spec.label = row.label;
        spec.shortcut =
            row.shortcut.isEmpty() ? QKeySequence() : QKeySequence(row.shortcut);
        spec.implemented = row.implemented;
        spec.checkable = row.checkable;
        spec.needs = CommandRequires{row.requires_document, row.requires_modes,
                                        row.requires_depths, row.requires_selection,
                                        int(row.requires_min_layers)};
        registry.add(spec);
    }
}

QString commandIdForPath(const QStringList& path)
{
    return command_id_for_path(path);
}

const QList<PanelToggle>& panelToggles()
{
    static const QList<PanelToggle> toggles = {
        {command_ids::WindowPanelsLayers, "layersPanel"},
        {command_ids::WindowPanelsNavigator, "navigatorPanel"},
        {command_ids::WindowPanelsHistory, "historyPanel"},
        {command_ids::WindowPanelsColor, "colorPanel"},
        {command_ids::WindowPanelsFiles, "filesPanel"},
        {command_ids::WindowPanelsSwatches, "swatchesPanel"},
        {command_ids::WindowPanelsInfo, "infoPanel"},
        {command_ids::WindowPanelsHistogram, "histogramPanel"},
        {command_ids::WindowPanelsGradients, "gradientsPanel"},
        {command_ids::WindowPanelsPatterns, "patternsPanel"},
        {command_ids::WindowPanelsStyles, "stylesPanel"},
        {command_ids::WindowPanelsNotes, "notesPanel"},
        {command_ids::WindowPanelsMeasurementLog, "measurementLogPanel"},
        {command_ids::WindowPanelsProperties, "propertiesPanel"},
        {command_ids::WindowPanelsAdjustments, "adjustmentsPanel"},
        {command_ids::WindowPanelsChannels, "channelsPanel"},
        {command_ids::WindowPanelsPaths, "pathsPanel"},
        {command_ids::WindowPanelsActions, "actionsPanel"},
        {command_ids::WindowPanelsBrush, "brushPanel"},
        {"window.panels.brush.presets", "brushPresetsPanel"},
        {command_ids::WindowPanelsCloneSource, "cloneSourcePanel"},
        {command_ids::WindowPanelsToolPresets, "toolPresetsPanel"},
        {"window.panels.layer.comps", "layerCompsPanel"},
        {command_ids::WindowPanelsCharacter, "characterPanel"},
        {command_ids::WindowPanelsParagraph, "paragraphPanel"},
        {command_ids::WindowPanelsGlyphs, "glyphsPanel"},
        {command_ids::WindowPanelsParagraphStyles, "paragraphStylesPanel"},
        {command_ids::WindowPanelsCharacterStyles, "characterStylesPanel"},
        {command_ids::TypePanelsCharacter, "characterPanel"},
        {command_ids::TypePanelsParagraph, "paragraphPanel"},
        {command_ids::TypePanelsParagraphStyles, "paragraphStylesPanel"},
        {command_ids::TypePanelsCharacterStyles, "characterStylesPanel"},
        {command_ids::TypePanelsGlyphs, "glyphsPanel"},
    };
    return toggles;
}

} // namespace pictura

#include "moc_commands.cpp"
