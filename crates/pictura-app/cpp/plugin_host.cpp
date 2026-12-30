#include "plugin_host.h"

#include "about_plugin_dialog.h"
#include "api/engine_bridge.h"
#include "commands.h"
#include "frame.h"
#include "plugin_error_banner.h"
#include "plugin_manager_dialog.h"
#include "preferences.h"

#include <QtCore/QByteArray>
#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QStandardPaths>
#include <QtGui/QAction>
#include <QtWidgets/QMenu>
#include <QtWidgets/QStatusBar>

namespace pictura {
namespace {

QString fromRust(const ::rust::String& value)
{
    return QString::fromUtf8(value.data(), static_cast<qsizetype>(value.size()));
}

::rust::Str view(const QByteArray& bytes)
{
    return ::rust::Str(bytes.constData(), static_cast<size_t>(bytes.size()));
}

QJsonObject parseObject(const QString& text)
{
    return QJsonDocument::fromJson(text.toUtf8()).object();
}

QStringList stringList(const QJsonArray& array)
{
    QStringList values;
    for (const QJsonValue& value : array) {
        values.append(value.toString());
    }
    return values;
}

} // namespace

PluginHost::PluginHost(PicturaMainWindow& frame)
    : QObject(&frame)
    , frame_(frame)
{
    banner_ = new PluginErrorBanner(&frame);
    banner_->move(16, 16);
}

PluginHost::~PluginHost() = default;

QString PluginHost::pluginDirectory() const
{
    const QString override = qEnvironmentVariable("PICTURA_PLUGIN_DIR");
    if (!override.isEmpty()) {
        return override;
    }
    return QDir(QCoreApplication::applicationDirPath()).filePath(QStringLiteral("Plug-ins"));
}

void PluginHost::configure(const Preferences& prefs)
{
    additional_ = prefs.additionalPluginsFolder;
    disabled_ = prefs.disabledPluginIds;
    const QByteArray root = pluginDirectory().toUtf8();
    const QByteArray extra = additional_.toUtf8();
    const QByteArray disabled = disabled_.join(QLatin1Char('\n')).toUtf8();
    const QString snapshotText = fromRust(plugin_configure(view(root), view(extra), view(disabled)));
    const QJsonObject parsed = parseObject(snapshotText);
    updateBanner(parsed);
    refreshMenus();
    emit changed();
}

void PluginHost::reload()
{
    const QJsonObject parsed = parseObject(fromRust(plugin_reload()));
    updateBanner(parsed);
    refreshMenus();
    emit changed();
}

QJsonObject PluginHost::snapshot() const
{
    return parseObject(fromRust(plugin_snapshot()));
}

QJsonObject PluginHost::about(const QString& id) const
{
    const QByteArray bytes = id.toUtf8();
    return parseObject(fromRust(plugin_about(view(bytes))));
}

void PluginHost::setEnabled(const QString& id, bool enabled)
{
    auto before = loadPreferences();
    auto after = before;
    if (enabled) {
        after.disabledPluginIds.removeAll(id);
    } else if (!after.disabledPluginIds.contains(id)) {
        after.disabledPluginIds.append(id);
    }
    if (!savePreferences(before, after)) {
        showErrorBanner(tr("The plug-in preference could not be saved."));
        return;
    }
    disabled_ = after.disabledPluginIds;
    const QByteArray bytes = id.toUtf8();
    const QJsonObject parsed = parseObject(fromRust(plugin_set_enabled(view(bytes), enabled)));
    updateBanner(parsed);
    refreshMenus();
    emit changed();
}

bool PluginHost::dispatch(const QString& id, const QString& route)
{
    const QByteArray idBytes = id.toUtf8();
    const QByteArray routeBytes = route.toUtf8();
    const QJsonObject result = parseObject(fromRust(
        plugin_dispatch(view(idBytes), view(routeBytes), 0, 0, 1, 1)));
    const bool ok = result.value(QStringLiteral("ok")).toBool();
    if (!ok) {
        if (result.value(QStringLiteral("disabled")).toBool()) {
            setEnabled(id, false);
        }
        const QString message = result.value(QStringLiteral("message")).toString();
        showErrorBanner(message.isEmpty() ? tr("The plug-in failed.") : message);
        if (frame_.statusBar()) {
            frame_.statusBar()->showMessage(message, 8000);
        }
        return false;
    }
    if (frame_.statusBar()) {
        frame_.statusBar()->showMessage(
            tr("Plug-in ran on an internal buffer; document hand-off is not yet wired."), 4000);
    }
    return true;
}

QStringList pluginFormatFilters()
{
    QStringList filters;
    const ::rust::Vec<::rust::String> values = plugin_format_filters();
    for (const auto& value : values) {
        filters.append(fromRust(value));
    }
    return filters;
}

QStringList PluginHost::formatFilters() const
{
    return pluginFormatFilters();
}

void PluginHost::attachMenus(CommandRegistry* commands)
{
    commands_ = commands;
    refreshMenus();
}

void PluginHost::refreshMenus()
{
    for (QAction* action : dynamicActions_) {
        delete action;
    }
    dynamicActions_.clear();
    for (const QPointer<QMenu>& menu : dynamicMenus_) {
        if (menu) {
            if (auto* parent = qobject_cast<QMenu*>(menu->parentWidget())) {
                parent->removeAction(menu->menuAction());
            }
            delete menu.data();
        }
    }
    dynamicMenus_.clear();
    if (!commands_) {
        return;
    }
    const QJsonObject menus = snapshot().value(QStringLiteral("menus")).toObject();
    const auto addEntry = [this](const QJsonObject& entry, const QString& route) {
        const QString id = entry.value(QStringLiteral("plugin_id")).toString();
        const QString label = entry.value(QStringLiteral("label")).toString();
        const QStringList path = stringList(entry.value(QStringLiteral("path")).toArray());
        if (id.isEmpty() || label.isEmpty() || path.size() < 2) {
            return;
        }
        QMenu* parentMenu = nullptr;
        if (path.first() == QStringLiteral("Filter") && path.size() >= 3) {
            QMenu* filterMenu = commands_->menu({QStringLiteral("Filter")});
            if (!filterMenu) {
                return;
            }
            const QString category = escapeMnemonics(path.at(1));
            QMenu* submenu = nullptr;
            for (QAction* action : filterMenu->actions()) {
                if (action->menu() && action->text() == category) {
                    submenu = action->menu();
                    break;
                }
            }
            if (!submenu) {
                submenu = filterMenu->addMenu(category);
                dynamicMenus_.append(submenu);
            }
            parentMenu = submenu;
        } else {
            parentMenu = commands_->menu(path.mid(0, path.size() - 1));
        }
        if (!parentMenu) {
            return;
        }
        QAction* action = parentMenu->addAction(escapeMnemonics(label));
        action->setData(QStringLiteral("plugin:") + id);
        connect(action, &QAction::triggered, this,
                [this, id, route] { dispatch(id, route); });
        dynamicActions_.append(action);
    };
    for (const QJsonValue& value : menus.value(QStringLiteral("filter")).toArray()) {
        addEntry(value.toObject(), QStringLiteral("filter"));
    }
    for (const QJsonValue& value : menus.value(QStringLiteral("import")).toArray()) {
        addEntry(value.toObject(), QStringLiteral("import"));
    }
    for (const QJsonValue& value : menus.value(QStringLiteral("export")).toArray()) {
        addEntry(value.toObject(), QStringLiteral("export"));
    }
}

void PluginHost::updateBanner(const QJsonObject& snapshot)
{
    if (!banner_) {
        return;
    }
    QStringList messages;
    for (const QJsonValue& value : snapshot.value(QStringLiteral("errors")).toArray()) {
        const QString message = value.toObject().value(QStringLiteral("message")).toString();
        if (!message.isEmpty() && !messages.contains(message)) {
            messages.append(message);
        }
    }
    for (const QJsonValue& value : snapshot.value(QStringLiteral("warnings")).toArray()) {
        const QString message = value.toString();
        if (!message.isEmpty() && !messages.contains(message)) {
            messages.append(message);
        }
    }
    if (messages.isEmpty()) {
        banner_->setMessage(QString());
    } else {
        banner_->setMessage(messages.join(QLatin1Char('\n')));
        banner_->adjustSize();
        banner_->move(16, 16);
        banner_->raise();
    }
}

void PluginHost::showErrorBanner(const QString& message)
{
    if (banner_) {
        banner_->setMessage(message);
        banner_->adjustSize();
        banner_->move(16, 16);
        banner_->raise();
    }
}

void PluginHost::openManagerDialog()
{
    if (managerDialog_ && managerDialog_->isVisible()) {
        managerDialog_->raise();
        managerDialog_->activateWindow();
        return;
    }
    auto* dialog = new PluginManagerDialog(*this, &frame_);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    managerDialog_ = dialog;
    dialog->show();
    dialog->raise();
}

void PluginHost::openAboutDialog(const QString& id)
{
    QString pluginId = id;
    if (pluginId.isEmpty()) {
        const QJsonArray plugins = snapshot().value(QStringLiteral("plugins")).toArray();
        if (!plugins.isEmpty()) {
            pluginId = plugins.first().toObject().value(QStringLiteral("id")).toString();
        }
    }
    const QJsonObject data = pluginId.isEmpty() ? QJsonObject() : about(pluginId);
    auto* dialog = new AboutPluginDialog(data, &frame_);
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    dialog->show();
    dialog->raise();
}

QString PluginHost::fixturePath(const QString& name)
{
    const QByteArray bytes = name.toUtf8();
    return fromRust(plugin_fixture_path(view(bytes)));
}

} // namespace pictura

#include "moc_plugin_host.cpp"
