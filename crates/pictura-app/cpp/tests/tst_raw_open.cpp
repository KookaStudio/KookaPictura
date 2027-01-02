// Camera raw opens through File > Open (#400, `document/raw-open`): signature
// routing, the Pictura Raw dialog before the document, the non-interactive
// develop, the absolute white balance, and the unsupported-camera refusal; and
// the settings stores (#401, `document/raw-settings-storage`); and Save Image
// (#402, `document/raw-save-image`). The fixture DNG
// is written by `raw_fixture.h`. The suite shares one frame, never shown, and
// points XDG_DATA_HOME at a temporary folder so OK never writes to the user's
// Camera Raw database; cleanup() closes its documents, clears the dialog
// driver, the status message and the database, and resets the store.

#include <QtTest/QtTest>

#include "acr/acr_controls.h"
#include "acr/acr_panels.h"
#include "acr/acr_preview_pane.h"
#include "acr/acr_settings.h"
#include "dialogs.h"
#include "frame.h"
#include "import_save_coordinator.h"
#include "pictura_raw_dialog.h"
#include "preferences_dialog.h"
#include "raw_save_options_dialog.h"

#include "api/document_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QCryptographicHash>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QTemporaryDir>
#include <QtGui/QImageReader>
#include <QtGui/QAction>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QStatusBar>

#include "qt_test_support.h"
#include "raw_fixture.h"

using namespace pictura;

namespace {

QString writeFile(const QTemporaryDir& dir, const QString& name, const QByteArray& bytes)
{
    const QString path = dir.filePath(name);
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) {
        return {};
    }
    return path;
}

QComboBox* rawStoreCombo(PicturaMainWindow& window)
{
    window.showPreferences(PreferencesDialog::kFileHandling);
    return window.preferencesDialog()->findChild<QComboBox*>(
        QStringLiteral("preferencesRawSettingsStore"));
}

QByteArray readFile(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

// Whether the process can still create files in `dir` (true for root).
bool writable(const QString& dir)
{
    QFile probe(QDir(dir).filePath(QStringLiteral(".probe")));
    const bool ok = probe.open(QIODevice::WriteOnly);
    probe.remove();
    return ok;
}

// Restores an environment variable when it goes out of scope.
class ScopedEnv {
public:
    ScopedEnv(const char* name, const QByteArray& value)
        : name_(name), had_(qEnvironmentVariableIsSet(name)), prior_(qgetenv(name))
    {
        qputenv(name, value);
    }
    ~ScopedEnv()
    {
        if (had_) {
            qputenv(name_, prior_);
        } else {
            qunsetenv(name_);
        }
    }
    ScopedEnv(const ScopedEnv&) = delete;
    ScopedEnv& operator=(const ScopedEnv&) = delete;

private:
    const char* name_;
    bool had_;
    QByteArray prior_;
};

// What the dialog driver saw.
struct Seen {
    int rawDialogs = 0;
    int otherDialogs = 0;
    int documentsAtDialog = -1;
};

} // namespace

class RawOpenTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void cleanupTestCase();

    void openFiltersListCameraRaw();
    void dialogOkOpensSixteenBit();
    void openAsTiffRefusesRaw();
    void openAsTiffOpensRenderedCameraTiff();
    void dialogCancelOpensNothing();
    void openWithoutDialog();
    void openPastPrefixIfd0();
    void unsupportedColourFailsClearly();
    void rawDialogShowsAbsoluteSliders();
    void rawDialogShowsPhotoInfo();
    void opcodeWarningNamesSkippedOpcodes();
    void dngPreviewUsesNativeZoomAndDetail();
    void reciprocalSliderSpreadsDaylight();

    void settingsStorePreferencePersists();
    void ignoreDngSidecarPreferencePersists();
    void okWritesSidecar();
    void doneWritesDatabaseOnly();
    void okEmbedsDngSettings();
    void doneEmbedsDngSettings();
    void dngSaveFailureKeepsSettings();
    void exportsDatabaseSettingsToSidecarAndDng();
    void updatesDngPreviewsWhileDialogStaysOpen();
    void cancelAndNonInteractiveWriteNothing();
    void unwritableStoresWarnAndOpen();

    void saveImageOnlyInRawOpen();
    void saveOptionsDefaults();
    void saveImageWritesDng();
    void declinedReplaceWritesNothing();
    void lossyNeedsCameraRaw66();
    void lossyCheckboxWritesLossyDng();

private:
    std::function<bool(QDialog&)> driver(Seen* seen, bool accept);
    ImportSaveCoordinator* coordinator() const;
    QString databaseDir() const;
    QStringList databaseRecords() const;

    test::ScopedStateHome stateHome_;
    QTemporaryDir dataHome_;
    std::unique_ptr<ScopedEnv> dataEnv_;
    std::unique_ptr<PicturaMainWindow> window_;
};

void RawOpenTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(dataHome_.isValid());
    dataEnv_ = std::make_unique<ScopedEnv>("XDG_DATA_HOME", dataHome_.path().toUtf8());
    window_ = test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void RawOpenTest::init()
{
    QVERIFY(window_ != nullptr);
    QCOMPARE(window_->documentCount(), 0);
}

