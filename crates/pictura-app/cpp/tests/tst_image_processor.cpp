#include "commands.h"
#include "frame.h"
#include "image_processor_dialog.h"
#include "image_processor_profile_dialog.h"
#include "api/engine_bridge.h"
#include "pictura_raw_dialog.h"
#include "panels/actions_engine_bridge.h"
#include "panels/actions_panel.h"
#include "acr/acr_controls.h"
#include "acr/acr_settings.h"
#include "import_save_coordinator.h"
#include "raw_fixture.h"
#include "qt_test_support.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QJsonObject>
#include <QtCore/QJsonDocument>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QColorSpace>
#include <QtGui/QImage>
#include <QtTest/QtTest>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>

using namespace pictura;

class ImageProcessorTest : public QObject {
    Q_OBJECT
private slots:
    void controlsAndRawBoundary();
    void settingsRoundTrip();
    void firstProfileChoices();
    void rawPreviewCannotWriteSettings();
    void firstRawSettingsStayTransient_data();
    void firstRawSettingsStayTransient();
    void openDocumentsAndActionUseScratchCopies_data();
    void openDocumentsAndActionUseScratchCopies();
    void jpegFolderWritesSelectedFormats_data();
    void jpegFolderWritesSelectedFormats();
    void emptySetAndInvalidSettings();
};

void ImageProcessorTest::controlsAndRawBoundary()
{
    ImageProcessorDialog dialog;
    QVERIFY(dialog.findChild<QComboBox*>("processorSource"));
    QVERIFY(dialog.findChild<QLineEdit*>("processorSourceFolder"));
    QVERIFY(dialog.findChild<QLineEdit*>("processorDestination"));
    for (const char* name : {"processorJpeg", "processorPsd", "processorTiff", "processorAction", "processorIcc"})
        QVERIFY(dialog.findChild<QCheckBox*>(name));
    auto* raw = dialog.findChild<QCheckBox*>("processorRawSettings");
    QVERIFY(raw);
    QVERIFY(!raw->isEnabled());
    dialog.findChild<QComboBox*>("processorSource")->setCurrentIndex(1);
    QVERIFY(raw->isEnabled());
    auto* buttons = dialog.findChild<QDialogButtonBox*>();
    QVERIFY(buttons);
    QVERIFY(!buttons->button(QDialogButtonBox::Ok)->isEnabled());
}

void ImageProcessorTest::settingsRoundTrip()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    ImageProcessorDialog original;
    original.setActionLibrary({{"Set", {"Rotate"}}});
    original.findChild<QComboBox*>("processorSource")->setCurrentIndex(1);
    original.findChild<QLineEdit*>("processorSourceFolder")->setText("/tmp/source");
    original.findChild<QLineEdit*>("processorDestination")->setText("/tmp/output");
    original.findChild<QCheckBox*>("processorJpeg")->setChecked(true);
    original.findChild<QCheckBox*>("processorIcc")->setChecked(true);
    original.findChild<QCheckBox*>("processorAction")->setChecked(true);
    original.findChild<QComboBox*>("processorSet")->setCurrentText("Set");
    original.findChild<QComboBox*>("processorActionName")->setCurrentText("Rotate");
    original.findChild<QCheckBox*>("processorJpegResize")->setChecked(true);
    original.findChild<QSpinBox*>("processorJpegWidth")->setValue(800);
    original.findChild<QSpinBox*>("processorQuality")->setValue(3);
    const auto fixture = QJsonDocument::fromJson(R"JSON({
        "version":1,"source":1,"set":"Set","action":"Rotate",
        "processorSourceFolder":"/tmp/source","processorDestination":"/tmp/output",
        "processorCopyright":"Notice","processorJpeg":true,"processorPsd":true,
        "processorTiff":false,"processorJpegResize":true,"processorPsdResize":false,
        "processorTiffResize":false,"processorSrgb":true,"processorCompatibility":true,
        "processorLzw":false,"processorAction":true,"processorIcc":true,"processorRawSettings":true,
        "processorQuality":3,"processorJpegWidth":800,"processorJpegHeight":400,
        "processorPsdWidth":600,"processorPsdHeight":300,
        "processorTiffWidth":1,"processorTiffHeight":1
    })JSON").object();
    QVERIFY(original.setSettings(fixture));
    const QJsonObject expected = original.settings();
    QCOMPARE(expected, fixture);
    const QString path = directory.filePath("settings.json");
    QVERIFY(original.saveSettings(path));
    ImageProcessorDialog restored;
    restored.setActionLibrary({{"Set", {"Rotate"}}});
    QVERIFY(restored.loadSettings(path));
    QCOMPARE(restored.settings(), expected);
    QCOMPARE(restored.findChild<QComboBox*>("processorSet")->currentText(), QStringLiteral("Set"));
    QCOMPARE(restored.findChild<QComboBox*>("processorActionName")->currentText(), QStringLiteral("Rotate"));
    QVERIFY(!restored.loadSettings(directory.filePath("missing.json")));
    QCOMPARE(restored.settings(), expected);
}


