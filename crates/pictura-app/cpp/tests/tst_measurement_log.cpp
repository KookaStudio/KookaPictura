#include <QtTest/QtTest>

#include <QtCore/QFile>
#include <QtCore/QItemSelectionModel>
#include <QtCore/QLocale>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableView>
#include <QtWidgets/QToolButton>
#include <functional>

#include "api/paint_bridge.h"
#include "commands.h"
#include "dialogs.h"
#include "frame.h"
#include "panels/measurement_log_panel.h"
#include "qt_test_support.h"

namespace {

using namespace pictura;

struct Fixture {
    test::ScopedStateHome home;
    test::ScopedDefaultLocale locale{QLocale::c()};
    std::unique_ptr<PicturaMainWindow> window = test::makeMainWindow();
    MeasurementLogPanel* panel = window ? window->findChild<MeasurementLogPanel*>() : nullptr;
    QTableView* table = panel ? panel->findChild<QTableView*>(QStringLiteral("measurementLogTable")) : nullptr;

    PictureView* document(const QString& name = QStringLiteral("Measurement Source")) const
    {
        return window->newDocument(name, 100, 50, QStringLiteral("rgb"), 8,
                                   QStringLiteral("white")) ? window->activeView() : nullptr;
    }

    void show() const
    {
        window->show();
        window->registry()->action(command_ids::WindowPanelsMeasurementLog)->trigger();
        QCoreApplication::processEvents();
    }

    bool record() const
    {
        window->registry()->refresh();
        return window->registry()->dispatch(command_ids::ImageAnalysisRecordMeasurements);
    }

    QString cell(int row, int column) const
    {
        return table->model()->index(row, column).data().toString();
    }

    QToolButton* button(const char* name) const
    {
        return panel->findChild<QToolButton*>(QString::fromLatin1(name));
    }