void RawOpenTest::cleanup()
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
    if (ImportSaveCoordinator* importSave = coordinator()) {
        importSave->setRawSettingsStore(0);
        importSave->setRawIgnoreDngSidecar(false);
    }
    QDir(databaseDir()).removeRecursively();
}

void RawOpenTest::cleanupTestCase()
{
    window_.reset();
    dataEnv_.reset();
}

ImportSaveCoordinator* RawOpenTest::coordinator() const
{
    return window_ ? window_->findChild<ImportSaveCoordinator*>() : nullptr;
}

QString RawOpenTest::databaseDir() const
{
    return dataHome_.filePath(QStringLiteral("kooka-pictura/Camera Raw"));
}

QStringList RawOpenTest::databaseRecords() const
{
    return QDir(databaseDir()).entryList({QStringLiteral("*.xmp")}, QDir::Files);
}

std::function<bool(QDialog&)> RawOpenTest::driver(Seen* seen, bool accept)
{
    PicturaMainWindow* window = window_.get();
    return [=](QDialog& dialog) {
        if (!qobject_cast<PicturaRawDialog*>(&dialog)) {
            ++seen->otherDialogs;
            return true;
        }
        ++seen->rawDialogs;
        seen->documentsAtDialog = 0;
        for (int i = 0; i < window->documentCount(); ++i) {
            seen->documentsAtDialog += window->isLoadingDocument(i) ? 0 : 1;
        }
        return accept;
    };
}

// raw_open_filter
void RawOpenTest::openFiltersListCameraRaw()
{
    const QStringList& filters = openFileFilters();
    QVERIFY(filters.contains(
        QStringLiteral("Camera Raw (*.DNG *.CR2 *.CR3 *.NEF *.ARW *.ORF *.ORI *.RW2 *.RWL *.RAW *.RAF)")));
    const QString all = filters.first();
    QVERIFY(all.contains(QLatin1String("*.DNG")));
    QVERIFY(all.contains(QLatin1String("*.CR2")));
    QVERIFY(all.contains(QLatin1String("*.CR3")));
    QVERIFY(all.contains(QLatin1String("*.NEF")));
    QVERIFY(all.contains(QLatin1String("*.ARW")));
    QVERIFY(all.contains(QLatin1String("*.ORF")));
    QVERIFY(all.contains(QLatin1String("*.ORI")));
    QVERIFY(all.contains(QLatin1String("*.RW2")));
    QVERIFY(all.contains(QLatin1String("*.RWL")));
    QVERIFY(all.contains(QLatin1String("*.RAW")));
    QVERIFY(all.contains(QLatin1String("*.RAF")));
}

// raw_open_dialog_ok
void RawOpenTest::dialogOkOpensSixteenBit()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("shot.dng"), test::rawDng(16, 12, true));
    QVERIFY(!path.isEmpty());
    Seen seen;
    window_->setImportDialogDriverForTest(driver(&seen, true));
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true),
             PicturaMainWindow::OpenOutcome::Opened);
    QCOMPARE(seen.rawDialogs, 1);
    QCOMPARE(seen.documentsAtDialog, 0);
    QCOMPARE(window_->documentCount(), 1);
    PictureView* view = window_->viewAt(0);
    QVERIFY(view);
    QCOMPARE(view->document_depth_bits(), 16);
    QCOMPARE(view->document_mode(), QStringLiteral("rgb"));
    QCOMPARE(view->document_width(), 16);
    QCOMPARE(view->document_height(), 12);
    QCOMPARE(view->layer_count(), 1);
    QCOMPARE(view->history_count(), 1);
}

// open_as_refuses_raw
void RawOpenTest::openAsTiffRefusesRaw()
{
    QTemporaryDir dir;
    const int tiff = int(openAsFileFilters().indexOf(QStringLiteral("TIFF (*.TIF *.TIFF)")));
    QVERIFY(tiff >= 0);
    for (const QString& name : {QStringLiteral("shot.dng"), QStringLiteral("shot.tif")}) {
        const QString path = writeFile(dir, name, test::rgbTiff(16, 12, true));
        QVERIFY(!path.isEmpty());
        QVERIFY(!window_->openAsPath(path, tiff));
        QCOMPARE(window_->statusBar()->currentMessage(),
                 QStringLiteral("Could not open %1: format mismatch or damaged file.").arg(name));
        QCOMPARE(window_->documentCount(), 0);
    }
}

// open_as_camera_tiff
void RawOpenTest::openAsTiffOpensRenderedCameraTiff()
{
    if (!QImageReader::supportedImageFormats().contains("tiff")) {
        QSKIP("Qt's TIFF plugin is not installed");
    }
    QTemporaryDir dir;
    const int tiff = int(openAsFileFilters().indexOf(QStringLiteral("TIFF (*.TIF *.TIFF)")));
    for (const QByteArray& make : {QByteArray(), QByteArray("SONY")}) {
        const QString path =
            writeFile(dir, QStringLiteral("rendered.tif"), test::rgbTiff(16, 12, false, make));
        QVERIFY(!path.isEmpty());
        QVERIFY2(window_->openAsPath(path, tiff), make.constData());
        QCOMPARE(window_->activeView()->sample_argb(8, 6), 0xffff0000u);
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
}

// raw_open_dialog_cancel
void RawOpenTest::dialogCancelOpensNothing()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("shot.dng"), test::rawDng(16, 12, true));
    Seen seen;
    window_->setImportDialogDriverForTest(driver(&seen, false));
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true),
             PicturaMainWindow::OpenOutcome::Cancelled);
    QCOMPARE(seen.rawDialogs, 1);
    QCOMPARE(window_->documentCount(), 0);
}