void ImageProcessorTest::emptySetAndInvalidSettings()
{
    ImageProcessorDialog dialog;
    dialog.setActionLibrary({{"Empty", {}}});
    const QJsonObject initial = dialog.settings();
    QCOMPARE(initial.value("set").toString(), QStringLiteral("Empty"));
    QCOMPARE(initial.value("action").toString(), QString());
    QVERIFY(dialog.setSettings(initial));
    QCOMPARE(dialog.settings(), initial);
    dialog.setActionLibrary({{"Set", {"Rotate"}}});
    QJsonObject noAction = dialog.settings();
    noAction["action"] = QString();
    noAction["processorAction"] = false;
    QVERIFY(dialog.setSettings(noAction));
    QCOMPARE(dialog.settings(), noAction);
    QJsonObject wrong = noAction;
    wrong["processorIcc"] = "yes";
    QVERIFY(!dialog.setSettings(wrong));
    QCOMPARE(dialog.settings(), noAction);
    wrong = noAction;
    wrong["processorQuality"] = 13;
    QVERIFY(!dialog.setSettings(wrong));
    QCOMPARE(dialog.settings(), noAction);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QFile file(directory.filePath("bad.json"));
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write("{broken") > 0);
    file.close();
    QVERIFY(!dialog.loadSettings(file.fileName()));
    QCOMPARE(dialog.settings(), noAction);
    QFile oversized(directory.filePath("large.json"));
    QVERIFY(oversized.open(QIODevice::WriteOnly));
    QCOMPARE(oversized.write(QByteArray(1024 * 1024 + 1, ' ')), qint64(1024 * 1024 + 1));
    oversized.close();
    QVERIFY(!dialog.loadSettings(oversized.fileName()));
    QCOMPARE(dialog.settings(), noAction);
}


void ImageProcessorTest::firstProfileChoices()
{
    ImageProcessorProfileDialog dialog;
    auto* choice = dialog.findChild<QComboBox*>("processorFirstProfile");
    QVERIFY(choice);
    QCOMPARE(choice->count(), 3);
    QCOMPARE(choice->itemData(0).toString(), QStringLiteral("srgb"));
    QCOMPARE(choice->itemData(1).toString(), QStringLiteral("adobe-rgb"));
    QCOMPARE(choice->itemData(2).toString(), QStringLiteral("prophoto-rgb"));
    choice->setCurrentIndex(1);
    QCOMPARE(dialog.profileId(), QStringLiteral("adobe-rgb"));
}

void ImageProcessorTest::rawPreviewCannotWriteSettings()
{
    PictureView scratch;
    PicturaRawDialog preview(&scratch, AcrAsShot{5500, 0}, {}, nullptr,
                             {}, {}, PicturaRawDialog::RawOpenUse::ProcessorSettings);
    QVERIFY(!preview.findChild<QPushButton*>(QStringLiteral("rawDoneButton")));
    QVERIFY(!preview.findChild<QPushButton*>(QStringLiteral("rawSaveImageButton")));
    auto* buttons = preview.findChild<QDialogButtonBox*>();
    QVERIFY(buttons);
    QVERIFY(buttons->button(QDialogButtonBox::Ok));
    QVERIFY(buttons->button(QDialogButtonBox::Cancel));
}

