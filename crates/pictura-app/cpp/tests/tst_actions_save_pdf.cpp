// Actions panel checks for the compiled-in Save as Photoshop PDF default action.

#include <QtTest/QtTest>

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonObject>
#include <QtCore/QStringList>
#include <QtCore/QTemporaryDir>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMessageBox>

#include "api/document_api.h"
#include "api/engine_bridge.h"
#include "dialogs.h"
#include "frame.h"
#include "panels/actions_panel.h"
#include "panels/actions_tree_model.h"
#include "pdf_save_dialog.h"
#include "session.h"

#include "qt_test_support.h"

namespace {

QStringList paramNamesForStep(pictura::ActionsTreeModel* model, const QModelIndex& stepIndex)
{
    QStringList names;
    const QModelIndex firstColumn = stepIndex.siblingAtColumn(0);
    for (int row = 0; row < model->rowCount(firstColumn); ++row) {
        names << model->index(row, 2, firstColumn).data(Qt::DisplayRole).toString();
    }
    return names;
}

QStringList defaultActionNames(pictura::ActionsPanel* panel)
{
    QStringList actions;
    bool inDefaultSet = false;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindSet()) {
            inDefaultSet = row.name == QStringLiteral("Default Actions");
            continue;
        }
        if (inDefaultSet && row.kind == pictura::actionKindAction()) {
            actions << row.name;
        }
    }
    return actions;
}

} // namespace

class ActionsSavePdfTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void saveAsPhotoshopPdfDefaultActionExists();
    void oldPalettePicksUpSaveAsPhotoshopPdf();
    void saveAsPhotoshopPdfOpensSaveDialogAndSaves();
    void saveAsPhotoshopPdfCancelStopsPlayback();

private:
    void playAction(const QString& actionId);
    QString saveAsPhotoshopPdfActionId() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void ActionsSavePdfTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->actionsPanel() != nullptr);
    window_->actionsPanel()->refresh();
}

void ActionsSavePdfTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
        window_->setPdfDialogDriverForTest({});
    }
    pictura::setSaveFileNameProviderForTest({});
    if (window_->actionsPanel()) {
        window_->actionsPanel()->cancelPlaybackForTest();
    }
}

QString ActionsSavePdfTest::saveAsPhotoshopPdfActionId() const
{
    return window_->actionsPanel()->actionIdFor(QStringLiteral("Default Actions"),
                                                QStringLiteral("Save as Photoshop PDF"));
}

void ActionsSavePdfTest::playAction(const QString& actionId)
{
    QVERIFY(!actionId.isEmpty());
    QVERIFY2(window_->actionsPanel()->playActionForTest(actionId),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));
    int guard = 0;
    while (window_->actionsPanel()->isPlaying() && guard++ < 100) {
        window_->actionsPanel()->advancePlaybackForTest();
    }
    QVERIFY2(!window_->actionsPanel()->isPlaying(), "playback should finish");
}