// raw_open_noninteractive
void RawOpenTest::openWithoutDialog()
{
    QTemporaryDir dir;
    // The extension does not route a raw file; its signature does.
    const QString path = writeFile(dir, QStringLiteral("shot.tif"), test::rawDng(16, 12, true));
    Seen seen;
    window_->setImportDialogDriverForTest(driver(&seen, true));
    QCOMPARE(window_->openDocumentAtPathOutcome(path, false),
             PicturaMainWindow::OpenOutcome::Opened);
    QCOMPARE(seen.rawDialogs, 0);
    QCOMPARE(window_->documentCount(), 1);
    QCOMPARE(window_->viewAt(0)->document_depth_bits(), 16);
    QCOMPARE(window_->viewAt(0)->document_width(), 16);
}

// raw_open_sniff_past_prefix
void RawOpenTest::openPastPrefixIfd0()
{
    QTemporaryDir dir;
    // The pixel data precedes IFD0, so the 256 KiB sniff prefix misses it.
    const QString path =
        writeFile(dir, QStringLiteral("late.dng"), test::rawDng(480, 320, true));
    QVERIFY(!path.isEmpty());
    Seen seen;
    window_->setImportDialogDriverForTest(driver(&seen, true));
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true),
             PicturaMainWindow::OpenOutcome::Opened);
    QCOMPARE(seen.rawDialogs, 1);
    QCOMPARE(window_->documentCount(), 1);
    QCOMPARE(window_->viewAt(0)->document_width(), 480);
    QCOMPARE(window_->viewAt(0)->document_height(), 320);
}

// raw_open_unsupported
void RawOpenTest::unsupportedColourFailsClearly()
{
    QTemporaryDir dir;
    const QString path =
        writeFile(dir, QStringLiteral("nocolour.dng"), test::rawDng(16, 12, false));
    QCOMPARE(window_->openDocumentAtPathOutcome(path, false),
             PicturaMainWindow::OpenOutcome::Failed);
    QTRY_COMPARE(window_->documentCount(), 0);
    const QString message = window_->statusBar()->currentMessage();
    QVERIFY2(message.contains(QStringLiteral("nocolour.dng")), qPrintable(message));
    QVERIFY2(message.contains(QStringLiteral("camera colour")), qPrintable(message));
}

// raw_open_absolute_sliders
void RawOpenTest::rawDialogShowsAbsoluteSliders()
{
    AcrSettings seed = AcrSettings::decode(QString());
    seed.setInt(acr::Temp, 5500);
    seed.setInt(acr::Tint, 10);
    PicturaRawDialog raw(nullptr, AcrAsShot{5500, 10}, seed.encode(), nullptr);
    auto* temperature = raw.findChild<AcrSlider*>(QString::fromLatin1(acr::Temp));
    auto* tint = raw.findChild<AcrSlider*>(QString::fromLatin1(acr::Tint));
    QVERIFY(temperature && tint);
    QCOMPARE(temperature->minimum(), 2000.0);
    QCOMPARE(temperature->maximum(), 50000.0);
    QCOMPARE(temperature->value(), 5500.0);
    QCOMPARE(tint->minimum(), -150.0);
    QCOMPARE(tint->maximum(), 150.0);

    auto* exportSettings = raw.findChild<QAction*>(QStringLiteral("rawExportSettingsToXmp"));
    auto* updatePreviews = raw.findChild<QAction*>(QStringLiteral("rawUpdateDngPreviews"));
    auto* saveImage = raw.findChild<QPushButton*>(QStringLiteral("rawSaveImageButton"));
    auto* done = raw.findChild<QPushButton*>(QStringLiteral("rawDoneButton"));
    QVERIFY(exportSettings && !exportSettings->isEnabled());
    QVERIFY(updatePreviews && !updatePreviews->isEnabled());
    QVERIFY(saveImage && !saveImage->isEnabled());
    QVERIFY(done && !done->isEnabled());
    QVERIFY(!raw.embedSettings());

    PicturaRawDialog layer(nullptr, QString(), QString(), nullptr);
    auto* relative = layer.findChild<AcrSlider*>(QString::fromLatin1(acr::Temp));
    QVERIFY(relative);
    QCOMPARE(relative->minimum(), -100.0);
    QCOMPARE(relative->maximum(), 100.0);
}

