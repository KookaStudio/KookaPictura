#pragma once

#include <QtWidgets/QDialog>

class QLabel;
class QTableView;

namespace pictura {

class PluginHost;
class PluginListModel;

class PluginManagerDialog final : public QDialog {
    Q_OBJECT

public:
    explicit PluginManagerDialog(PluginHost& host, QWidget* parent = nullptr);

    PluginListModel* model() const { return model_; }
    QTableView* tableForTest() const { return table_; }
    void refresh();
    void reload();
    void openAboutForSelected();

private:
    PluginHost& host_;
    PluginListModel* model_ = nullptr;
    QTableView* table_ = nullptr;
    QLabel* summary_ = nullptr;
};

} // namespace pictura
