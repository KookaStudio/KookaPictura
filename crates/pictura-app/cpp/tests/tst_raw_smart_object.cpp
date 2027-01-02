// Raw files as Smart Objects (#1466, `document/raw-smart-object`): Shift on the
// raw dialog's OK, reopening the dialog from the layer, and exporting the raw
// file. The suite shares one frame, never shown, and points XDG_DATA_HOME at a
// temporary folder; cleanup() closes its documents and clears the dialog driver.

#include <QtTest/QtTest>

#include "acr/acr_controls.h"
#include "acr/acr_settings.h"
#include "command_ids.h"
#include "commands.h"
#include "frame.h"
#include "panels/layer_row_delegate.h"
#include "panels/layers_panel.h"
#include "panels/layers_panel_test_access.h"
#include "pictura_raw_dialog.h"

#include "api/document_bridge.h"
#include "api/layers_bridge.h"

#include <QtCore/QDir>
#include <QtCore/QDirIterator>
#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtGui/QAction>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QTreeView>

#include "qt_test_support.h"
#include "raw_fixture.h"

using namespace pictura;

namespace {

QPushButton* okButton(QDialog& dialog)
{
    auto* box = dialog.findChild<QDialogButtonBox*>();
    return box ? box->button(QDialogButtonBox::Ok) : nullptr;
}

AcrSlider* exposureOf(QDialog& dialog)
{
    return dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Exposure));
}

void setExposure(QDialog& dialog, double value)
{
    AcrSlider* slider = exposureOf(dialog);
    QVERIFY(slider);
    slider->setValue(value);
    emit slider->valueChanged();
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

} // namespace

class RawSmartObjectTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();

    void shiftOkOpensSmartObject();
    void shiftRenamesOk();
    void doubleClickReopensStoredSettings();
    void reeditIsOneUndoStep();
    void reeditCancelChangesNothing();
    void filterMenuEditsRaw();
    void exportWritesRawFile();
    void rawFilterRowHasNoBlending();
    void removingRawFilterRunsAsJob();
    void resetTransformIsOffered();

private:
    // Open `bytes` as `name` at Exposure +1 with Shift on OK.
    PictureView* openObject(const QString& name, const QByteArray& bytes);
    // What a reopened dialog showed, then `accept` with `exposure` set.
    struct Reopened {
        int dialogs = 0;
        double exposure = -99.0;
        bool absolute = false;
        bool saveButtons = true;
    };
    void reopenDriver(Reopened* seen, bool accept, double exposure);
    QStringList filesWritten() const;

    test::ScopedStateHome stateHome_;
    QTemporaryDir dataHome_;
    QTemporaryDir files_;
    bool hadDataHome_ = false;
    QByteArray priorDataHome_;
    std::unique_ptr<PicturaMainWindow> window_;
    const QString layer_ = QStringLiteral("0");
};

void RawSmartObjectTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(dataHome_.isValid());
    QVERIFY(files_.isValid());
    hadDataHome_ = qEnvironmentVariableIsSet("XDG_DATA_HOME");
    priorDataHome_ = qgetenv("XDG_DATA_HOME");
    qputenv("XDG_DATA_HOME", dataHome_.path().toUtf8());
    window_ = test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void RawSmartObjectTest::init()
{
    QVERIFY(window_ != nullptr);
    QCOMPARE(window_->documentCount(), 0);
}

void RawSmartObjectTest::cleanup()
{
    if (!window_) {
        return;
    }
    window_->cancelAllOpens();
    while (window_->documentCount() > 0) {
        window_->closeDocument(0, false);
    }
    window_->setImportDialogDriverForTest({});
    window_->statusBar()->clearMessage();
    for (const QString& root : {dataHome_.path(), files_.path()}) {
        for (const QFileInfo& entry :
             QDir(root).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot)) {
            entry.isDir() ? QDir(entry.filePath()).removeRecursively()
                          : QFile::remove(entry.filePath());
        }
    }
}

void RawSmartObjectTest::cleanupTestCase()
{
    window_.reset();
    if (hadDataHome_) {
        qputenv("XDG_DATA_HOME", priorDataHome_);
    } else {
        qunsetenv("XDG_DATA_HOME");
    }
}