// raw_open_photo_info
void RawOpenTest::rawDialogShowsPhotoInfo()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("shot.dng"), test::rawDng(16, 12, true));
    QString name;
    QString info;
    QString title;
    window_->setImportDialogDriverForTest([&](QDialog& dialog) {
        if (auto* raw = qobject_cast<PicturaRawDialog*>(&dialog)) {
            title = raw->windowTitle();
            if (auto* label = raw->findChild<QLabel*>(QStringLiteral("rawPhotoName"))) {
                name = label->text();
            }
            if (auto* label = raw->findChild<QLabel*>(QStringLiteral("rawPhotoInfo"))) {
                info = label->text();
            }
        }
        return false;
    });
    window_->openDocumentAtPathOutcome(path, true);
    QVERIFY2(name.contains(QStringLiteral("shot.dng")), qPrintable(name));
    QVERIFY2(info.contains(QStringLiteral("16 by 12")), qPrintable(info));
    QVERIFY2(info.contains(QStringLiteral("16 bits")), qPrintable(info));
    QVERIFY2(title.contains(QStringLiteral("shot.dng")), qPrintable(title));
    QVERIFY2(title.contains(QStringLiteral("Background")), qPrintable(title));
}

// rb_opcode_warning
void RawOpenTest::opcodeWarningNamesSkippedOpcodes()
{
    // One non-optional opcode 14 (DNG 1.6's WarpRectilinear2), no parameters.
    QByteArray list;
    for (quint32 word : {1u, 14u, 0x01060000u, 0u, 0u}) {
        QByteArray be(4, '\0');
        qToBigEndian(word, be.data());
        list += be;
    }
    QTemporaryDir dir;
    const QString skipped =
        writeFile(dir, QStringLiteral("warp2.dng"), test::rawDng(16, 12, true, list));
    const QString plain = writeFile(dir, QStringLiteral("shot.dng"), test::rawDng(16, 12, true));
    bool hidden = false;
    QString text;
    window_->setImportDialogDriverForTest([&](QDialog& dialog) {
        if (auto* label = dialog.findChild<QLabel*>(QStringLiteral("rawOpcodeWarning"))) {
            hidden = label->isHidden();
            text = label->text();
        }
        return false;
    });
    window_->openDocumentAtPathOutcome(skipped, true);
    QVERIFY(!hidden);
    QVERIFY2(text.contains(QStringLiteral("WarpRectilinear2")), qPrintable(text));
    window_->openDocumentAtPathOutcome(plain, true);
    QVERIFY(hidden);
}

void RawOpenTest::dngPreviewUsesNativeZoomAndDetail()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("detail.dng"), test::rawDng(1152, 24, true));
    bool loaded = false;
    QString zoom;
    QSize coarse;
    QSize tile;
    QRect photo;
    window_->setImportDialogDriverForTest([&](QDialog& dialog) {
        auto* raw = qobject_cast<PicturaRawDialog*>(&dialog);
        if (!raw) return false;
        raw->show();
        auto* pane = raw->previewPaneForTest();
        auto* edit = pane->zoomEditForTest();
        if (!QTest::qWaitFor([&] { return !pane->image().isNull(); })) return false;
        coarse = pane->image().size();
        edit->setText(QStringLiteral("4000%"));
        QTest::keyClick(edit, Qt::Key_Return);
        zoom = edit->text();
        loaded = QTest::qWaitFor([&] { return !pane->rawDetailSizeForTest().isEmpty() && pane->rawDetailSizeForTest().width() < coarse.width(); }, 5000);
        tile = pane->rawDetailSizeForTest();
        photo = pane->imageRectForTest();
        return false;
    });
    window_->openDocumentAtPathOutcome(path, true);
    QVERIFY(loaded);
    QCOMPARE(zoom, QStringLiteral("3200%"));
    QCOMPARE(photo.size(), QSize(1152 * 32, 24 * 32));
    QVERIFY(coarse.width() < 1152);
    QVERIFY(tile.width() < coarse.width());
}

// raw_open_reciprocal_slider
void RawOpenTest::reciprocalSliderSpreadsDaylight()
{
    AcrSlider slider(QStringLiteral("Temperature"), 2000.0, 50000.0, 6500.0, 0);
    slider.setReciprocalScale(true);
    slider.resize(212, 40);
    QTest::mouseClick(&slider, Qt::LeftButton, Qt::NoModifier,
                      QPoint(slider.width() / 2, slider.height() - 8));
    QVERIFY2(slider.value() >= 3500.0 && slider.value() <= 4500.0,
             qPrintable(QString::number(slider.value())));
}

// raw_store_preference
void RawOpenTest::settingsStorePreferencePersists()
{
    test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());
    {
        auto window = test::makeMainWindow();
        auto* importSave = window->findChild<ImportSaveCoordinator*>();
        auto* combo = rawStoreCombo(*window);
        QVERIFY(importSave && combo);
        QCOMPARE(importSave->rawSettingsStore(), 0);
        QCOMPARE(combo->currentIndex(), 0);
        combo->setCurrentIndex(1);
        QCOMPARE(importSave->rawSettingsStore(), 1);
    }
    auto window = test::makeMainWindow();
    auto* combo = rawStoreCombo(*window);
    QVERIFY(combo);
    QCOMPARE(window->findChild<ImportSaveCoordinator*>()->rawSettingsStore(), 1);
    QCOMPARE(combo->currentIndex(), 1);
}