void ImageProcessorTest::jpegFolderWritesSelectedFormats_data()
{
    QTest::addColumn<bool>("chooseProfile");
    QTest::newRow("ordinary") << false;
    QTest::newRow("first-file profile only") << true;
}

void ImageProcessorTest::jpegFolderWritesSelectedFormats()
{
    QFETCH(bool, chooseProfile);
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QDir paths(directory.path());
    QVERIFY(paths.mkdir(QStringLiteral("source")));
    QVERIFY(paths.mkdir(QStringLiteral("destination")));
    QImage input(4, 3, QImage::Format_RGB32);
    input.fill(Qt::red);
    input.setColorSpace(QColorSpace::SRgb);
    const auto source = paths.filePath(QStringLiteral("source/photo.jpg"));
    QVERIFY(input.save(source));
    const auto destination = paths.filePath(QStringLiteral("destination"));

    bool opened = false;
    QJsonObject chosenSettings;
    bool profileOpened = false;
    QString unexpectedWarning;
    QTimer watcher;
    watcher.setInterval(50);
    connect(&watcher, &QTimer::timeout, frame.get(), [&] {
        if (auto* warning = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            unexpectedWarning = warning->text();
            warning->accept();
        } else if (auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget())) {
            if (auto* profile = dialog->findChild<QComboBox*>(QStringLiteral("processorFirstProfile"))) {
                profileOpened = true;
                profile->setCurrentIndex(profile->findData(QStringLiteral("adobe-rgb")));
                dialog->accept();
            }
        }
    });
    watcher.start();
    QTimer::singleShot(0, &watcher, [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog || dialog->objectName() != QLatin1String("imageProcessorDialog")) return;
        auto* mode = dialog->findChild<QComboBox*>(QStringLiteral("processorSource"));
        auto* folder = dialog->findChild<QLineEdit*>(QStringLiteral("processorSourceFolder"));
        auto* output = dialog->findChild<QLineEdit*>(QStringLiteral("processorDestination"));
        auto* buttons = dialog->findChild<QDialogButtonBox*>();
        auto* jpeg = dialog->findChild<QCheckBox*>(QStringLiteral("processorJpeg"));
        auto* psd = dialog->findChild<QCheckBox*>(QStringLiteral("processorPsd"));
        auto* tiff = dialog->findChild<QCheckBox*>(QStringLiteral("processorTiff"));
        auto* first = dialog->findChild<QCheckBox*>(QStringLiteral("processorRawSettings"));
        auto* icc = dialog->findChild<QCheckBox*>(QStringLiteral("processorIcc"));
        if (!mode || !folder || !output || !buttons || !jpeg || !psd || !tiff || !first || !icc) {
            dialog->reject();
            return;
        }
        opened = true;
        mode->setCurrentIndex(1);
        folder->setText(paths.filePath(QStringLiteral("source")));
        output->setText(destination);
        first->setChecked(chooseProfile);
        icc->setChecked(chooseProfile);
        for (auto* format : {jpeg, psd, tiff}) format->setChecked(true);
        if (auto* processor = dynamic_cast<ImageProcessorDialog*>(dialog)) {
            chosenSettings = processor->settings();
        }
        buttons->button(QDialogButtonBox::Ok)->click();
        if (dialog->isVisible()) dialog->reject();
    });
    QVERIFY(frame->registry()->dispatch(QStringLiteral("file.scripts.image.processor")));
    QVERIFY(opened);
    QCOMPARE(profileOpened, chooseProfile);
    QVERIFY2(unexpectedWarning.isEmpty(), qPrintable(unexpectedWarning));
    QCOMPARE(frame->documentCount(), 0);
    for (const auto& output : {
             "JPEG/photo.jpg", "PSD/photo.psd", "TIFF/photo.tif"}) {
        QVERIFY2(QFile::exists(QDir(destination).filePath(QString::fromLatin1(output))), output);
    }
    const QImage jpeg(QDir(destination).filePath(QStringLiteral("JPEG/photo.jpg")));
    QCOMPARE(jpeg.size(), input.size());
    QVERIFY(jpeg.pixelColor(0, 0).red() > 175);
    if (chooseProfile) {
        QCOMPARE(jpeg.colorSpace().primaries(), QColorSpace::Primaries::AdobeRgb);
        return;
    }

    auto* panel = frame->actionsPanel();
    QVERIFY(panel);
    auto* engine = dynamic_cast<ActionsEngineBridge*>(panel->engineForTest());
    QVERIFY(engine);
    QVERIFY(!chosenSettings.isEmpty());
    QVERIFY(paths.mkdir(QStringLiteral("programmatic")));
    const auto directOutput = paths.filePath(QStringLiteral("programmatic"));
    chosenSettings[QStringLiteral("processorDestination")] = directOutput;
    const auto json = QString::fromUtf8(QJsonDocument(chosenSettings).toJson(QJsonDocument::Compact));
    QVERIFY(engine->validateImageProcessor(json).isEmpty());
    QVERIFY(engine->startImageProcessor(json, 0, {}, {}));
    QTRY_VERIFY_WITH_TIMEOUT(!engine->imageProcessorRunning(), 10000);
    const auto report = QJsonDocument::fromJson(engine->finishImageProcessor().toUtf8()).object();
    QVERIFY2(report.value(QStringLiteral("ok")).toBool(),
             qPrintable(report.value(QStringLiteral("error")).toString()));
    for (const auto& output : {"JPEG/photo.jpg", "TIFF/photo.tif"}) {
        const auto relative = QString::fromLatin1(output);
        const QImage fromMenu(QDir(destination).filePath(relative));
        const QImage direct(QDir(directOutput).filePath(relative));
        QVERIFY(!direct.isNull());
        QCOMPARE(direct, fromMenu);
        QCOMPARE(direct.colorSpace(), fromMenu.colorSpace());
    }
    PictureView fromMenu;
    PictureView direct;
    const auto psdPath = QStringLiteral("PSD/photo.psd");
    QVERIFY(fromMenu.open(QDir(destination).filePath(psdPath)));
    QVERIFY(direct.open(QDir(directOutput).filePath(psdPath)));
    QCOMPARE(direct.document_width(), fromMenu.document_width());
    QCOMPARE(direct.document_height(), fromMenu.document_height());
    QCOMPARE(direct.composite_argb(0, 0), fromMenu.composite_argb(0, 0));

    QVERIFY(paths.mkdir(QStringLiteral("invalid-profile")));
    const auto invalidOutput = paths.filePath(QStringLiteral("invalid-profile"));
    chosenSettings[QStringLiteral("processorDestination")] = invalidOutput;
    chosenSettings[QStringLiteral("processorRawSettings")] = true;
    const auto invalidJson = QString::fromUtf8(QJsonDocument(chosenSettings).toJson(QJsonDocument::Compact));
    QVERIFY(!engine->startImageProcessor(invalidJson, 0, {}, QStringLiteral("unavailable")));
    QVERIFY(engine->lastError().contains(QStringLiteral("profile"), Qt::CaseInsensitive));
    QVERIFY(QDir(invalidOutput).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).isEmpty());
}