PictureView* RawSmartObjectTest::openObject(const QString& name, const QByteArray& bytes)
{
    const QString path = files_.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) {
        return nullptr;
    }
    file.close();
    window_->setImportDialogDriverForTest([](QDialog& dialog) {
        QPushButton* ok = okButton(dialog);
        if (!qobject_cast<PicturaRawDialog*>(&dialog) || !ok) {
            return false;
        }
        setExposure(dialog, 1.0);
        QTest::mouseClick(ok, Qt::LeftButton, Qt::ShiftModifier);
        return dialog.result() == QDialog::Accepted;
    });
    const auto outcome = window_->openDocumentAtPathOutcome(path, true);
    window_->setImportDialogDriverForTest({});
    return outcome == PicturaMainWindow::OpenOutcome::Opened ? window_->activeView() : nullptr;
}

void RawSmartObjectTest::reopenDriver(Reopened* seen, bool accept, double exposure)
{
    window_->setImportDialogDriverForTest([=](QDialog& dialog) {
        ++seen->dialogs;
        AcrSlider* slider = exposureOf(dialog);
        auto* temperature = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Temp));
        if (!slider || !temperature) {
            return false;
        }
        seen->exposure = slider->value();
        seen->absolute = temperature->maximum() > 1000.0;
        seen->saveButtons = dialog.findChild<QPushButton*>(QStringLiteral("rawDoneButton"));
        setExposure(dialog, exposure);
        return accept;
    });
}

QStringList RawSmartObjectTest::filesWritten() const
{
    QStringList out;
    for (const QString& root : {dataHome_.path(), files_.path()}) {
        QDirIterator it(root, {QStringLiteral("*.xmp")}, QDir::Files, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            out.append(it.next());
        }
    }
    return out;
}

// raw_so_shift_ok
void RawSmartObjectTest::shiftOkOpensSmartObject()
{
    const QByteArray bytes = test::rawOrf(16, 12);
    PictureView* view = openObject(QStringLiteral("shot.orf"), bytes);
    QVERIFY(view);
    QCOMPARE(view->document_depth_bits(), 8);
    QCOMPARE(view->document_mode(), QStringLiteral("rgb"));
    QCOMPARE(view->document_width(), 16);
    QCOMPARE(view->document_height(), 12);
    QCOMPARE(view->layer_count(), 1);
    QCOMPARE(view->history_count(), 1);
    QCOMPARE(layer_smart_filter_count(*view, layer_), 1);
    QCOMPARE(raw_smart_object_suffix(*view, layer_), QStringLiteral("orf"));

    // Without Shift the same dialog opens the plain 16-bit document.
    window_->setImportDialogDriverForTest([](QDialog& dialog) {
        QTest::mouseClick(okButton(dialog), Qt::LeftButton);
        return dialog.result() == QDialog::Accepted;
    });
    QCOMPARE(window_->openDocumentAtPathOutcome(files_.filePath(QStringLiteral("shot.orf")), true),
             PicturaMainWindow::OpenOutcome::Opened);
    QCOMPARE(window_->activeView()->document_depth_bits(), 16);
    QVERIFY(raw_smart_object_suffix(*window_->activeView(), layer_).isEmpty());
}

// raw_so_button_label
void RawSmartObjectTest::shiftRenamesOk()
{
    const AcrAsShot asShot{5000, 0};
    PicturaRawDialog open(nullptr, asShot, {});
    QPushButton* ok = okButton(open);
    QVERIFY(ok);
    const QString plain = ok->text();
    QCOMPARE(plain, QStringLiteral("Open Image"));
    QTest::keyPress(&open, Qt::Key_Shift);
    QCOMPARE(ok->text(), QStringLiteral("Open Object"));
    QTest::keyRelease(&open, Qt::Key_Shift);
    QCOMPARE(ok->text(), plain);
    QTest::keyPress(&open, Qt::Key_Shift);
    QEvent deactivate(QEvent::WindowDeactivate);
    QCoreApplication::sendEvent(&open, &deactivate);
    QCOMPARE(ok->text(), plain);

    PicturaRawDialog edit(nullptr, asShot, {}, nullptr, {}, {},
                          PicturaRawDialog::RawOpenUse::SmartObject);
    QPushButton* editOk = okButton(edit);
    QVERIFY(editOk);
    const QString editLabel = editOk->text();
    QCOMPARE(editLabel, QStringLiteral("OK"));
    QTest::keyPress(&edit, Qt::Key_Shift);
    QCOMPARE(editOk->text(), editLabel);
    QTest::keyRelease(&edit, Qt::Key_Shift);
    QCOMPARE(editOk->text(), editLabel);
    QTest::mouseClick(editOk, Qt::LeftButton, Qt::ShiftModifier);
    QVERIFY(!edit.openAsObject());
}