void RawOpenTest::ignoreDngSidecarPreferencePersists()
{
    test::ScopedStateHome stateHome;
    QVERIFY(stateHome.isValid());
    const auto checkbox = [](PicturaMainWindow& window) {
        window.showPreferences(PreferencesDialog::kFileHandling);
        return window.preferencesDialog()->findChild<QCheckBox*>(
            QStringLiteral("preferences_rawIgnoreDngSidecar"));
    };
    {
        auto window = test::makeMainWindow();
        auto* box = checkbox(*window);
        QVERIFY(box);
        QVERIFY(!box->isChecked());
        box->setChecked(true);
        QVERIFY(window->findChild<ImportSaveCoordinator*>()->rawIgnoreDngSidecar());
    }
    auto window = test::makeMainWindow();
    auto* box = checkbox(*window);
    QVERIFY(box);
    QVERIFY(box->isChecked());
    QVERIFY(window->findChild<ImportSaveCoordinator*>()->rawIgnoreDngSidecar());
}

// raw_store_ok_writes
void RawOpenTest::okWritesSidecar()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("shot.orf"), test::rawOrf(16, 12));
    QVERIFY(!path.isEmpty());
    coordinator()->setRawSettingsStore(1);
    window_->setImportDialogDriverForTest([](QDialog& dialog) {
        auto* exposure = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Exposure));
        if (!exposure) {
            return false;
        }
        exposure->setValue(1.0);
        emit exposure->valueChanged();
        return true;
    });
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true),
             PicturaMainWindow::OpenOutcome::Opened);
    QCOMPARE(window_->documentCount(), 1);
    const QByteArray sidecar = readFile(dir.filePath(QStringLiteral("shot.xmp")));
    QVERIFY2(sidecar.contains("crs:Exposure2012=\"+1.00\""), sidecar.constData());
    QVERIFY2(sidecar.contains("crs:WhiteBalance=\"As Shot\""), sidecar.constData());
    QVERIFY(databaseRecords().isEmpty());
}

// raw_store_done_writes
void RawOpenTest::doneWritesDatabaseOnly()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("shot.orf"), test::rawOrf(16, 12));
    int doneButtons = 0;
    window_->setImportDialogDriverForTest([&doneButtons](QDialog& dialog) {
        auto* done = dialog.findChild<QPushButton*>(QStringLiteral("rawDoneButton"));
        if (done) {
            ++doneButtons;
            done->click();
        }
        return false;
    });
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true),
             PicturaMainWindow::OpenOutcome::Cancelled);
    QCOMPARE(doneButtons, 1);
    QCOMPARE(window_->documentCount(), 0);
    QCOMPARE(databaseRecords().size(), 1);
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("shot.xmp"))));
}

void RawOpenTest::okEmbedsDngSettings()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("embed.dng"), test::rawDng(16, 12, true));
    QVERIFY(!path.isEmpty());
    coordinator()->setRawSettingsStore(1);
    window_->setImportDialogDriverForTest([](QDialog& dialog) {
        auto* exposure = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Exposure));
        if (!exposure) {
            return false;
        }
        exposure->setValue(1.0);
        emit exposure->valueChanged();
        return true;
    });
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true), PicturaMainWindow::OpenOutcome::Opened);
    QCOMPARE(window_->documentCount(), 1);
    QVERIFY(readFile(path).contains("crs:Exposure2012=\"+1.00\""));
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("embed.xmp"))));
    QVERIFY(databaseRecords().isEmpty());
}

void RawOpenTest::doneEmbedsDngSettings()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("embed.dng"), test::rawDng(16, 12, true));
    QVERIFY(!path.isEmpty());
    window_->setImportDialogDriverForTest([](QDialog& dialog) {
        if (auto* done = dialog.findChild<QPushButton*>(QStringLiteral("rawDoneButton"))) {
            done->click();
        }
        return false;
    });
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true), PicturaMainWindow::OpenOutcome::Cancelled);
    QCOMPARE(window_->documentCount(), 0);
    QVERIFY(readFile(path).contains("crs:WhiteBalance=\"As Shot\""));
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("embed.xmp"))));
    QVERIFY(databaseRecords().isEmpty());
}

void RawOpenTest::dngSaveFailureKeepsSettings()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("busy.dng"), test::rawDng(16, 12, true));
    const QByteArray replacement = test::rawDng(12, 12, true);
    QVERIFY(!path.isEmpty());
    int visits = 0;
    bool settingsRetained = false;
    window_->setImportDialogDriverForTest([&](QDialog& dialog) {
        if (!qobject_cast<PicturaRawDialog*>(&dialog)) {
            return false;
        }
        auto* exposure = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Exposure));
        if (!exposure) {
            return false;
        }
        ++visits;
        if (visits == 1) {
            exposure->setValue(1.0);
            emit exposure->valueChanged();
            return writeFile(dir, QStringLiteral("busy.dng"), replacement) == path;
        }
        const auto* status = dialog.findChild<QLabel*>(QStringLiteral("rawSaveStatus"));
        settingsRetained = exposure->value() == 1.0 && status
            && status->text().contains(QStringLiteral("changed after it was opened"));
        return false;
    });
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true), PicturaMainWindow::OpenOutcome::Cancelled);
    QCOMPARE(visits, 2);
    QVERIFY(settingsRetained);
    QCOMPARE(window_->documentCount(), 0);
    QCOMPARE(readFile(path), replacement);
}

