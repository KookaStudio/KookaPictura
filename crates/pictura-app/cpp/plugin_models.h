#pragma once

#include <QtCore/QAbstractTableModel>
#include <QtCore/QJsonObject>
#include <QtCore/QString>
#include <functional>

namespace pictura {

// The manager table: id, kind, name, category, version, granted capabilities,
// source path and enabled. Rows mirror the bridge snapshot JSON.
class PluginListModel final : public QAbstractTableModel {
    Q_OBJECT

public:
    enum Column {
        IdColumn = 0,
        KindColumn,
        NameColumn,
        CategoryColumn,
        VersionColumn,
        CapabilitiesColumn,
        SourceColumn,
        EnabledColumn,
        ColumnCount
    };

    explicit PluginListModel(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation,
                        int role = Qt::DisplayRole) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    bool setData(const QModelIndex& index, const QVariant& value,
                 int role = Qt::EditRole) override;

    void setSnapshot(const QJsonObject& snapshot);
    void setEnabledHandler(std::function<void(const QString&, bool)> handler);

    QString idAt(int row) const;
    QJsonObject pluginAt(int row) const;
    QString warningAt(int row) const;

private:
    QJsonObject snapshot_;
    std::function<void(const QString&, bool)> enabledHandler_;
};

} // namespace pictura