void ImageProcessorTest::firstRawSettingsStayTransient_data()
{
    QTest::addColumn<bool>("cancelPreview");
    QTest::newRow("accept") << false;
    QTest::newRow("cancel") << true;
}

void ImageProcessorTest::firstRawSettingsStayTransient()
{
    QFETCH(bool, cancelPreview);
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    auto* coordinator = frame->findChild<ImportSaveCoordinator*>();
    QVERIFY(coordinator);
    coordinator->setRawSettingsStore(1);
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QDir paths(directory.path());
    QVERIFY(paths.mkdir(QStringLiteral("source")));
    QVERIFY(paths.mkdir(QStringLiteral("destination")));
    const auto source = paths.filePath(QStringLiteral("source"));
    const auto destination = paths.filePath(QStringLiteral("destination"));
    const auto raw = pictura::test::rawDng(16, 12, true);
    const QByteArray firstRecord =
        "<rdf:Description xmlns:rdf='http://www.w3.org/1999/02/22-rdf-syntax-ns#' "
        "xmlns:crs='http://ns.adobe.com/camera-raw-settings/1.0/' crs:Exposure2012='0.00'/>";
    const auto secondRecord = QByteArray(firstRecord).replace("0.00", "2.00");
    auto write = [](const QString& path, const QByteArray& contents) {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && file.write(contents) == contents.size();
    };
    auto read = [](const QString& path) {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
    };
    QVERIFY(write(QDir(source).filePath(QStringLiteral("a.dng")), raw));
    QVERIFY(write(QDir(source).filePath(QStringLiteral("b.dng")), raw));
    QVERIFY(write(QDir(source).filePath(QStringLiteral("a.xmp")), firstRecord));
    QVERIFY(write(QDir(source).filePath(QStringLiteral("b.xmp")), secondRecord));
    QImage ordinary(4, 3, QImage::Format_RGB32);
    ordinary.fill(QColor(160, 70, 30));
    ordinary.setColorSpace(QColorSpace::SRgb);
    QVERIFY(ordinary.save(QDir(source).filePath(QStringLiteral("later.jpg"))));

    bool reuseFirst = false;
    QString currentOutput;
    bool optionsOpened = false;
    bool rawOpened = false;
    bool profileOpened = false;
    QString unexpectedWarning;
    QTimer driver;
    driver.setInterval(10);
    connect(&driver, &QTimer::timeout, frame.get(), [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) return;
        if (auto* message = qobject_cast<QMessageBox*>(dialog)) {
            unexpectedWarning = message->text();
            message->accept();
            return;
        }
        if (dialog->objectName() == QLatin1String("imageProcessorDialog") && !optionsOpened) {
            optionsOpened = true;
            auto* mode = dialog->findChild<QComboBox*>(QStringLiteral("processorSource"));
            auto* folder = dialog->findChild<QLineEdit*>(QStringLiteral("processorSourceFolder"));
            auto* output = dialog->findChild<QLineEdit*>(QStringLiteral("processorDestination"));
            auto* reuse = dialog->findChild<QCheckBox*>(QStringLiteral("processorRawSettings"));
            auto* jpeg = dialog->findChild<QCheckBox*>(QStringLiteral("processorJpeg"));
            auto* includeIcc = dialog->findChild<QCheckBox*>(QStringLiteral("processorIcc"));
            auto* buttons = dialog->findChild<QDialogButtonBox*>();
            if (!mode || !folder || !output || !reuse || !jpeg || !includeIcc || !buttons) {
                dialog->reject();
                return;
            }
            mode->setCurrentIndex(1);
            folder->setText(source);
            output->setText(currentOutput);
            reuse->setChecked(reuseFirst);
            jpeg->setChecked(true);
            includeIcc->setChecked(true);
            buttons->button(QDialogButtonBox::Ok)->click();
            if (dialog->isVisible()) dialog->reject();
        } else if (dialog->objectName() == QLatin1String("picturaRawDialog")) {
            if (rawOpened) {
                dialog->reject();
                return;
            }
            rawOpened = true;
            auto* exposure = dialog->findChild<AcrSlider*>(QString::fromLatin1(acr::Exposure));
            if (!exposure || cancelPreview) {
                dialog->reject();
                return;
            }
            exposure->setValue(1.0);
            emit exposure->valueChanged();
            dialog->accept();
        } else if (!profileOpened) {
            if (auto* profile = dialog->findChild<QComboBox*>(QStringLiteral("processorFirstProfile"))) {
                profileOpened = true;
                profile->setCurrentIndex(profile->findData(QStringLiteral("adobe-rgb")));
                dialog->accept();
            }
        }
    });
    driver.start();
    QImage baseline;
    if (!cancelPreview) {
        QVERIFY(paths.mkdir(QStringLiteral("baseline")));
        currentOutput = paths.filePath(QStringLiteral("baseline"));
        QVERIFY(frame->registry()->dispatch(QStringLiteral("file.scripts.image.processor")));
        QVERIFY(optionsOpened);
        QVERIFY(!rawOpened);
        QVERIFY(!profileOpened);
        QVERIFY2(unexpectedWarning.isEmpty(), qPrintable(unexpectedWarning));
        baseline = QImage(QDir(currentOutput).filePath(QStringLiteral("JPEG/a.jpg")));
        QVERIFY(!baseline.isNull());
    }
    optionsOpened = false;
    reuseFirst = true;
    currentOutput = destination;
    QVERIFY(frame->registry()->dispatch(QStringLiteral("file.scripts.image.processor")));
    QVERIFY(optionsOpened);
    QVERIFY(rawOpened);
    QCOMPARE(profileOpened, !cancelPreview);
    QVERIFY2(unexpectedWarning.isEmpty(), qPrintable(unexpectedWarning));
    QCOMPARE(frame->documentCount(), 0);
    QCOMPARE(read(QDir(source).filePath(QStringLiteral("a.xmp"))), firstRecord);
    QCOMPARE(read(QDir(source).filePath(QStringLiteral("b.xmp"))), secondRecord);
    QCOMPARE(read(QDir(source).filePath(QStringLiteral("a.dng"))), raw);
    QCOMPARE(read(QDir(source).filePath(QStringLiteral("b.dng"))), raw);
    const auto first = read(QDir(destination).filePath(QStringLiteral("JPEG/a.jpg")));
    const auto second = read(QDir(destination).filePath(QStringLiteral("JPEG/b.jpg")));
    QCOMPARE(first.isEmpty(), cancelPreview);
    QCOMPARE(second.isEmpty(), cancelPreview);
    if (!cancelPreview) {
        const auto firstImage = QImage::fromData(first);
        const auto secondImage = QImage::fromData(second);
        QVERIFY(!firstImage.isNull());
        QCOMPARE(firstImage, secondImage);
        QVERIFY(firstImage != baseline);
        const QImage ordinaryResult(QDir(destination).filePath(QStringLiteral("JPEG/later.jpg")));
        QVERIFY(!ordinaryResult.isNull());
        QCOMPARE(ordinaryResult.colorSpace().primaries(), QColorSpace::Primaries::AdobeRgb);
    }
}