void RawOpenTest::exportsDatabaseSettingsToSidecarAndDng()
{
    QTemporaryDir dir;
    QVERIFY(QDir().mkpath(databaseDir()));
    const QByteArray stored = R"(<x:xmpmeta xmlns:x="adobe:ns:meta/"><rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"><rdf:Description xmlns:crs="http://ns.adobe.com/camera-raw-settings/1.0/" crs:Exposure2012="+0.75" crs:Unknown="keep"/></rdf:RDF></x:xmpmeta>)";
    const QByteArray sidecarMetadata = R"(<x:xmpmeta xmlns:x="adobe:ns:meta/"><rdf:RDF xmlns:rdf="http://www.w3.org/1999/02/22-rdf-syntax-ns#"><rdf:Description xmlns:dc="http://purl.org/dc/elements/1.1/" dc:creator="Original"/></rdf:RDF></x:xmpmeta>)";
    for (const bool dng : {false, true}) {
        const QByteArray bytes = dng ? test::rawDng(16, 12, true) : test::rawOrf(16, 12);
        const QString path = writeFile(dir, dng ? QStringLiteral("edit.dng") : QStringLiteral("vendor.orf"), bytes);
        const QByteArray key = QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex();
        QFile record(QDir(databaseDir()).filePath(QString::fromLatin1(key) + QStringLiteral(".xmp")));
        QVERIFY(record.open(QIODevice::WriteOnly));
        QCOMPARE(record.write(stored), stored.size());
        record.close();
        const QString sidecar = dng ? QString() : writeFile(dir, QStringLiteral("vendor.xmp"), sidecarMetadata);
        bool exported = false;
        window_->setImportDialogDriverForTest([&exported, dng](QDialog& dialog) {
            auto* action = dialog.findChild<QAction*>(QStringLiteral("rawExportSettingsToXmp"));
            auto* previews = dialog.findChild<QAction*>(QStringLiteral("rawUpdateDngPreviews"));
            auto* exposure = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Exposure));
            auto* status = dialog.findChild<QLabel*>(QStringLiteral("rawSaveStatus"));
            if (!action || !action->isEnabled() || !previews || previews->isEnabled() != dng
                || !exposure || !status) {
                return false;
            }
            exposure->setValue(2.0);
            emit exposure->valueChanged();
            action->trigger();
            exported = status->text().contains(QStringLiteral("exported"));
            return false;
        });
        QCOMPARE(window_->openDocumentAtPathOutcome(path, true), PicturaMainWindow::OpenOutcome::Cancelled);
        QVERIFY(exported);
        const QByteArray output = readFile(dng ? path : sidecar);
        QVERIFY(output.contains("crs:Exposure2012=\"+0.75\""));
        QVERIFY(output.contains("crs:Unknown=\"keep\""));
        if (!dng) {
            QVERIFY(output.contains("dc:creator=\"Original\""));
            QCOMPARE(readFile(path), bytes);
        }
    }
}

void RawOpenTest::updatesDngPreviewsWhileDialogStaysOpen()
{
    QTemporaryDir dir;
    const QByteArray original = test::rawDng(16, 12, true);
    const QString path = writeFile(dir, QStringLiteral("preview.dng"), original);
    QVERIFY(!path.isEmpty());
    bool updated = false;
    window_->setImportDialogDriverForTest([&updated](QDialog& dialog) {
        auto* action = dialog.findChild<QAction*>(QStringLiteral("rawUpdateDngPreviews"));
        auto* exposure = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Exposure));
        auto* status = dialog.findChild<QLabel*>(QStringLiteral("rawSaveStatus"));
        if (!action || !action->isEnabled() || !exposure || !status) {
            return false;
        }
        exposure->setValue(1.0);
        emit exposure->valueChanged();
        action->trigger();
        updated = status->text().contains(QStringLiteral("previews updated")) && exposure->value() == 1.0;
        return false;
    });
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true), PicturaMainWindow::OpenOutcome::Cancelled);
    QVERIFY(updated);
    const QByteArray changed = readFile(path);
    QCOMPARE(changed.mid(8, original.size() - 8), original.mid(8));
    QVERIFY(changed.mid(original.size()).contains(QByteArray("\xff\xd8\xff", 3)));
    QVERIFY(!changed.contains("crs:Exposure2012"));
}

// raw_store_cancel_writes_nothing
void RawOpenTest::cancelAndNonInteractiveWriteNothing()
{
    QTemporaryDir dir;
    const QByteArray raw = test::rawDng(16, 12, true);
    const QString path = writeFile(dir, QStringLiteral("shot.dng"), raw);
    coordinator()->setRawSettingsStore(1);
    Seen seen;
    window_->setImportDialogDriverForTest(driver(&seen, false));
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true),
             PicturaMainWindow::OpenOutcome::Cancelled);
    QCOMPARE(window_->openDocumentAtPathOutcome(path, false),
             PicturaMainWindow::OpenOutcome::Opened);
    QCOMPARE(seen.rawDialogs, 1);
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("shot.xmp"))));
    QVERIFY(databaseRecords().isEmpty());
    QCOMPARE(readFile(path), raw);
}