void ActionsSavePdfTest::saveAsPhotoshopPdfDefaultActionExists()
{
    pictura::ActionsPanel* panel = window_->actionsPanel();
    panel->refresh();
    const QString actionId = saveAsPhotoshopPdfActionId();
    QVERIFY2(!actionId.isEmpty(),
             "the Default Actions set ships Save as Photoshop PDF");

    const QStringList actions = defaultActionNames(panel);
    QCOMPARE(actions.value(8), QStringLiteral("Quadrant Colors"));
    QCOMPARE(actions.value(9), QStringLiteral("Save as Photoshop PDF"));
    QCOMPARE(actions.value(10), QStringLiteral("Gradient Map"));
    QCOMPARE(actions.value(11), QStringLiteral("Duplicate Layer"));

    pictura::ActionsTreeModel* model = panel->modelForTest();
    const QModelIndex actionIndex = model->indexForId(actionId);
    QVERIFY(actionIndex.isValid());
    QCOMPARE(model->rowCount(actionIndex), 1);
    QCOMPARE(model->index(0, 2, actionIndex).data(Qt::DisplayRole).toString(),
             QStringLiteral("Save"));

    const auto stepIndex = model->index(0, 0, actionIndex);
    QCOMPARE(paramNamesForStep(model, stepIndex),
             (QStringList{
                 QStringLiteral("As: Photoshop PDF"),
                 QStringLiteral("Preset: “High Quality Print”"),
                 QStringLiteral("Description: “Use these settings to create PDF documents for "
                                "quality printing.”"),
                 QStringLiteral("Downsample Size: 300 per inch"),
                 QStringLiteral("Downsample Threshold: 450 per inch"),
                 QStringLiteral("Compression Type: 7"),
                 QStringLiteral("Registry Name: “”"),
                 QStringLiteral("With Lower Case")}));

    QString commandId;
    bool modal = false;
    int dialogOptions = 0;
    QJsonObject params;
    for (const pictura::ActionNodeRow& row : panel->engineForTest()->snapshot()) {
        if (row.kind == pictura::actionKindStep() && row.parentId == actionId) {
            commandId = row.commandId;
            modal = row.modal;
            dialogOptions = row.dialogOptions;
            params = row.params;
        }
    }
    QCOMPARE(commandId, QStringLiteral("file.saveAs"));
    QVERIFY(modal);
    QCOMPARE(dialogOptions, 1);
    QCOMPARE(params.value(QStringLiteral("as")).toString(), QStringLiteral("Photoshop PDF"));
    QCOMPARE(params.value(QStringLiteral("preset")).toString(),
             QStringLiteral("High Quality Print"));
    QCOMPARE(params.value(QStringLiteral("description")).toString(),
             QStringLiteral("Use these settings to create PDF documents for quality printing."));
    QCOMPARE(params.value(QStringLiteral("downsamplePpi")).toInt(), 300);
    QCOMPARE(params.value(QStringLiteral("downsampleAbovePpi")).toInt(), 450);
    QCOMPARE(params.value(QStringLiteral("compression")).toInt(), 7);
    QVERIFY(params.value(QStringLiteral("registryName")).isString());
    QVERIFY(params.value(QStringLiteral("registryName")).toString().isEmpty());
    QCOMPARE(params.value(QStringLiteral("lowerCase")).toBool(), true);
    QVERIFY(!params.contains(QStringLiteral("in")));
}

void ActionsSavePdfTest::oldPalettePicksUpSaveAsPhotoshopPdf()
{
    pictura::test::ScopedStateHome isolated;
    QVERIFY(isolated.isValid());
    const QString palettePath = QFileInfo(pictura::sessionFilePath()).absolutePath()
                                + QStringLiteral("/Actions Palette.psp");
    QVERIFY(QDir().mkpath(QFileInfo(palettePath).absolutePath()));
    {
        pictura::ActionsEngine engine;
        engine.reset_actions(false);
        QVERIFY(engine.delete_action(0, 9));
        QVERIFY(engine.save_palette(palettePath));
    }
    pictura::SessionState state;
    state.actionsDefaultRevision = 11;
    QVERIFY(pictura::saveSession(state));

    {
        auto window = pictura::test::makeMainWindow();
        QVERIFY(window != nullptr);
        pictura::ActionsPanel* panel = window->actionsPanel();
        QVERIFY(panel != nullptr);
        QVERIFY2(!panel->actionIdFor(QStringLiteral("Default Actions"),
                                     QStringLiteral("Save as Photoshop PDF"))
                     .isEmpty(),
                 "an older persisted palette gains Save as Photoshop PDF");
        const QStringList actions = defaultActionNames(panel);
        QCOMPARE(actions.value(8), QStringLiteral("Quadrant Colors"));
        QCOMPARE(actions.value(9), QStringLiteral("Save as Photoshop PDF"));
        QCOMPARE(actions.value(10), QStringLiteral("Gradient Map"));
        QCOMPARE(actions.value(11), QStringLiteral("Duplicate Layer"));
        panel->persistNowForTest();
        QCOMPARE(pictura::loadSession().actionsDefaultRevision, 13);
    }

    auto reopened = pictura::test::makeMainWindow();
    QVERIFY(reopened != nullptr);
    QVERIFY2(!reopened->actionsPanel()
                 ->actionIdFor(QStringLiteral("Default Actions"),
                               QStringLiteral("Save as Photoshop PDF"))
                 .isEmpty(),
             "the persisted palette keeps Save as Photoshop PDF");
}

