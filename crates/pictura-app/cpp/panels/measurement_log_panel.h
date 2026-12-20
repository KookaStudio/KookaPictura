#pragma once

#include <QtCore/QList>
#include <QtCore/QPoint>
#include <QtCore/QSet>
#include <QtWidgets/QWidget>
#include <cstdint>

#include "measurement_data_points.h"

class QAction;
class QEvent;
class QMenu;
class QSortFilterProxyModel;
class QTableView;
class QToolButton;

namespace pictura {

class MeasurementLogModel;
class PictureView;

class MeasurementLogPanel : public QWidget {
    Q_OBJECT
public:
    explicit MeasurementLogPanel(QWidget* parent = nullptr);

    void setRecordAction(QAction* action);
    bool record(const PictureView& view, uint8_t source, const QString& document);
    void editDataPoints();
    const QMap<QString, uint32_t>& presets() const { return points_.presets; }
    void applyPreset(const QString& name);
    QString activePreset() const { return points_.presetName; }
    void insertPanelActions(QMenu* menu, QAction* before);
    bool autoDisplay() const;
    void setAutoDisplay(bool enabled);

signals:
    void autoDisplayChanged();

protected:
    bool eventFilter(QObject* object, QEvent* event) override;

private:
    void updateActions();
    void selectColumn(int logical, Qt::KeyboardModifiers modifiers);
    void clearColumnSelection();
    void deselectAll();
    void showHeaderMenu(const QPoint& pos);
    void showTableMenu(const QPoint& pos);
    QList<uint32_t> selectedRows() const;
    QList<uint8_t> exportColumns() const;
    void deleteSelection();
    void exportSelection();

    MeasurementPointSettings points_;
    MeasurementLogModel* model_;
    QSortFilterProxyModel* sort_;
    QTableView* table_;
    QToolButton* record_;
    QAction* selectAll_;
    QAction* deselectAll_;
    QAction* export_;
    QAction* remove_;
    QAction* autoDisplay_;
    QSet<int> selectedColumns_;
    int columnAnchor_ = -1;
};

} // namespace pictura