// raw_store_unwritable_warns
void RawOpenTest::unwritableStoresWarnAndOpen()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("shot.orf"), test::rawOrf(16, 12));
    const QString blocker = writeFile(dir, QStringLiteral("not-a-folder"), QByteArray("x"));
    QVERIFY(!path.isEmpty() && !blocker.isEmpty());
    const QFileDevice::Permissions normal = QFile::permissions(dir.path());
    QVERIFY(QFile::setPermissions(dir.path(), QFileDevice::ReadOwner | QFileDevice::ExeOwner));
    if (writable(dir.path())) {
        QFile::setPermissions(dir.path(), normal);
        QSKIP("the process can write to a read-only folder");
    }
    ScopedEnv data("XDG_DATA_HOME", blocker.toUtf8());
    coordinator()->setRawSettingsStore(1);
    Seen seen;
    window_->setImportDialogDriverForTest(driver(&seen, true));
    const auto outcome = window_->openDocumentAtPathOutcome(path, true);
    const QString message = window_->statusBar()->currentMessage();
    QFile::setPermissions(dir.path(), normal);
    QCOMPARE(outcome, PicturaMainWindow::OpenOutcome::Opened);
    QCOMPARE(window_->documentCount(), 1);
    QVERIFY2(message.contains(QStringLiteral("not saved")), qPrintable(message));
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("shot.xmp"))));
}

// Drives a raw open's Save Image: `options` sees Save Options and returns
// whether to accept it, `replace` answers the replace question, and the raw
// dialog's status is kept in `status`; the raw dialog is then cancelled.
static std::function<bool(QDialog&)> saveImageDriver(std::function<bool(RawSaveOptionsDialog&)> options,
                                              bool replace, QString* status, int* rawDialogs)
{
    return [=](QDialog& dialog) {
        if (auto* save = qobject_cast<RawSaveOptionsDialog*>(&dialog)) {
            return options(*save);
        }
        if (auto* box = qobject_cast<QMessageBox*>(&dialog)) {
            box->button(replace ? QMessageBox::Yes : QMessageBox::No)->click();
            return true;
        }
        if (qobject_cast<PicturaRawDialog*>(&dialog)) {
            ++*rawDialogs;
            auto* button = dialog.findChild<QPushButton*>(QStringLiteral("rawSaveImageButton"));
            if (button) {
                button->click();
            }
            if (auto* label = dialog.findChild<QLabel*>(QStringLiteral("rawSaveStatus"))) {
                *status = label->text();
            }
        }
        return false;
    };
}

// raw_save_button
void RawOpenTest::saveImageOnlyInRawOpen()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("shot.dng"), test::rawDng(16, 12, true));
    int buttons = 0;
    window_->setImportDialogDriverForTest([&buttons](QDialog& dialog) {
        if (dialog.findChild<QPushButton*>(QStringLiteral("rawSaveImageButton"))) {
            ++buttons;
        }
        return true;
    });
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true),
             PicturaMainWindow::OpenOutcome::Opened);
    QCOMPARE(buttons, 1);
    PicturaRawDialog filter(window_->viewAt(0), QString(), QString());
    QVERIFY(!filter.findChild<QPushButton*>(QStringLiteral("rawSaveImageButton")));
}

// raw_save_options_defaults
void RawOpenTest::saveOptionsDefaults()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("shot.dng"), test::rawDng(16, 12, true));
    QString folder, name, status;
    int compatibility = -1, preview = -1, rawDialogs = 0;
    bool embed = true, linear = true, lossy = true, lossyEnabled = false;
    window_->setImportDialogDriverForTest(saveImageDriver(
        [&](RawSaveOptionsDialog& options) {
            folder = options.findChild<QLineEdit*>(QStringLiteral("rawSaveFolder"))->text();
            name = options.findChild<QLineEdit*>(QStringLiteral("rawSaveName"))->text();
            compatibility = options.compatibility();
            preview = options.preview();
            embed = options.embedOriginal();
            linear = options.linear();
            lossy = options.lossy();
            lossyEnabled =
                options.findChild<QCheckBox*>(QStringLiteral("rawSaveLossy"))->isEnabled();
            return false;
        },
        false, &status, &rawDialogs));
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true),
             PicturaMainWindow::OpenOutcome::Cancelled);
    QCOMPARE(rawDialogs, 1);
    QCOMPARE(QDir::fromNativeSeparators(folder), QFileInfo(path).absolutePath());
    // The source itself is shot.dng, so the default takes the next free name.
    QCOMPARE(name, QStringLiteral("shot-1.dng"));
    QCOMPARE(compatibility, 4);
    QCOMPARE(preview, 1);
    QVERIFY(!embed);
    QVERIFY(!linear);
    QVERIFY(!lossy);
    QVERIFY(lossyEnabled);
    QVERIFY(status.isEmpty());
}