void ActionsSavePdfTest::saveAsPhotoshopPdfOpensSaveDialogAndSaves()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QVERIFY(window_->newDocument(QStringLiteral("SavePdfAction"), 32, 32,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    const QString target = dir.filePath(QStringLiteral("flower3"));
    const QString pdfFilter = QStringLiteral("Photoshop PDF (*.PDF *.PDP)");
    bool pickerCalled = false;
    QStringList offeredFilters;
    QString offeredSelected;
    pictura::setSaveFileNameProviderForTest(
        [&](QWidget*, const QString&, const QString&, const QStringList& filters,
            QString* selected) {
            pickerCalled = true;
            offeredFilters = filters;
            if (selected) {
                offeredSelected = *selected;
                *selected = pdfFilter;
            }
            return target;
        });
    bool pdfDialogCalled = false;
    QString seededPreset;
    QString seededDescription;
    QString seededDownsample;
    QString seededThreshold;
    QString seededCompression;
    QString seededRegistry;
    window_->setPdfDialogDriverForTest([&](QDialog& dialog) {
        if (auto* box = qobject_cast<QMessageBox*>(&dialog)) {
            Q_UNUSED(box);
            return true;
        }
        auto* pdf = qobject_cast<pictura::PdfSaveDialog*>(&dialog);
        if (!pdf) {
            return false;
        }
        pdfDialogCalled = true;
        const QString options = pdf->options();
        seededPreset = pdf->presetLabel();
        seededDescription =
            pictura::pdf_option(options, QStringLiteral("description"));
        seededDownsample =
            pictura::pdf_option(options, QStringLiteral("downsamplePpi"));
        seededThreshold =
            pictura::pdf_option(options, QStringLiteral("downsampleAbovePpi"));
        seededCompression =
            pictura::pdf_option(options, QStringLiteral("compression"));
        seededRegistry =
            pictura::pdf_option(options, QStringLiteral("registryName"));
        return true;
    });

    playAction(saveAsPhotoshopPdfActionId());
    QVERIFY2(window_->actionsPanel()->lastErrorForTest().isEmpty(),
             qPrintable(window_->actionsPanel()->lastErrorForTest()));
    QVERIFY(pickerCalled);
    QVERIFY(offeredFilters.contains(pdfFilter));
    QCOMPARE(offeredSelected, pdfFilter);
    QVERIFY(pdfDialogCalled);
    QCOMPARE(seededPreset, QStringLiteral("[High Quality Print]"));
    QCOMPARE(seededDescription,
             QStringLiteral("Use these settings to create PDF documents for quality printing."));
    QCOMPARE(seededDownsample, QStringLiteral("300"));
    QCOMPARE(seededThreshold, QStringLiteral("450"));
    QCOMPARE(seededCompression, QStringLiteral("2"));
    QVERIFY(seededRegistry.isEmpty());

    const QString written = target + QStringLiteral(".pdf");
    QVERIFY2(QFileInfo::exists(written), "the chosen path gains the PDF suffix");
    QFile file(written);
    QVERIFY(file.open(QIODevice::ReadOnly));
    QVERIFY(file.read(5).startsWith(QByteArrayLiteral("%PDF-")));
    QCOMPARE(pictura::document_api::filePath(*window_->activeView()), written);
}

void ActionsSavePdfTest::saveAsPhotoshopPdfCancelStopsPlayback()
{
    QVERIFY(window_->newDocument(QStringLiteral("SavePdfCancel"), 32, 32,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    bool pickerCalled = false;
    bool pdfDialogCalled = false;
    pictura::setSaveFileNameProviderForTest(
        [&](QWidget*, const QString&, const QString&, const QStringList&, QString*) {
            pickerCalled = true;
            return QString();
        });
    window_->setPdfDialogDriverForTest([&](QDialog&) {
        pdfDialogCalled = true;
        return true;
    });

    playAction(saveAsPhotoshopPdfActionId());
    QVERIFY(pickerCalled);
    QVERIFY2(!pdfDialogCalled, "cancelling the save dialog does not open the PDF dialog");
    QVERIFY2(!window_->actionsPanel()->lastErrorForTest().isEmpty(),
             "cancelling the save dialog stops playback");
}

PICTURA_QT_TEST_MAIN(ActionsSavePdfTest)
#include "tst_actions_save_pdf.moc"