// raw_so_reopen
void RawSmartObjectTest::doubleClickReopensStoredSettings()
{
    PictureView* view = openObject(QStringLiteral("shot.orf"), test::rawOrf(16, 12));
    QVERIFY(view);
    // The stored settings are the layer's own, not the file's.
    QVERIFY(QFile::remove(files_.filePath(QStringLiteral("shot.orf"))));
    auto* panel = window_->findChild<LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    panel->setView(view);
    panel->refresh();
    QCoreApplication::processEvents();
    LayerRowDelegate* delegate = nullptr;
    QTreeView* tree = nullptr;
    for (QTreeView* candidate : panel->findChildren<QTreeView*>()) {
        if (auto* found = dynamic_cast<LayerRowDelegate*>(candidate->itemDelegate())) {
            tree = candidate;
            delegate = found;
        }
    }
    QVERIFY(tree && delegate);
    const QModelIndex row = tree->model()->index(0, 0);
    QVERIFY(row.isValid());
    const QPoint at = delegate->thumbRect(tree->visualRect(row), row).center();
    Reopened seen;
    reopenDriver(&seen, false, 0.0);
    QMouseEvent click(QEvent::MouseButtonDblClick, at, tree->viewport()->mapToGlobal(at),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QCoreApplication::sendEvent(tree->viewport(), &click);
    QCOMPARE(seen.dialogs, 1);
    QCOMPARE(seen.exposure, 1.0);
    QVERIFY(seen.absolute);
    QVERIFY(!seen.saveButtons);
    QCOMPARE(window_->documentCount(), 1);
}

// raw_so_reedit_ok
void RawSmartObjectTest::reeditIsOneUndoStep()
{
    PictureView* view = openObject(QStringLiteral("shot.orf"), test::rawOrf(16, 12));
    QVERIFY(view);
    const QStringList before = filesWritten();
    const QByteArray raw = readFile(files_.filePath(QStringLiteral("shot.orf")));
    const quint32 bright = view->sample_argb(4, 6);
    const int states = view->history_count();
    Reopened seen;
    reopenDriver(&seen, true, -1.0);
    QVERIFY(window_->editSmartObjectContents(layer_));
    QCOMPARE(view->history_count(), states + 1);
    QVERIFY(qGreen(view->sample_argb(4, 6)) < qGreen(bright));
    QCOMPARE(layer_smart_filter_count(*view, layer_), 1);
    QCOMPARE(filesWritten(), before);
    QCOMPARE(readFile(files_.filePath(QStringLiteral("shot.orf"))), raw);

    reopenDriver(&seen, false, 0.0);
    QVERIFY(!window_->editSmartObjectContents(layer_));
    QCOMPARE(seen.exposure, -1.0);
    QVERIFY(view->undo());
    QCOMPARE(view->sample_argb(4, 6), bright);
}

// raw_so_reedit_cancel
void RawSmartObjectTest::reeditCancelChangesNothing()
{
    PictureView* view = openObject(QStringLiteral("shot.orf"), test::rawOrf(16, 12));
    QVERIFY(view);
    const quint32 colour = view->sample_argb(4, 6);
    const int states = view->history_count();
    const auto generation = view->document_generation();
    Reopened seen;
    reopenDriver(&seen, false, -1.0);
    QVERIFY(!window_->editSmartObjectContents(layer_));
    QCOMPARE(seen.dialogs, 1);
    QCOMPARE(view->history_count(), states);
    QCOMPARE(view->document_generation(), generation);
    QCOMPARE(view->sample_argb(4, 6), colour);
}

// raw_so_filter_menu
void RawSmartObjectTest::filterMenuEditsRaw()
{
    PictureView* view = openObject(QStringLiteral("shot.orf"), test::rawOrf(16, 12));
    QVERIFY(view);
    CommandRegistry* registry = window_->registry();
    registry->refresh();
    QAction* action = registry->action(QString::fromLatin1(command_ids::FilterPicturaRaw));
    QVERIFY(action && action->isEnabled());
    const int states = view->history_count();
    Reopened seen;
    reopenDriver(&seen, true, 0.5);
    action->trigger();
    QCOMPARE(seen.dialogs, 1);
    QCOMPARE(seen.exposure, 1.0);
    QVERIFY(seen.absolute);
    QCOMPARE(view->history_count(), states + 1);
}

// raw_so_export
void RawSmartObjectTest::exportWritesRawFile()
{
    const QByteArray bytes = test::rawOrf(16, 12);
    PictureView* view = openObject(QStringLiteral("shot.orf"), bytes);
    QVERIFY(view);
    QCOMPARE(raw_smart_object_suffix(*view, layer_), QStringLiteral("orf"));
    const QString out = files_.filePath(QStringLiteral("out.orf"));
    QVERIFY(view->export_smart_object_contents(layer_, out));
    QCOMPARE(readFile(out), bytes);
}

// raw_so_filter_blending
void RawSmartObjectTest::rawFilterRowHasNoBlending()
{
    PictureView* view = openObject(QStringLiteral("shot.orf"), test::rawOrf(16, 12));
    QVERIFY(view);
    auto* panel = window_->findChild<LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    panel->setView(view);
    panel->refresh();
    const QString row = layer_ + QStringLiteral("/@sf/0");
    QVERIFY(!layersTest(*panel).smartFilterMenuEnabledForTest(
        row, QStringLiteral("Edit Smart Filter Blending Options…")));
    QVERIFY(layersTest(*panel).smartFilterMenuEnabledForTest(
        row, QStringLiteral("Edit Smart Filter…")));
}

// raw_so_filter_remove_job
void RawSmartObjectTest::removingRawFilterRunsAsJob()
{
    PictureView* view = openObject(QStringLiteral("shot.orf"), test::rawOrf(16, 12));
    QVERIFY(view);
    auto* panel = window_->findChild<LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    panel->setView(view);
    panel->refresh();
    const quint32 bright = view->sample_argb(4, 6);
    const int states = view->history_count();
    const quint64 attempt = document_job_attempt(*view);
    QVERIFY(layersTest(*panel).triggerSmartFilterMenuActionForTest(
        layer_ + QStringLiteral("/@sf/0"), QStringLiteral("Delete Smart Filter")));
    QVERIFY(document_job_attempt(*view) != attempt);
    QCOMPARE(layer_smart_filter_count(*view, layer_), 0);
    QCOMPARE(view->history_count(), states + 1);
    QVERIFY(qGreen(view->sample_argb(4, 6)) < qGreen(bright));
    QVERIFY(view->undo());
    QCOMPARE(view->sample_argb(4, 6), bright);

    const quint64 cleared = document_job_attempt(*view);
    CommandRegistry* registry = window_->registry();
    registry->refresh();
    QAction* action = registry->action(QString::fromLatin1(command_ids::LayerSmartFiltersClear));
    QVERIFY(action && action->isEnabled());
    action->trigger();
    QVERIFY(document_job_attempt(*view) != cleared);
    QCOMPARE(layer_smart_filter_count(*view, layer_), 0);
    QCOMPARE(view->history_count(), states + 1);
}

// raw_so_reset_transform
void RawSmartObjectTest::resetTransformIsOffered()
{
    QVERIFY(openObject(QStringLiteral("shot.orf"), test::rawOrf(16, 12)));
    CommandRegistry* registry = window_->registry();
    registry->refresh();
    QAction* reset =
        registry->action(QString::fromLatin1(command_ids::LayerSmartObjectResetTransform));
    QAction* convert =
        registry->action(QString::fromLatin1(command_ids::LayerSmartObjectConvertToLayers));
    QVERIFY(reset && convert);
    QVERIFY(reset->isEnabled());
    QVERIFY(!convert->isEnabled());
}

namespace picturaQtTest_RawSmartObjectTest {
int main(int argc, char* argv[])
{
    return pictura::test::shardedMain<RawSmartObjectTest>(argc, argv);
}
PICTURA_QT_TEST_REGISTER(RawSmartObjectTest)
}
#include "tst_raw_smart_object.moc"