void ImageProcessorTest::openDocumentsAndActionUseScratchCopies_data()
{
    QTest::addColumn<bool>("runAction");
    QTest::addColumn<bool>("unsafeAction");
    QTest::newRow("edited open documents") << false << false;
    QTest::newRow("rotate scratch copies") << true << false;
    QTest::newRow("refuse a document switch") << true << true;
}

void ImageProcessorTest::openDocumentsAndActionUseScratchCopies()
{
    QFETCH(bool, runAction);
    QFETCH(bool, unsafeAction);
    pictura::test::ScopedStateHome state;
    auto frame = pictura::test::makeMainWindow();
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    QDir paths(directory.path());
    QVERIFY(paths.mkdir(QStringLiteral("destination")));
    QList<PictureView*> sources;
    const QList<QSize> sizes{QSize(16, 12), QSize(12, 8)};
    const QStringList names{QStringLiteral("a"), QStringLiteral("b")};
    for (qsizetype i = 0; i < sizes.size(); ++i) {
        QImage fixture(sizes[i], QImage::Format_RGB32);
        fixture.fill(Qt::white);
        const auto source = paths.filePath(names[i] + QStringLiteral(".jpg"));
        QVERIFY(fixture.save(source));
        auto* view = new PictureView(frame.get());
        QVERIFY(view->open_image(source));
        frame->addDocument(view, source);
        sources.append(view);
    }
    auto* edited = sources.front();
    edited->set_active_layer(QStringLiteral("0"));
    QVERIFY(edited->begin_paint(0xffff0000u, 0xffffffffu, 8, 100, 100, 0, 100, 100, 25,
                                QStringLiteral("normal"), false, false));
    QVERIFY(edited->paint_dab(8.0, 6.0, 1.0));
    QVERIFY(edited->end_paint());
    const auto pixel = edited->composite_argb(8, 6);
    const int history = edited->history_count();
    const bool dirty = frame->isDocumentDirty(0);
    QVERIFY(QColor::fromRgba(pixel).red() > 200 && QColor::fromRgba(pixel).green() < 40);

    if (runAction) {
        auto* panel = frame->actionsPanel();
        QVERIFY(panel);
        auto* engine = panel->engineForTest();
        QVERIFY(engine);
        const auto set = engine->createSet(QStringLiteral("Processor Test"));
        QVERIFY(!set.isEmpty());
        const auto action = engine->createAction(set, QStringLiteral("Rotate"), 0, false, false, 0);
        QVERIFY(!action.isEmpty());
        QVERIFY(engine->startRecording(action, -1));
        engine->recordCommand(unsafeAction ? QStringLiteral("file.open")
                                           : QStringLiteral("image.rotate90cw"), {});
        engine->stopRecording();
    }

    bool opened = false;
    QString unexpectedWarning;
    QTimer driver;
    driver.setInterval(10);
    connect(&driver, &QTimer::timeout, frame.get(), [&] {
        auto* dialog = qobject_cast<QDialog*>(QApplication::activeModalWidget());
        if (!dialog) return;
        if (auto* message = qobject_cast<QMessageBox*>(dialog)) {
            unexpectedWarning = message->text();
            message->accept();
            return;
        }
        if (opened || dialog->objectName() != QLatin1String("imageProcessorDialog")) return;
        opened = true;
        auto* destination = dialog->findChild<QLineEdit*>(QStringLiteral("processorDestination"));
        auto* jpeg = dialog->findChild<QCheckBox*>(QStringLiteral("processorJpeg"));
        auto* action = dialog->findChild<QCheckBox*>(QStringLiteral("processorAction"));
        auto* set = dialog->findChild<QComboBox*>(QStringLiteral("processorSet"));
        auto* actionName = dialog->findChild<QComboBox*>(QStringLiteral("processorActionName"));
        auto* buttons = dialog->findChild<QDialogButtonBox*>();
        if (!destination || !jpeg || !action || !set || !actionName || !buttons) {
            dialog->reject();
            return;
        }
        destination->setText(paths.filePath(QStringLiteral("destination")));
        jpeg->setChecked(true);
        if (runAction) {
            action->setChecked(true);
            set->setCurrentText(QStringLiteral("Processor Test"));
            actionName->setCurrentText(QStringLiteral("Rotate"));
        }
        QTimer::singleShot(0, dialog, [&] {
            if (auto* message = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
                unexpectedWarning = message->text();
                message->accept();
            }
        });
        buttons->button(QDialogButtonBox::Ok)->click();
        if (dialog->isVisible()) dialog->reject();
    });
    driver.start();
    QVERIFY(frame->registry()->dispatch(QStringLiteral("file.scripts.image.processor")));
    QVERIFY(opened);
    if (unsafeAction) {
        QVERIFY2(unexpectedWarning.contains(QStringLiteral("file.open")), qPrintable(unexpectedWarning));
        QVERIFY(!QDir(paths.filePath(QStringLiteral("destination/JPEG"))).exists());
    } else {
        QVERIFY2(unexpectedWarning.isEmpty(), qPrintable(unexpectedWarning));
    }
    QCOMPARE(frame->documentCount(), sources.size());
    QCOMPARE(frame->viewAt(0), edited);
    QCOMPARE(edited->history_count(), history);
    QCOMPARE(edited->composite_argb(8, 6), pixel);
    QCOMPARE(frame->isDocumentDirty(0), dirty);
    if (unsafeAction) return;
    for (qsizetype i = 0; i < sizes.size(); ++i) {
        const auto path = paths.filePath(QStringLiteral("destination/JPEG/") + names[i] + QStringLiteral(".jpg"));
        const QImage output(path);
        QVERIFY2(!output.isNull(), qPrintable(path));
        QCOMPARE(output.size(), runAction ? sizes[i].transposed() : sizes[i]);
        if (i == 0) {
            const auto colored = output.pixelColor(output.width() / 2, output.height() / 2);
            QVERIFY(colored.red() > 200 && colored.green() < 60);
        }
    }
}

PICTURA_QT_TEST_MAIN(ImageProcessorTest)
#include "tst_image_processor.moc"
