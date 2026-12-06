#include "measurement_log_panel.h"

#include "api/paint_bridge.h"
#include "busy_job.h"
#include "dialogs.h"

#include <QtCore/QAbstractTableModel>
#include <QtCore/QDateTime>
#include <QtCore/QFileInfo>
#include <QtCore/QItemSelectionModel>
#include <QtCore/QLocale>
#include <QtCore/QSortFilterProxyModel>
#include <QtCore/QVariant>
#include <QtGui/QAction>
#include <QtGui/QFont>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableView>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>
#include <algorithm>
#include <cmath>

namespace pictura {
namespace {

constexpr int kNumberRole = Qt::UserRole + 1;

class NumericMeasurementSort : public QSortFilterProxyModel {
public:
    using QSortFilterProxyModel::QSortFilterProxyModel;

protected:
    bool lessThan(const QModelIndex& left, const QModelIndex& right) const override
    {
        const QVariant a = sourceModel()->data(left, kNumberRole);
        const QVariant b = sourceModel()->data(right, kNumberRole);
        if (a.isValid() && b.isValid()) {
            return a.toDouble() < b.toDouble();
        }
        if (a.isValid() != b.isValid()) {
            return !a.isValid();
        }
        return QSortFilterProxyModel::lessThan(left, right);
    }
};

} // namespace

class MeasurementLogModel : public QAbstractTableModel {
public:
    explicit MeasurementLogModel(QObject* parent)
        : QAbstractTableModel(parent), log_(new_measurement_log()) {}

    int rowCount(const QModelIndex& parent = {}) const override
    {
        return parent.isValid() ? 0 : int(measurement_log_size(*log_));
    }

    int columnCount(const QModelIndex& parent = {}) const override
    {
        return parent.isValid() ? 0 : kMeasurementColumns;
    }

    QVariant data(const QModelIndex& index, int role) const override
    {
        if (!index.isValid()) {
            return {};
        }
        if (role == Qt::DisplayRole || role == kNumberRole) {
            const double n = measurement_log_number(*log_, index.row(), index.column());
            if (role == kNumberRole) {
                return std::isfinite(n) ? QVariant(n) : QVariant();
            }
            // Gray Value contains all four statistics; the numeric sort key is its mean.
            if (std::isfinite(n) && index.column() != 15) {
                return QLocale().toString(n, 'g', 12);
            }
            return measurement_log_text(*log_, index.row(), index.column());
        }
        return {};
    }

    QVariant headerData(int section, Qt::Orientation orientation, int role) const override
    {
        if (orientation == Qt::Horizontal) {
            if (role == Qt::DisplayRole) {
                return measurementColumnName(section);
            }
            if (role == Qt::ToolTipRole && section == 15) {
                return MeasurementLogPanel::tr("Mean / median / minimum / maximum");
            }
            if (role == Qt::FontRole && selected_.contains(section)) {
                QFont font;
                font.setBold(true);
                return font;
            }
        }
        return QAbstractTableModel::headerData(section, orientation, role);
    }

    int record(const PictureView& view, uint8_t source, uint32_t points, const QString& document)
    {
        beginResetModel();
        const int result = measurement_log_record(*log_, view, source, points, document,
                                                  QDateTime::currentDateTime().toString(Qt::ISODateWithMs));
        endResetModel();
        return result;
    }

    void remove(const QList<uint32_t>& rows)
    {
        if (!rows.isEmpty()) {
            beginResetModel();
            measurement_log_delete(*log_, {rows.constData(), size_t(rows.size())});
            endResetModel();
        }
    }

    void setSelectedColumns(const QSet<int>& columns)
    {
        selected_ = columns;
        emit headerDataChanged(Qt::Horizontal, 0, kMeasurementColumns - 1);
    }