// raw_save_writes_dng
void RawOpenTest::saveImageWritesDng()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("shot.dng"), test::rawDng(16, 12, true));
    QString status;
    int rawDialogs = 0;
    window_->setImportDialogDriverForTest(saveImageDriver(
        [](RawSaveOptionsDialog& options) {
            options.findChild<QLineEdit*>(QStringLiteral("rawSaveName"))
                ->setText(QStringLiteral("copy"));
            options.findChild<QCheckBox*>(QStringLiteral("rawSaveLinear"))->setChecked(true);
            return true;
        },
        false, &status, &rawDialogs));
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true),
             PicturaMainWindow::OpenOutcome::Cancelled);
    QCOMPARE(rawDialogs, 1);
    const QByteArray written = readFile(dir.filePath(QStringLiteral("copy.dng")));
    QVERIFY2(written.startsWith(QByteArray("II*\0", 4)), qPrintable(status));
    QVERIFY2(status.contains(QStringLiteral("copy.dng")), qPrintable(status));
    QCOMPARE(window_->documentCount(), 0);
    QVERIFY(databaseRecords().isEmpty());
}

// raw_save_confirms_replace
void RawOpenTest::declinedReplaceWritesNothing()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("shot.dng"), test::rawDng(16, 12, true));
    const QString taken = writeFile(dir, QStringLiteral("taken.dng"), QByteArray("keep"));
    QString status;
    int rawDialogs = 0;
    window_->setImportDialogDriverForTest(saveImageDriver(
        [](RawSaveOptionsDialog& options) {
            options.findChild<QLineEdit*>(QStringLiteral("rawSaveName"))
                ->setText(QStringLiteral("taken.dng"));
            return true;
        },
        false, &status, &rawDialogs));
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true),
             PicturaMainWindow::OpenOutcome::Cancelled);
    QCOMPARE(rawDialogs, 1);
    QCOMPARE(readFile(taken), QByteArray("keep"));
    QVERIFY(status.isEmpty());
}

// raw_save_lossy_compatibility
void RawOpenTest::lossyNeedsCameraRaw66()
{
    QTemporaryDir dir;
    RawSaveOptionsDialog options(dir.filePath(QStringLiteral("shot.dng")));
    auto* lossy = options.findChild<QCheckBox*>(QStringLiteral("rawSaveLossy"));
    auto* compatibility = options.findChild<QComboBox*>(QStringLiteral("rawSaveCompatibility"));
    QVERIFY(lossy && compatibility);
    lossy->setChecked(true);
    QVERIFY(options.lossy());
    compatibility->setCurrentIndex(3);
    QVERIFY(!lossy->isChecked());
    QVERIFY(!lossy->isEnabled());
    compatibility->setCurrentIndex(RawSaveOptionsDialog::kCameraRaw66);
    QVERIFY(lossy->isEnabled());
    QVERIFY(!lossy->isChecked());
}

namespace {

// The compression (tag 259) of a little-endian DNG's first SubIFD, the image
// the writer stores there; -1 when the layout is not found.
int imageCompression(const QByteArray& dng)
{
    const auto le = [&dng](qsizetype at, int n) -> quint64 {
        if (at < 0 || at + n > dng.size()) {
            return 0;
        }
        quint64 v = 0;
        for (int i = n - 1; i >= 0; --i) {
            v = (v << 8) | static_cast<quint8>(dng[at + i]);
        }
        return v;
    };
    const auto find = [&](qsizetype ifd, quint16 tag) -> qsizetype {
        const auto count = static_cast<qsizetype>(le(ifd, 2));
        for (qsizetype i = 0; i < count; ++i) {
            const qsizetype entry = ifd + 2 + 12 * i;
            if (le(entry, 2) == tag) {
                return entry;
            }
        }
        return -1;
    };
    const auto ifd0 = static_cast<qsizetype>(le(4, 4));
    const qsizetype sub = find(ifd0, 330);
    if (sub < 0) {
        return -1;
    }
    const auto first = static_cast<qsizetype>(
        le(sub + 4, 4) == 1 ? le(sub + 8, 4) : le(static_cast<qsizetype>(le(sub + 8, 4)), 4));
    const qsizetype compression = find(first, 259);
    return compression < 0 ? -1 : static_cast<int>(le(compression + 8, 2));
}

} // namespace

// raw_save_lossy_dialog
void RawOpenTest::lossyCheckboxWritesLossyDng()
{
    QTemporaryDir dir;
    const QString path = writeFile(dir, QStringLiteral("shot.dng"), test::rawDng(16, 12, true));
    QString status;
    int rawDialogs = 0;
    window_->setImportDialogDriverForTest(saveImageDriver(
        [](RawSaveOptionsDialog& options) {
            options.findChild<QLineEdit*>(QStringLiteral("rawSaveName"))
                ->setText(QStringLiteral("lossy"));
            options.findChild<QCheckBox*>(QStringLiteral("rawSaveLossy"))->setChecked(true);
            return true;
        },
        false, &status, &rawDialogs));
    QCOMPARE(window_->openDocumentAtPathOutcome(path, true),
             PicturaMainWindow::OpenOutcome::Cancelled);
    const QByteArray written = readFile(dir.filePath(QStringLiteral("lossy.dng")));
    QVERIFY2(written.startsWith(QByteArray("II*\0", 4)), qPrintable(status));
    QCOMPARE(imageCompression(written), 34892);
}

namespace picturaQtTest_RawOpenTest {
int main(int argc, char* argv[])
{
    return pictura::test::shardedMain<RawOpenTest>(argc, argv);
}
PICTURA_QT_TEST_REGISTER(RawOpenTest)
}
#include "tst_raw_open.moc"
