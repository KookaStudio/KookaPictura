#include <QtTest/QtTest>
#include "acr/acr_library_panels.h"
#include "acr/acr_preview_pane.h"
#include <QLineEdit>
#include "api/document_bridge.h"
#include "frame.h"
#include "dialogs.h"
#include "import_save_coordinator.h"
#include "pictura_raw_dialog.h"
#include "qt_test_support.h"
#include "raw_fixture.h"
#include "raw_save_options_dialog.h"
#include "raw_workflow.h"
#include <algorithm>
#include <QBuffer>
#include <QCryptographicHash>
#include <QDoubleSpinBox>
#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFile>
#include <QDir>
#include <QImage>
#include <QListWidget>
#include <QLabel>
#include <QJsonDocument>
#include <QMenu>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTemporaryDir>

using namespace pictura;

class RawFileWorkflowTest : public QObject {
    Q_OBJECT
    test::ScopedStateHome home_;
    QTemporaryDir dir_;
    QString fixture(const QString& name, const QByteArray& bytes)
    {
        QFile f(dir_.filePath(name));
        if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size())
            return { };
        return f.fileName();
    }
    QByteArray originalDataHome_ = qgetenv("XDG_DATA_HOME");
private slots:
    void initTestCase()
    {
        QVERIFY(dir_.isValid());
        qputenv("XDG_DATA_HOME", dir_.path().toUtf8());
    }
    void cleanupTestCase()
    {
        if (originalDataHome_.isNull())
            qunsetenv("XDG_DATA_HOME");
        else
            qputenv("XDG_DATA_HOME", originalDataHome_);
    }
    void init()
    {
        QVERIFY(home_.isValid());
        QVERIFY(dir_.isValid());
        rawPreferences().remove(QStringLiteral("PicturaRaw"));
    }
    void openCopy()
    {
        auto frame = test::makeMainWindow();
        frame->findChild<ImportSaveCoordinator*>()->setRawSettingsStore(1);
        for (bool dng : { false, true }) {
            const auto bytes = dng ? test::rawDng(16, 12, true) : test::rawOrf(16, 12);
            const auto path = fixture(dng ? QStringLiteral("copy.dng") : QStringLiteral("copy.orf"), bytes);
            frame->setImportDialogDriverForTest([](QDialog& d) {
                auto* dialog = qobject_cast<PicturaRawDialog*>(&d);
                if (!dialog)
                    return false;
                dialog->findChild<AcrPresetsPanel*>()->applyPreset(QStringLiteral("Punch"));
                QTest::mouseClick(dialog->findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok),
                    Qt::LeftButton, Qt::AltModifier);
                return dialog->openCopy();
            });
            QCOMPARE(frame->openDocumentAtPathOutcome(path, true), PicturaMainWindow::OpenOutcome::Opened);
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QCOMPARE(f.readAll(), bytes);
            QVERIFY(!QFileInfo::exists(dir_.filePath("copy.xmp")));
            QVERIFY(QDir(dir_.filePath("kooka-pictura/Camera Raw")).entryList({ "*.xmp" }, QDir::Files).isEmpty());
            frame->closeDocument(0, false);
        }
    }
    void primaryActions()
    {
        rawPreferences().setValue(QStringLiteral("PicturaRaw/object"), true);
        PictureView view;
        PicturaRawDialog d(&view, AcrAsShot { 5000, 0 }, { });
        auto* button = d.findChild<QDialogButtonBox*>()->button(QDialogButtonBox::Ok);
        QCOMPARE(button->text(), QStringLiteral("Open Object"));
        QTest::keyPress(&d, Qt::Key_Shift);
        QCOMPARE(button->text(), QStringLiteral("Open Image"));
        QTest::keyRelease(&d, Qt::Key_Shift);
        d.findChild<QPushButton*>(QStringLiteral("rawDoneButton"))->click();
        QVERIFY(d.takeSaveOnlyRequest());
        d.reject();
        QVERIFY(!d.takeSaveOnlyRequest());
    }
    void objectRestrictions()
    {
        rawPreferences().setValue("PicturaRaw/object", true);
        for (const QJsonObject& option : QList<QJsonObject> {
                 { { "profile", "custom.icc" } }, { { "width", 32 }, { "height", 24 } },
                 { { "target", 1 } }, { { "enhance", true } } }) {
            rawPreferences().setValue("PicturaRaw/workflow", QJsonDocument(option).toJson());
            PicturaRawDialog d(nullptr, AcrAsShot { 5000, 0 }, { });
            d.accept();
            QCOMPARE(d.result(), int(QDialog::Rejected));
            QVERIFY(d.findChild<QLabel*>("rawSaveStatus")->text().contains("Open Object"));
        }
        rawPreferences().remove("PicturaRaw/workflow");
        PicturaRawDialog d(nullptr, AcrAsShot { 5000, 0 }, { });
        const auto raw = fixture("object.orf", test::rawOrf(16, 12));
        d.addRawFiles({ raw, fixture("object.tif", test::rgbTiff(16, 12, false)) });
        auto* files = d.findChild<QListWidget*>("rawFilmstrip");
        files->selectAll();
        d.accept();
        QCOMPARE(d.result(), int(QDialog::Rejected));
        files->item(1)->setSelected(false);
        QCOMPARE(d.selectedRawPaths(), QStringList { raw });
        QVERIFY(d.findChild<QPushButton*>("rawWorkflow")->text().contains("8 bit"));
        d.accept();
        QCOMPARE(d.result(), int(QDialog::Accepted));
        QVERIFY(d.openAsObject());
    }
    void printResolution()
    {
        RawWorkflowDialog d({ });
        d.findChild<QSpinBox*>(QStringLiteral("rawPpi"))->setValue(300);
        const auto o = d.options();
        QCOMPARE(o.value("ppi").toInt(), 300);
        QCOMPARE(o.value("width").toInt(), 0);
        QCOMPARE(o.value("height").toInt(), 0);
    }
    void nativeOutput()
    {
        RawWorkflowDialog d({ });
        d.findChild<QComboBox*>(QStringLiteral("rawDepth"))->setCurrentText(QStringLiteral("8"));
        d.findChild<QSpinBox*>(QStringLiteral("rawWidth"))->setValue(64);
        d.findChild<QSpinBox*>(QStringLiteral("rawHeight"))->setValue(32);
        QCOMPARE(d.options().value("depth").toInt(), 8);
        QCOMPARE(d.options().value("width").toInt(), 64);
        QCOMPARE(d.options().value("height").toInt(), 32);
    }
    void outputSharpening()
    {
        RawWorkflowDialog d({ });
        auto* target = d.findChild<QComboBox*>(QStringLiteral("rawTarget"));
        auto* amount = d.findChild<QComboBox*>(QStringLiteral("rawAmount"));
        QVERIFY(!amount->isEnabled());
        for (int i = 1; i <= 3; ++i) {
            target->setCurrentIndex(i);
            QVERIFY(amount->isEnabled());
            amount->setCurrentIndex(i - 1);
            QCOMPARE(d.options().value("target").toInt(), i);
            QCOMPARE(d.options().value("amount").toInt(), i);
        }
    }
    void profileAndEnhance()
    {
        RawWorkflowDialog d({ });
        d.findChild<QComboBox*>(QStringLiteral("rawProfile"))->setEditText(QStringLiteral("/tmp/custom.icc"));
        auto* box = d.findChild<QCheckBox*>(QStringLiteral("rawEnhance"));
        QVERIFY(box->text().contains(QStringLiteral("approximation")));
        box->click();
        QCOMPARE(d.options().value("profile").toString(), QStringLiteral("/tmp/custom.icc"));
        QVERIFY(d.options().value("enhance").toBool());
    }
    void restrictSnapshots()
    {
        PicturaRawDialog filter(nullptr, QString(), { }), raw(nullptr, AcrAsShot { 5000, 0 }, { });
        QVERIFY(!filter.findChild<AcrSnapshotsPanel*>());
        QVERIFY(raw.findChild<AcrSnapshotsPanel*>());
        QVERIFY(!filter.findChild<QPushButton*>(QStringLiteral("rawWorkflow")));
    }
    void saveFormats()
    {
        RawSaveOptionsDialog d(dir_.filePath(QStringLiteral("output.dng")));
        auto* format = d.findChild<QComboBox*>(QStringLiteral("rawFormat"));
        for (const auto& ext : QStringList { "dng", "jpg", "tif", "psd" }) {
            format->setCurrentIndex(format->findData(ext));
            QCOMPARE(QFileInfo(d.targetPath()).suffix(), ext);
            QCOMPARE(d.findChild<QCheckBox*>(QStringLiteral("rawSaveLossy"))->isEnabled(), ext == "dng");
        }
    }
    void batchSafety()
    {
        RawSaveOptionsDialog d(dir_.filePath(QStringLiteral("output.dng")), nullptr, 3);
        d.findChild<QSpinBox*>(QStringLiteral("rawSequence"))->setValue(7);
        QVERIFY(d.targetPath(0).endsWith("output-007.dng"));
        QVERIFY(d.targetPath(2).endsWith("output-009.dng"));
        const auto source = fixture("output-008.dng", "source");
        QVERIFY(!d.safeTargets({ source }));
        const auto unrelated = dir_.filePath("input.dng");
        QVERIFY(d.safeTargets({ unrelated }));
        QVERIFY(!d.safeTargets({ d.targetPath(0) }));
        QVERIFY(QFile::link(source, d.targetPath(0)));
        QVERIFY(!d.safeTargets({ source }));
        QVERIFY(!d.safeTargets({ unrelated }));
        d.findChild<QLineEdit*>("rawSaveFolder")->clear();
        QVERIFY(d.targetPath(0).isEmpty());
    }
    void sidecarCollision()
    {
        PicturaRawDialog d(nullptr, AcrAsShot { 5000, 0 }, { });
        d.setStorage(1, false);
        d.addRawFiles({ fixture("shared.orf", test::rawOrf(16, 12)),
            fixture("shared.tif", test::rgbTiff(16, 12, false)) });
        d.findChild<QListWidget*>("rawFilmstrip")->selectAll();
        QVERIFY(!d.prepareOutput(true));
        QVERIFY(d.findChild<QLabel*>("rawSaveStatus")->text().contains("shared.xmp"));
        QVERIFY(!QFileInfo::exists(dir_.filePath("shared.xmp")));
    }
    void settingsMenu()
    {
        PicturaRawDialog d(nullptr, AcrAsShot { 5000, 0 }, QStringLiteral("Cr12=4"));
        auto* presets = d.findChild<AcrPresetsPanel*>();
        QVERIFY(presets->applyPreset("Punch"));
        d.findChild<QAction*>("rawImageSettings")->trigger();
        QCOMPARE(d.settingsText(), QStringLiteral("Cr12=4"));
        d.findChild<QAction*>("rawDefaults")->trigger();
        QVERIFY(!d.settingsText().contains("Cr12=4"));
        rawPreferences().setValue("PicturaRaw/previous", "Cr12=31");
        auto* previous = d.findChild<QAction*>("rawPreviousConversion");
        auto* menu = qobject_cast<QMenu*>(previous->parent());
        QVERIFY(menu);
        emit menu->aboutToShow();
        previous->trigger();
        QCOMPARE(d.settingsText(), QStringLiteral("Cr12=31"));
        auto* contrast = d.findChild<AcrSlider*>(QString::fromLatin1(acr::Contrast));
        contrast->setValue(12);
        emit contrast->valueChanged();
        emit menu->aboutToShow();
        QVERIFY(d.findChild<QAction*>("rawCustomSettings")->isChecked());
    }
    void defaultPriority()
    {
        const QMap<QString, QString> info { { "camera", "K" }, { "serial", "A" }, { "iso", "400" } };
        saveRawDefault({ }, 0, "Cr12=1");
        saveRawDefault(info, 1, "Cr12=2");
        saveRawDefault(info, 2, "Cr12=3");
        saveRawDefault(info, 3, "Cr12=4");
        QCOMPARE(rawDefault(info), QStringLiteral("Cr12=4"));
        auto other = info;
        other["iso"] = "800";
        QCOMPARE(rawDefault(other), QStringLiteral("Cr12=3"));
        other["serial"] = "B";
        QCOMPARE(rawDefault(other), QStringLiteral("Cr12=2"));
        QCOMPARE(rawDefault({ }), QStringLiteral("Cr12=1"));
    }
    void presetGroups()
    {
        AcrSettings s;
        s.setInt(acr::Contrast, 18);
        s.setInt(acr::SharpenAmount, 42);
        AcrSettings imported;
        imported.setText(acr::CameraProfile, "Warm");
        imported.setInt("PkPR", 120);
        imported.setBool("LPEn", true);
        imported.setInt("PkLD", 7);
        AcrSettings target;
        copyRawGroups(target, imported, { 0 });
        QCOMPARE(target.textValue(acr::CameraProfile), QStringLiteral("Warm"));
        QCOMPARE(target.intValue("PkPR"), 120);
        QVERIFY(!target.boolValue("LPEn"));
        copyRawGroups(target, imported, { 5 });
        QVERIFY(target.boolValue("LPEn"));
        QCOMPARE(target.intValue("PkLD"), 7);
        AcrPresetsPanel p(&s);
        for (const auto& ext : QStringList { "praw", "xmp" }) {
            const auto path = dir_.filePath("look." + ext);
            QVERIFY(p.savePreset(path, { 0 }));
            s.setInt(acr::Contrast, 0);
            s.setInt(acr::SharpenAmount, 5);
            QVERIFY(p.loadPreset(path));
            QCOMPARE(s.intValue(acr::Contrast), 18);
            QCOMPARE(s.intValue(acr::SharpenAmount), 5);
        }
    }
    void snapshotLifecycle()
    {
        AcrSettings s;
        AcrSnapshotsPanel p(&s);
        p.saveSnapshot("One");
        p.renameSnapshot(0, "Two");
        s.setInt(acr::Contrast, 12);
        p.updateSnapshot(0);
        p.persist("a");
        p.load("b");
        QCOMPARE(p.snapshotCount(), 0);
        p.load("a");
        QCOMPARE(p.listForTest()->item(0)->text(), QStringLiteral("Two"));
        s.clear();
        QVERIFY(p.restoreSnapshot(0));
        QCOMPARE(s.intValue(acr::Contrast), 12);
        p.findChild<QPushButton*>("acrDeleteSnapshot")->click();
        QCOMPARE(p.snapshotCount(), 0);

        auto frame = test::makeMainWindow();
        frame->findChild<ImportSaveCoordinator*>()->setRawSettingsStore(1);
        const auto path = fixture("snapshot.orf", test::rawOrf(16, 12));
        int visits = 0;
        bool restored = false;
        frame->setImportDialogDriverForTest([&](QDialog& dialog) {
            auto* raw = qobject_cast<PicturaRawDialog*>(&dialog);
            if (!raw)
                return false;
            auto* panel = raw->findChild<AcrSnapshotsPanel*>();
            if (++visits == 1) {
                raw->findChild<AcrPresetsPanel*>()->applyPreset("Punch");
                panel->saveSnapshot("Punch");
                raw->findChild<QAction*>("rawImageSettings")->trigger();
                raw->findChild<QPushButton*>("rawDoneButton")->click();
            } else {
                restored = !raw->settingsText().contains("Cr12=25") && panel->snapshotCount() == 1
                    && panel->restoreSnapshot(0) && raw->settingsText().contains("Cr12=25");
            }
            return false;
        });
        for (int i = 0; i < 2; ++i) {
            QCOMPARE(frame->openDocumentAtPathOutcome(path, true), PicturaMainWindow::OpenOutcome::Cancelled);
            QCOMPARE(frame->documentCount(), 0);
        }
        QCOMPARE(visits, 2);
        QVERIFY(restored);
    }
    void embeddedDepth()
    {
        auto frame = test::makeMainWindow();
        const int index = openAsFileFilters().indexOf("Pictura Raw (*.JPG *.JPEG *.JPE *.TIFF *.TIF *.DNG)");
        QVERIFY(index >= 0);
        QImage photo(16, 12, QImage::Format_RGB32);
        photo.fill(QColor(80, 80, 80));
        QImage depth(8, 6, QImage::Format_Grayscale8);
        depth.fill(Qt::white);
        for (int y = 0; y < 3; ++y)
            std::fill_n(depth.scanLine(y), depth.width(), 128);
        QBuffer jpeg, png;
        QVERIFY(jpeg.open(QIODevice::WriteOnly) && photo.save(&jpeg, "JPEG"));
        QVERIFY(png.open(QIODevice::WriteOnly) && depth.save(&png, "PNG"));
        const auto description = QByteArrayLiteral(
            "<rdf:Description xmlns:rdf='http://www.w3.org/1999/02/22-rdf-syntax-ns#' "
            "xmlns:d='http://ns.google.com/photos/1.0/depthmap/' ");
        const auto attributes = description + "d:Mime='image/png' d:Format='RangeInverse' d:Near='1' d:Far='4' ";
        const auto data = "d:Data='" + png.data().toBase64() + "'/>";
        const auto app1 = [](const QByteArray& packet) {
            QByteArray bytes("\xff\xe1", 2);
            bytes.append(char((packet.size() + 2) >> 8)).append(char(packet.size() + 2));
            return bytes + packet;
        };
        const auto main = QByteArrayLiteral("http://ns.adobe.com/xap/1.0/\0");
        const auto tagged = [&](const QByteArray& metadata) {
            auto bytes = jpeg.data();
            bytes.insert(2, metadata);
            return bytes;
        };
        const auto path = fixture("depth.jpg", tagged(app1(main + attributes + data)));
        const auto invalid = fixture("wrong-depth.jpg", tagged(app1(main + attributes + "d:Data='!'/>")));
        const auto packet = description + data;
        const auto id = QCryptographicHash::hash(packet, QCryptographicHash::Md5).toHex().toUpper();
        const auto link = app1(main + attributes + "xmlns:n='http://ns.adobe.com/xmp/note/' n:HasExtendedXMP='" + id + "'/>");
        const auto chunk = [&](int start, int count) {
            auto header = QByteArrayLiteral("http://ns.adobe.com/xmp/extension/\0") + id;
            for (int n : { int(packet.size()), start })
                for (int shift : { 24, 16, 8, 0 })
                    header.append(char(n >> shift));
            return app1(header + packet.mid(start, count));
        };
        const auto extended = fixture("extended-depth.jpg", tagged(link + chunk(80, -1) + chunk(0, 80)));
        const auto plain = fixture("no-depth.jpg", jpeg.data());
        bool seen = false;
        frame->setImportDialogDriverForTest([&](QDialog& dialog) {
            auto* d = qobject_cast<PicturaRawDialog*>(&dialog);
            if (!d)
                return false;
            auto* range = d->findChild<QComboBox*>("acrRangeMask");
            auto* pane = d->findChild<AcrPreviewPane*>();
            auto* files = d->findChild<QListWidget*>("rawFilmstrip");
            const auto enabled = [&] {
                return range->model()->flags(range->model()->index(3, 0)).testFlag(Qt::ItemIsEnabled);
            };
            if (!range || !pane || !files || !enabled())
                return false;
            range->setCurrentIndex(3);
            d->findChild<QDoubleSpinBox*>("acrLocalHigh")->setValue(25);
            d->findChild<QDoubleSpinBox*>("acrLocalExposure")->setValue(1);
            emit pane->graduatedPicked(.5, .5, 1, .5);
            if (d->settingsText().contains("GDepth") || d->settingsText().contains(QString::fromLatin1(png.data().toBase64())))
                return false;
            pane->setSettingsText(d->settingsText());
            if (!QTest::qWaitFor([&] {
                    const auto& frame = pane->image();
                    return frame.size() == photo.size()
                        && frame.pixelColor(1, 2).red() > frame.pixelColor(1, 9).red();
                })) return false;
            const auto image = pane->image();
            if (image.size() != photo.size() || image.pixelColor(1, 2).red() <= image.pixelColor(1, 9).red())
                return false;
            d->addRawFiles({ plain, extended, invalid });
            if (files->count() != 4)
                return false;
            files->setCurrentRow(1);
            if (enabled() || range->currentIndex() == 3)
                return false;
            files->setCurrentRow(2);
            if (!enabled())
                return false;
            files->setCurrentRow(3);
            if (enabled())
                return false;
            files->setCurrentRow(0);
            seen = enabled();
            return false;
        });
        frame->openAsPath(path, index);
        QVERIFY(seen);
    }
    void reviewAndSync()
    {
        auto frame = test::makeMainWindow();
        const auto a = fixture("first.dng", test::rawDng(16, 12, true));
        const auto b = fixture("second.dng", test::rawDng(20, 12, true));
        const auto c = fixture("third.dng", test::rawDng(24, 12, true));
        bool seen = false;
        frame->setImportDialogDriverForTest([&](QDialog& dialog) {
            auto* d = qobject_cast<PicturaRawDialog*>(&dialog);
            if (!d)
                return false;
            d->addRawFiles({ b, c });
            auto* files = d->findChild<QListWidget*>("rawFilmstrip");
            if (files->count() != 3)
                return false;
            const auto opening = d->settingsText();
            d->findChild<AcrPresetsPanel*>()->applyPreset("Punch");
            const auto edited = d->settingsText();
            files->item(1)->setSelected(true);
            d->syncRawSelection({ 0 });
            files->setCurrentRow(1);
            seen = d->settingsText().contains("Cr12=25") && !d->settingsText().contains("Shrp=40");
            QImage oldFrame(16, 12, QImage::Format_RGB32);
            oldFrame.fill(Qt::black);
            d->findChild<AcrBasicPanel*>()->setSourceImage(oldFrame);
            files->setCurrentRow(2);
            const auto third = d->settingsText();
            d->findChild<QPushButton*>("acrAutoTone")->click();
            seen = seen && !third.contains("Cr12=25") && d->settingsText() == third;
            files->setCurrentRow(0);
            auto* preview = d->findChild<AcrPreviewPane*>();
            emit preview->comparisonRequested(true);
            seen = seen && d->settingsText() == opening;
            emit preview->comparisonRequested(true);
            seen = seen && d->settingsText() == edited;
            return false;
        });
        frame->openDocumentAtPathOutcome(a, true);
        QVERIFY(seen);
    }
    void failedActivation()
    {
        auto frame = test::makeMainWindow();
        const auto first = fixture("keep.orf", test::rawOrf(16, 12));
        const auto second = fixture("changed.orf", test::rawOrf(20, 12));
        const auto alias = dir_.filePath("alias.orf");
        QVERIFY(QFile::link(first, alias));
        bool retained = false;
        frame->setImportDialogDriverForTest([&](QDialog& dialog) {
            auto* d = qobject_cast<PicturaRawDialog*>(&dialog);
            if (!d)
                return false;
            d->addRawFiles({ alias, second });
            d->findChild<AcrPresetsPanel*>()->applyPreset("Punch");
            const auto edited = d->settingsText();
            auto* files = d->findChild<QListWidget*>("rawFilmstrip");
            fixture("changed.orf", "changed");
            files->setCurrentRow(1);
            retained = files->count() == 2 && files->currentRow() == 0
                && d->selectedRawPaths() == QStringList { first } && d->settingsText() == edited;
            return false;
        });
        frame->openDocumentAtPathOutcome(first, true);
        QVERIFY(retained);
    }
    void hdrPanorama()
    {
        QCOMPARE(rawBracketSizes(6), QStringList { "3" });
        QCOMPARE(rawBracketSizes(12), (QStringList { "3", "4", "6" }));
        QVERIFY(rawBracketSizes(7).isEmpty());
        QVERIFY(rawBracketSizes(2).isEmpty());
        QVERIFY(rawBracketSizes(385).isEmpty());
    }
    void mergeSelection()
    {
        PicturaRawDialog d(nullptr, AcrAsShot { 5000, 0 }, { });
        const QStringList sources = { fixture("a.tif", test::rgbTiff(8, 8, false)),
            fixture("b.tif", test::rgbTiff(8, 8, false)), fixture("c.tif", test::rgbTiff(8, 8, false)) };
        d.addRawFiles(sources);
        auto* files = d.findChild<QListWidget*>("rawFilmstrip");
        files->selectAll();
        QCOMPARE(d.selectedRawPaths(), sources);
        QVERIFY(d.findChild<QAction*>("rawHdr")->isEnabled());
        QVERIFY(d.findChild<QAction*>("rawPanorama")->isEnabled());
    }
    void renderedSources()
    {
        rawPreferences().setValue(QStringLiteral("PicturaRaw/autoRendered"), true);
        QVERIFY(rawAutoDevelop("example.tiff"));
        QVERIFY(rawAutoDevelop("example.JPG"));
        QVERIFY(!rawAutoDevelop("example.png"));
        rawPreferences().remove(QStringLiteral("PicturaRaw/autoRendered"));
        QVERIFY(!rawAutoDevelop("example.jpg"));
        auto frame = test::makeMainWindow();
        frame->findChild<ImportSaveCoordinator*>()->setRawSettingsStore(1);
        const auto index = openAsFileFilters().indexOf("Pictura Raw (*.JPG *.JPEG *.JPE *.TIFF *.TIF *.DNG)");
        QVERIFY(index >= 0);
        const auto tiff = fixture("input.tif", test::rgbTiff(16, 12, false));
        const auto jpeg = dir_.filePath("input2.jpg");
        QImage photo(16, 12, QImage::Format_RGB32);
        photo.fill(Qt::darkGreen);
        QVERIFY(photo.save(jpeg));
        int visits = 0;
        bool restored = false;
        frame->setImportDialogDriverForTest([&](QDialog& d) {
            auto* dialog = qobject_cast<PicturaRawDialog*>(&d);
            if (!dialog)
                return false;
            ++visits;
            restored = dialog->settingsText().contains("Cr12=25");
            dialog->findChild<AcrPresetsPanel*>()->applyPreset("Punch");
            return true;
        });
        for (const auto& path : { tiff, jpeg }) {
            QFile source(path);
            QVERIFY(source.open(QIODevice::ReadOnly));
            const auto original = source.readAll();
            source.close();
            visits = 0;
            rawPreferences().setValue("PicturaRaw/autoRendered", false);
            QVERIFY(frame->openAsPath(path, index));
            QCOMPARE(visits, 1);
            frame->closeDocument(0, false);
            QCOMPARE(frame->openDocumentAtPathOutcome(path, true), PicturaMainWindow::OpenOutcome::Opened);
            QCOMPARE(visits, 1);
            frame->closeDocument(0, false);
            rawPreferences().setValue("PicturaRaw/autoRendered", true);
            QCOMPARE(frame->openDocumentAtPathOutcome(path, true), PicturaMainWindow::OpenOutcome::Opened);
            QCOMPARE(visits, 2);
            QVERIFY(restored);
            frame->closeDocument(0, false);
            QVERIFY(source.open(QIODevice::ReadOnly));
            QCOMPARE(source.readAll(), original);
        }
    }
};
namespace picturaQtTest_RawFileWorkflowTest {
int main(int argc, char* argv[]) { return pictura::test::shardedMain<RawFileWorkflowTest>(argc, argv); }
PICTURA_QT_TEST_REGISTER(RawFileWorkflowTest)
}
#include "tst_raw_file_workflow.moc"