    void selectColumn(int logical) const
    {
        auto* header = table->horizontalHeader();
        table->scrollTo(table->model()->index(0, logical));
        const int center = header->sectionViewportPosition(logical) + header->sectionSize(logical) / 2;
        QTest::mouseClick(header->viewport(), Qt::LeftButton, Qt::ControlModifier,
                          QPoint(center, header->height() / 2));
    }
};

void closeMeasurementMessage(Fixture& fixture, bool* opened)
{
    QTimer::singleShot(0, [&fixture, opened] {
        auto* box = fixture.panel->findChild<QMessageBox*>(QStringLiteral("measurementPointsRequired"));
        if (box) {
            *opened = true;
            box->reject();
        }
    });
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

class MeasurementLogTest : public QObject {
    Q_OBJECT

private slots:
    void emptyInputDoesNotRecord();
    void calibratedRulerSurvivesDocumentSwitch();
    void countSurvivesClearingMarks();
    void dataPointPresetsDoNotRewriteRows();
    void tableOperationsKeepDocumentHistory();
    void exportProjectsVisibleTable();
    void cancelAndEmptySelectionDoNotExport();
};

void MeasurementLogTest::emptyInputDoesNotRecord()
{
    Fixture fixture;
    QVERIFY(fixture.home.isValid() && fixture.table);
    fixture.show();
    QCOMPARE(fixture.table->model()->rowCount(), 0);
    QVERIFY(!fixture.window->registry()->action(pictura::command_ids::ImageAnalysisRecordMeasurements)->isEnabled());
    QVERIFY(fixture.record());
    QVERIFY(fixture.document());
    QVERIFY(fixture.record());
    fixture.window->setActiveTool(ToolId::Ruler);
    QVERIFY(fixture.record());
    fixture.window->setActiveTool(ToolId::Count);
    QVERIFY(fixture.record());
    QCOMPARE(fixture.table->model()->rowCount(), 0);
}

void MeasurementLogTest::calibratedRulerSurvivesDocumentSwitch()
{
    Fixture fixture;
    QVERIFY(fixture.table);
    auto* view = fixture.document();
    QVERIFY(view);
    fixture.show();
    fixture.window->setActiveTool(ToolId::Ruler);
    QVERIFY(apply_measurement_scale(*view, 50, 1.0, QStringLiteral("µm")));
    set_ruler(*view, 5, 5, 55, 5, false);
    QVERIFY(fixture.record());
    QCOMPARE(fixture.table->model()->rowCount(), 1);
    QCOMPARE(fixture.cell(0, 8), QStringLiteral("1"));
    QCOMPARE(fixture.cell(0, 5), QStringLiteral("µm"));
    QCOMPARE(fixture.cell(0, 6), QStringLiteral("50"));
    QVERIFY(apply_measurement_scale(*view, 10, 2.0, QStringLiteral("mm")));
    QVERIFY(fixture.window->closeActiveDocument(false));
    QVERIFY(fixture.document(QStringLiteral("Other")));
    QCOMPARE(fixture.table->model()->rowCount(), 1);
    QCOMPARE(fixture.cell(0, 8), QStringLiteral("1"));
    QCOMPARE(fixture.cell(0, 5), QStringLiteral("µm"));
    QCOMPARE(fixture.cell(0, 6), QStringLiteral("50"));
}

void MeasurementLogTest::countSurvivesClearingMarks()
{
    Fixture fixture;
    QVERIFY(fixture.table);
    auto* view = fixture.document();
    QVERIFY(view);
    fixture.show();
    fixture.window->setActiveTool(ToolId::Count);
    QVERIFY(count_add_mark(*view, 1, 2) >= 0);
    QVERIFY(count_add_mark(*view, 4, 5) >= 0);
    const int history = view->history_count();
    auto* recordButton = fixture.button("recordMeasurements");
    QVERIFY(recordButton && recordButton->isEnabled());
    recordButton->click();
    QCOMPARE(fixture.table->model()->rowCount(), 1);
    QCOMPARE(fixture.cell(0, 7), QStringLiteral("2"));
    QCOMPARE(view->history_count(), history);
    QVERIFY(count_clear(*view));
    QCOMPARE(count_active_total(*view), 0);
    QCOMPARE(fixture.cell(0, 7), QStringLiteral("2"));
}

void MeasurementLogTest::dataPointPresetsDoNotRewriteRows()
{
    Fixture fixture;
    QVERIFY(fixture.table);
    auto* view = fixture.document();
    QVERIFY(view);
    fixture.show();
    fixture.window->setActiveTool(ToolId::Ruler);
    QVERIFY(apply_measurement_scale(*view, 50, 1.0, QStringLiteral("µm")));
    set_ruler(*view, 1, 1, 51, 1, false);
    QVERIFY(fixture.record());
    const QString document = fixture.cell(0, 1);
    QVERIFY(!document.isEmpty());
    const QString preset = QStringLiteral("Geometry");

    const auto edit = [&](const std::function<void(QDialog*)>& change) {
        QTimer::singleShot(0, [&] {
            auto* dialog = fixture.panel->findChild<QDialog*>(QStringLiteral("measurementDataPoints"));
            if (dialog) {
                change(dialog);
                dialog->accept();
            }
        });
        return fixture.window->registry()->dispatch(command_ids::ImageAnalysisSelectDataPointsCustom);
    };
    QVERIFY(edit([&](QDialog* dialog) {
        dialog->findChild<QCheckBox*>(QStringLiteral("measurementPoint1"))->setChecked(false);
        QTimer::singleShot(0, [&, dialog] {
            if (auto* name = dialog->findChild<QInputDialog*>()) {
                name->setTextValue(preset);
                name->accept();
            }
        });
        dialog->findChild<QPushButton*>(QStringLiteral("measurementSavePreset"))->click();
    }));
    QVERIFY(fixture.panel->presets().contains(preset));
    QVERIFY(edit([&](QDialog* dialog) {
        auto* presets = dialog->findChild<QComboBox*>(QStringLiteral("measurementPointPreset"));
        presets->setCurrentIndex(presets->findText(preset));
        dialog->findChild<QCheckBox*>(QStringLiteral("measurementPoint7"))->setChecked(false);
        dialog->findChild<QPushButton*>(QStringLiteral("measurementUpdatePreset"))->click();
    }));
    MeasurementLogPanel restarted;
    QVERIFY(restarted.presets().contains(preset));
    QVERIFY(!(restarted.presets().value(preset) & (1u << 7)));
    fixture.panel->applyPreset(preset);
    QVERIFY(fixture.record());
    QCOMPARE(fixture.table->model()->rowCount(), 2);
    QCOMPARE(fixture.cell(0, 1), document);
    QVERIFY(fixture.cell(1, 1).isEmpty());
    QCOMPARE(fixture.cell(0, 6), QStringLiteral("50"));
    QCOMPARE(fixture.cell(1, 6), QStringLiteral("50"));

    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString output = directory.filePath(QStringLiteral("points.tsv"));
    fixture.table->selectAll();
    setSaveFileNameProviderForTest([&](QWidget*, const QString&, const QString&, const QStringList&, QString*) {
        return output;
    });
    fixture.button("exportMeasurements")->click();
    setSaveFileNameProviderForTest({});
    const auto lines = readFile(output).split('\n');
    QVERIFY(lines.size() >= 3);
    QCOMPARE(lines[1].split('\t').value(1), document.toUtf8());
    QVERIFY(lines[2].split('\t').value(1).isEmpty());

    fixture.window->setActiveTool(ToolId::Count);
    QVERIFY(count_add_mark(*view, 1, 2) >= 0);
    bool prompted = false;
    closeMeasurementMessage(fixture, &prompted);
    QVERIFY(fixture.record());
    QVERIFY(prompted);
    QCOMPARE(fixture.table->model()->rowCount(), 2);
    QVERIFY(edit([&](QDialog* dialog) {
        auto* presets = dialog->findChild<QComboBox*>(QStringLiteral("measurementPointPreset"));
        presets->setCurrentIndex(presets->findText(preset));
        dialog->findChild<QPushButton*>(QStringLiteral("measurementDeletePreset"))->click();
    }));
    MeasurementLogPanel afterDelete;
    QVERIFY(!afterDelete.presets().contains(preset));
}

void MeasurementLogTest::tableOperationsKeepDocumentHistory()
{
    Fixture fixture;
    QVERIFY(fixture.table);
    auto* view = fixture.document();
    QVERIFY(view);
    fixture.show();
    fixture.window->setActiveTool(ToolId::Ruler);
    for (const int length : {2, 10, 3}) {
        set_ruler(*view, 0, 0, length, 0, false);
        QVERIFY(fixture.record());
    }
    const int history = view->history_count();
    auto* header = fixture.table->horizontalHeader();
    header->moveSection(header->visualIndex(8), 0);
    header->resizeSection(8, 151);
    QCOMPARE(header->visualIndex(8), 0);
    QCOMPARE(header->sectionSize(8), 151);
    fixture.table->sortByColumn(8, Qt::AscendingOrder);
    QCOMPARE(fixture.cell(0, 8), QStringLiteral("2"));
    QCOMPARE(fixture.cell(2, 8), QStringLiteral("10"));
    fixture.table->sortByColumn(8, Qt::DescendingOrder);
    QCOMPARE(fixture.cell(0, 8), QStringLiteral("10"));
    fixture.table->selectionModel()->select(fixture.table->model()->index(0, 8),
        QItemSelectionModel::Select | QItemSelectionModel::Rows);
    fixture.table->selectionModel()->select(fixture.table->model()->index(2, 8),
        QItemSelectionModel::Select | QItemSelectionModel::Rows);
    fixture.button("deleteMeasurements")->click();
    QCOMPARE(fixture.table->model()->rowCount(), 1);
    QCOMPARE(fixture.cell(0, 8), QStringLiteral("3"));
    fixture.selectColumn(8);
    fixture.button("deleteMeasurements")->click();
    QVERIFY(fixture.table->isColumnHidden(8));
    QCOMPARE(fixture.table->model()->rowCount(), 1);
    QCOMPARE(view->history_count(), history);
}

void MeasurementLogTest::exportProjectsVisibleTable()
{
    Fixture fixture;
    QVERIFY(fixture.table);
    auto* view = fixture.document();
    QVERIFY(view);
    fixture.show();
    fixture.window->setActiveTool(ToolId::Move);
    for (const int width : {2, 5, 3}) {
        QVERIFY(view->select_rect(2, 2, width, 2, QStringLiteral("new"), 0.0));
        QVERIFY(fixture.record());
    }
    auto* header = fixture.table->horizontalHeader();
    header->moveSection(header->visualIndex(17), 0);
    header->moveSection(header->visualIndex(10), 1);
    fixture.table->sortByColumn(10, Qt::DescendingOrder);
    fixture.table->selectionModel()->select(fixture.table->model()->index(0, 10),
        QItemSelectionModel::Select | QItemSelectionModel::Rows);
    fixture.table->selectionModel()->select(fixture.table->model()->index(2, 10),
        QItemSelectionModel::Select | QItemSelectionModel::Rows);
    fixture.selectColumn(17);
    fixture.selectColumn(10);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString output = directory.filePath(QStringLiteral("projected.tsv"));
    setSaveFileNameProviderForTest([&](QWidget*, const QString&, const QString&, const QStringList&, QString*) {
        return output;
    });
    fixture.button("exportMeasurements")->click();
    setSaveFileNameProviderForTest({});
    QCOMPARE(readFile(output), QByteArray("Histogram\tArea\nprojected-histograms/0.csv\t10\nprojected-histograms/1.csv\t4\n"));
    QVERIFY(readFile(directory.filePath(QStringLiteral("projected-histograms/0.csv"))).contains("255,10,10,10"));
    QVERIFY(readFile(directory.filePath(QStringLiteral("projected-histograms/1.csv"))).contains("255,4,4,4"));
}

void MeasurementLogTest::cancelAndEmptySelectionDoNotExport()
{
    Fixture fixture;
    QVERIFY(fixture.table);
    auto* view = fixture.document();
    QVERIFY(view);
    fixture.show();
    fixture.window->setActiveTool(ToolId::Ruler);
    set_ruler(*view, 1, 1, 21, 1, false);
    QVERIFY(fixture.record());
    auto* exportButton = fixture.button("exportMeasurements");
    QVERIFY(exportButton && !exportButton->isEnabled());
    int requests = 0;
    setSaveFileNameProviderForTest([&](QWidget*, const QString&, const QString&, const QStringList&, QString*) {
        ++requests;
        return QString();
    });
    exportButton->click();
    fixture.table->selectRow(0);
    exportButton->click();
    setSaveFileNameProviderForTest({});
    QCOMPARE(requests, 1);
    QCOMPARE(fixture.table->model()->rowCount(), 1);
}

PICTURA_QT_TEST_MAIN(MeasurementLogTest)
#include "tst_measurement_log.moc"
