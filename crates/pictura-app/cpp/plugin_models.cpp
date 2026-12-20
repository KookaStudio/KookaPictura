#include "plugin_models.h"

#include <QtCore/QJsonArray>
#include <QtCore/QStringList>

namespace pictura {

PluginListModel::PluginListModel(QObject* parent)
    : QAbstractTableModel(parent)
{
}

int PluginListModel::rowCount(const QModelIndex& parent) const
{
    if (parent.isValid()) {
        return 0;
    }
    return snapshot_.value(QStringLiteral("plugins")).toArray().size();
}

int PluginListModel::columnCount(const QModelIndex& parent) const
{
    return parent.isValid() ? 0 : ColumnCount;
}

QJsonObject PluginListModel::pluginAt(int row) const
{
    const QJsonArray plugins = snapshot_.value(QStringLiteral("plugins")).toArray();
    return row >= 0 && row < plugins.size() ? plugins.at(row).toObject() : QJsonObject();
}

QString PluginListModel::idAt(int row) const
{
    return pluginAt(row).value(QStringLiteral("id")).toString();
}

QString PluginListModel::warningAt(int row) const
{
    const QJsonObject plugin = pluginAt(row);
    QStringList warnings;
    for (const QJsonValue& value : plugin.value(QStringLiteral("warnings")).toArray()) {
        warnings.append(value.toString());
    }
    return warnings.join(QLatin1Char('\n'));
}

QVariant PluginListModel::data(const QModelIndex& index, int role) const
{
    if (!index.isValid() || index.row() < 0 || index.row() >= rowCount()) {
        return {};
    }
    const QJsonObject plugin = pluginAt(index.row());
    if (role == Qt::ToolTipRole) {
        const QString warning = warningAt(index.row());
        return warning.isEmpty() ? plugin.value(QStringLiteral("source_path")).toString() : warning;
    }
    if (role == Qt::CheckStateRole && index.column() == EnabledColumn) {
        return plugin.value(QStringLiteral("enabled")).toBool() ? Qt::Checked : Qt::Unchecked;
    }
    if (role != Qt::DisplayRole) {
        return {};
    }
    switch (index.column()) {
    case IdColumn:
        return plugin.value(QStringLiteral("id")).toString();
    case KindColumn:
        return plugin.value(QStringLiteral("kind")).toString();
    case NameColumn:
        return plugin.value(QStringLiteral("name")).toString();
    case CategoryColumn:
        return plugin.value(QStringLiteral("category")).toString();
    case VersionColumn:
        return plugin.value(QStringLiteral("version")).toString();
    case CapabilitiesColumn: {
        QStringList names;
        for (const QJsonValue& value : plugin.value(QStringLiteral("capabilities")).toArray()) {
            names.append(value.toString());
        }
        return names.join(QStringLiteral(", "));
    }
    case SourceColumn:
        return plugin.value(QStringLiteral("source_path")).toString();
    case EnabledColumn:
        return plugin.value(QStringLiteral("enabled")).toBool() ? QStringLiteral("Yes")
                                                                : QStringLiteral("No");
    default:
        return {};
    }
}

QVariant PluginListModel::headerData(int section, Qt::Orientation orientation, int role) const
{
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) {
        return QAbstractTableModel::headerData(section, orientation, role);
    }
    switch (section) {
    case IdColumn:
        return QStringLiteral("Id");
    case KindColumn:
        return QStringLiteral("Kind");
    case NameColumn:
        return QStringLiteral("Name");
    case CategoryColumn:
        return QStringLiteral("Category");
    case VersionColumn:
        return QStringLiteral("Version");
    case CapabilitiesColumn:
        return QStringLiteral("Granted Capabilities");
    case SourceColumn:
        return QStringLiteral("Source Path");
    case EnabledColumn:
        return QStringLiteral("Enabled");
    default:
        return {};
    }
}

Qt::ItemFlags PluginListModel::flags(const QModelIndex& index) const
{
    Qt::ItemFlags result = QAbstractTableModel::flags(index);
    if (index.isValid() && index.column() == EnabledColumn) {
        result |= Qt::ItemIsUserCheckable;
    }
    return result;
}

bool PluginListModel::setData(const QModelIndex& index, const QVariant& value, int role)
{
    if (!index.isValid() || index.column() != EnabledColumn || role != Qt::CheckStateRole) {
        return false;
    }
    if (!enabledHandler_) {
        return false;
    }
    const QString id = idAt(index.row());
    if (id.isEmpty()) {
        return false;
    }
    enabledHandler_(id, value.toInt() == Qt::Checked);
    return true;
}

void PluginListModel::setSnapshot(const QJsonObject& snapshot)
{
    beginResetModel();
    snapshot_ = snapshot;
    endResetModel();
}

void PluginListModel::setEnabledHandler(std::function<void(const QString&, bool)> handler)
{
    enabledHandler_ = std::move(handler);
}

} // namespace pictura

#include "moc_plugin_models.cpp"