    bool exportRows(QWidget* parent, const QString& path, const QList<uint32_t>& rows,
                    const QList<uint8_t>& columns, QString* error)
    {
        return runBusyJob(parent, MeasurementLogPanel::tr("Export Measurements"),
                          MeasurementLogPanel::tr("Exporting measurements…"),
                          [&] {
                              return measurement_log_export_start(*log_, path,
                                  {rows.constData(), size_t(rows.size())},
                                  {columns.constData(), size_t(columns.size())});
                          },
                          [&] { return measurement_log_export_running(*log_); },
                          [&] {
                              *error = measurement_log_export_finish(*log_);
                              return error->isEmpty();
                          });
    }

private:
    ::rust::Box<MeasurementLog> log_;
    QSet<int> selected_;
};

MeasurementLogPanel::MeasurementLogPanel(QWidget* parent)
    : QWidget(parent), points_(MeasurementPointSettings::load()),
      model_(new MeasurementLogModel(this)), sort_(new NumericMeasurementSort(this)),
      table_(new QTableView(this)), record_(new QToolButton(this)),
      remove_(new QToolButton(this)), export_(new QToolButton(this))
{
    setObjectName(QStringLiteral("measurementLogPanel"));
    record_->setObjectName(QStringLiteral("recordMeasurements"));
    record_->setToolButtonStyle(Qt::ToolButtonTextOnly);
    remove_->setObjectName(QStringLiteral("deleteMeasurements"));
    remove_->setText(tr("Delete"));
    export_->setObjectName(QStringLiteral("exportMeasurements"));
    export_->setText(tr("Export…"));
    auto* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    auto* toolbar = new QHBoxLayout;
    toolbar->addWidget(record_);
    toolbar->addWidget(remove_);
    toolbar->addWidget(export_);
    toolbar->addStretch();
    layout->addLayout(toolbar);
    layout->addWidget(table_);

    sort_->setSourceModel(model_);
    table_->setObjectName(QStringLiteral("measurementLogTable"));
    table_->setModel(sort_);
    table_->setSelectionMode(QAbstractItemView::ExtendedSelection);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table_->setAlternatingRowColors(true);
    table_->setSortingEnabled(true);
    table_->sortByColumn(-1, Qt::AscendingOrder);
    auto* header = table_->horizontalHeader();
    header->setSectionsMovable(true);
    header->viewport()->installEventFilter(this);
    header->setContextMenuPolicy(Qt::CustomContextMenu);
    table_->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(header, &QHeaderView::customContextMenuRequested, this,
            &MeasurementLogPanel::showHeaderMenu);
    connect(table_, &QTableView::customContextMenuRequested, this,
            &MeasurementLogPanel::showTableMenu);
    connect(table_->selectionModel(), &QItemSelectionModel::selectionChanged, this,
            &MeasurementLogPanel::updateActions);
    connect(remove_, &QToolButton::clicked, this, &MeasurementLogPanel::deleteSelection);
    connect(export_, &QToolButton::clicked, this, &MeasurementLogPanel::exportSelection);
    updateActions();
}

void MeasurementLogPanel::setRecordAction(QAction* action)
{
    record_->setDefaultAction(action);
}

void MeasurementLogPanel::record(const PictureView& view, uint8_t source, const QString& document)
{
    if (!measurement_log_ready(view, source)) {
        return;
    }
    switch (model_->record(view, source, points_.enabled, document)) {
    case -1: {
        QMessageBox message(QMessageBox::Information, tr("Record Measurements"),
                            tr("Choose at least one data point for the active measurement tool."),
                            QMessageBox::Cancel, this);
        message.setObjectName(QStringLiteral("measurementPointsRequired"));
        auto* choose = message.addButton(tr("Select Data Points…"), QMessageBox::AcceptRole);
        message.exec();
        if (message.clickedButton() == choose) {
            editDataPoints();
        }
        break;
    }
    case -2:
        QMessageBox::warning(this, tr("Record Measurements"),
                             tr("This selection has too many separate regions to record."));
        break;
    case -3:
        QMessageBox::warning(this, tr("Record Measurements"),
                             tr("This selection is too complex to measure within the working memory limit."));
        break;
    default:
        break;
    }
    updateActions();
}

void MeasurementLogPanel::editDataPoints()
{
    if (points_.edit(this) && !points_.save()) {
        QMessageBox::warning(this, tr("Select Data Points"), tr("Could not save the data-point settings."));
    }
}

void MeasurementLogPanel::applyPreset(const QString& name)
{
    const auto preset = points_.presets.constFind(name);
    if (preset != points_.presets.constEnd()) {
        points_.enabled = preset.value();
        if (!points_.save()) {
            QMessageBox::warning(this, tr("Select Data Points"), tr("Could not save the data-point settings."));
        }
    }
}

void MeasurementLogPanel::updatePanelMenu(QMenu* menu)
{
    menu->addAction(tr("Select All"), table_, &QTableView::selectAll)->setEnabled(sort_->rowCount() > 0);
    menu->addAction(tr("Select None"), this, [this] {
        table_->clearSelection();
        clearColumnSelection();
    })->setEnabled(table_->selectionModel()->hasSelection() || !selectedColumns_.isEmpty());
    menu->addSeparator();
    menu->addAction(tr("Delete"), this, &MeasurementLogPanel::deleteSelection)->setEnabled(remove_->isEnabled());
    menu->addAction(tr("Export…"), this, &MeasurementLogPanel::exportSelection)->setEnabled(export_->isEnabled());
}

void MeasurementLogPanel::showTableMenu(const QPoint& pos)
{
    QMenu menu(this);
    updatePanelMenu(&menu);
    menu.exec(table_->viewport()->mapToGlobal(pos));
}

void MeasurementLogPanel::showHeaderMenu(const QPoint& pos)
{
    auto* header = table_->horizontalHeader();
    const int column = header->logicalIndexAt(pos);
    if (column < 0) {
        return;
    }
    QMenu menu(this);
    menu.addAction(tr("Select Column"), this, [this, column] { selectColumn(column, {}); });
    menu.addAction(tr("Sort Ascending"), this, [this, column] {
        table_->sortByColumn(column, Qt::AscendingOrder);
    });
    menu.addAction(tr("Sort Descending"), this, [this, column] {
        table_->sortByColumn(column, Qt::DescendingOrder);
    });
    menu.addSeparator();
    menu.addAction(tr("Delete Column"), this, [this, column] {
        if (!selectedColumns_.contains(column)) {
            selectColumn(column, {});
        }
        deleteSelection();
    });
    menu.addAction(tr("Export…"), this, &MeasurementLogPanel::exportSelection)->setEnabled(export_->isEnabled());
    menu.exec(header->viewport()->mapToGlobal(pos));
}

bool MeasurementLogPanel::eventFilter(QObject* object, QEvent* event)
{
    if (object == table_->horizontalHeader()->viewport()
        && (event->type() == QEvent::MouseButtonPress || event->type() == QEvent::MouseButtonRelease)) {
        auto* mouse = static_cast<QMouseEvent*>(event);
        const auto modifiers = mouse->modifiers() & (Qt::ShiftModifier | Qt::ControlModifier);
        if (mouse->button() == Qt::LeftButton && modifiers != Qt::NoModifier) {
            if (event->type() == QEvent::MouseButtonPress) {
                const int column = table_->horizontalHeader()->logicalIndexAt(mouse->position().toPoint());
                if (column >= 0) {
                    selectColumn(column, modifiers);
                }
            }
            return true;
        }
    }
    return QWidget::eventFilter(object, event);
}

void MeasurementLogPanel::selectColumn(int logical, Qt::KeyboardModifiers modifiers)
{
    auto* header = table_->horizontalHeader();
    if (modifiers.testFlag(Qt::ShiftModifier) && columnAnchor_ >= 0) {
        const int a = header->visualIndex(columnAnchor_);
        const int b = header->visualIndex(logical);
        selectedColumns_.clear();
        for (int visual = qMin(a, b); visual <= qMax(a, b); ++visual) {
            const int column = header->logicalIndex(visual);
            if (!table_->isColumnHidden(column)) {
                selectedColumns_.insert(column);
            }
        }
    } else if (modifiers.testFlag(Qt::ControlModifier)) {
        if (!selectedColumns_.remove(logical)) {
            selectedColumns_.insert(logical);
        }
        columnAnchor_ = logical;
    } else {
        selectedColumns_ = {logical};
        columnAnchor_ = logical;
    }
    model_->setSelectedColumns(selectedColumns_);
    updateActions();
}

void MeasurementLogPanel::clearColumnSelection()
{
    selectedColumns_.clear();
    columnAnchor_ = -1;
    model_->setSelectedColumns(selectedColumns_);
    updateActions();
}

QList<uint32_t> MeasurementLogPanel::selectedRows() const
{
    // selectedIndexes also works when column zero is hidden by the user.
    QSet<int> visualRows;
    for (const QModelIndex& cell : table_->selectionModel()->selectedIndexes()) {
        visualRows.insert(cell.row());
    }
    auto visual = visualRows.values();
    std::sort(visual.begin(), visual.end());
    QList<uint32_t> rows;
    rows.reserve(visual.size());
    for (const int row : visual) {
        const QModelIndex source = sort_->mapToSource(sort_->index(row, 0));
        rows.append(uint32_t(source.row()));
    }
    return rows;
}

QList<uint8_t> MeasurementLogPanel::exportColumns() const
{
    const QHeaderView* header = table_->horizontalHeader();
    QList<uint8_t> columns;
    for (int index = 0; index < header->count(); ++index) {
        const int column = header->logicalIndex(index);
        if (!table_->isColumnHidden(column)
            && (selectedColumns_.isEmpty() || selectedColumns_.contains(column))) {
            columns.append(uint8_t(column));
        }
    }
    return columns;
}

void MeasurementLogPanel::updateActions()
{
    const bool rows = table_->selectionModel()->hasSelection();
    remove_->setEnabled(rows || !selectedColumns_.isEmpty());
    export_->setEnabled(rows && !exportColumns().isEmpty());
}

void MeasurementLogPanel::deleteSelection()
{
    if (!selectedColumns_.isEmpty()) {
        for (const int column : selectedColumns_) {
            table_->hideColumn(column);
        }
        clearColumnSelection();
    } else {
        model_->remove(selectedRows());
    }
    updateActions();
}

void MeasurementLogPanel::exportSelection()
{
    const auto rows = selectedRows();
    const auto columns = exportColumns();
    if (rows.isEmpty() || columns.isEmpty()) {
        return;
    }
    QString path = getSaveFileName(this, tr("Export Measurements"), QStringLiteral("measurements.tsv"),
                                   {tr("Tab-delimited text (*.tsv)")}, nullptr, false);
    if (path.isEmpty()) {
        return;
    }
    if (QFileInfo(path).suffix().isEmpty()) {
        path += QStringLiteral(".tsv");
    }
    QString error;
    if (!model_->exportRows(this, path, rows, columns, &error)) {
        QMessageBox::warning(this, tr("Export Measurements"),
                             error.isEmpty() ? tr("Could not start the measurement export.") : error);
    }
}

} // namespace pictura

#include "moc_measurement_log_panel.cpp"
