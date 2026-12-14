// JPEG 2000 Save As and Save a Copy options preview.
#include <QtTest/QtTest>
#include <QtCore/QFile>
#include <QtCore/QJsonObject>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtGui/QMouseEvent>
#include <QtGui/QPixmap>
#include <QtGui/QScreen>
#include <QtGui/QWheelEvent>
#include <QtWidgets/QAbstractScrollArea>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QSpinBox>

#include "api/document_api.h"
#include "api/document_bridge.h"
#include "api/engine_bridge.h"
#include "frame.h"
#include "import_save_coordinator.h"
#include "jpeg2000_options_dialog.h"
#include "qt_test_support.h"

class Jpeg2000OptionsTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void jpeg2000PreviewLayout();
    void jpeg2000PreviewZoom();
    void jpeg2000PyramidDetail();
    void jpeg2000PreviewMatte();
    void jpeg2000PreviewProfile();
    void jpeg2000PreviewRaw();
    void jpeg2000PreviewCancel();
    void jpeg2000PreviewFormat();
    void jpeg2000PreviewTargetChange();
    void jpeg2000CopyKeepsSaveSettings();
    void jpeg2000EncoderOptions();
    void jpeg2000TransformIndependentOfLossless();
private:
    pictura::PictureView* makeView(int width, int height, const QString& background);
    pictura::Jpeg2000OptionsDialog* activeDialog() const;
    void closeActive() { window_->closeDocument(window_->activeDocumentIndex(), false); }
    pictura::test::ScopedStateHome stateHome_;
    QTemporaryDir dir_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void Jpeg2000OptionsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(dir_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    window_->resize(1100, 720);
    window_->show();
}

pictura::PictureView* Jpeg2000OptionsTest::makeView(int width, int height, const QString& background)
{
    if (!window_->newDocument(QStringLiteral("Preview"), width, height, QStringLiteral("rgb"), 8, background)) return nullptr;
    return window_->activeView();
}

pictura::Jpeg2000OptionsDialog* Jpeg2000OptionsTest::activeDialog() const
{
    return qobject_cast<pictura::Jpeg2000OptionsDialog*>(QApplication::activeModalWidget());
}

void Jpeg2000OptionsTest::jpeg2000PreviewLayout()
{
    QVERIFY(makeView(32, 32, QStringLiteral("white")));
    bool layout = false;
    QTimer::singleShot(0, this, [&] {
        if (auto* dialog = activeDialog()) {
            const QRect expected = window_->frameGeometry().intersected(window_->screen()->availableGeometry());
            layout = dialog->windowModality() == Qt::WindowModal
                && dialog->size().width() >= expected.width() - 32
                && dialog->size().height() >= expected.height() - 32
                && dialog->minimumWidth() < dialog->maximumWidth()
                && dialog->findChild<QWidget*>(QStringLiteral("jpeg2000Preview"))
                && dialog->findChild<QWidget*>(QStringLiteral("jpeg2000Settings"));
            dialog->reject();
        }
    });
    QVERIFY(!window_->saveActiveAsWithOptions(dir_.filePath(QStringLiteral("layout.jp2")), pictura::SaveFormatKind::Jp2));
    QVERIFY(layout);
    closeActive();
}

void Jpeg2000OptionsTest::jpeg2000PreviewZoom()
{
    for (const QSize size : {QSize(8, 8), QSize(1, 10000), QSize(4096, 3072), QSize(300000, 1)}) {
        auto* view = makeView(size.width(), size.height(), QStringLiteral("transparent"));
        QVERIFY(view);
        const bool dirtyBefore = pictura::document_api::isDirty(*view);
        pictura::Jpeg2000OptionsDialog dialog(view, true, false, 0, window_.get());
        dialog.show();
        QCoreApplication::processEvents();
        QTRY_VERIFY(!dialog.previewSampleSize().isEmpty());
        QVERIFY(qMax(dialog.previewSampleSize().width(), dialog.previewSampleSize().height()) <= 2048);
        auto* actual = dialog.findChild<QPushButton*>(QStringLiteral("jpeg2000ZoomActual"));
        QVERIFY(actual);
        actual->click();
        QCOMPARE(dialog.zoomFactor(), 1.0);
        auto* in = dialog.findChild<QPushButton*>(QStringLiteral("jpeg2000ZoomIn"));
        QVERIFY(in);
        in->click();
        QVERIFY(dialog.zoomFactor() > 1.0);
        auto* area = dialog.findChild<QAbstractScrollArea*>(QStringLiteral("jpeg2000Preview"));
        QVERIFY(area);
        QScrollBar* bar = size.width() > size.height() ? area->horizontalScrollBar() : area->verticalScrollBar();
        if (qMax(size.width(), size.height()) > 1024) {
            QVERIFY(bar->maximum() > 0);
            bar->setValue(bar->maximum());
            QCOMPARE(bar->value(), bar->maximum());
        }
        auto* fit = dialog.findChild<QPushButton*>(QStringLiteral("jpeg2000ZoomFit"));
        QVERIFY(fit);
        fit->click();
        QVERIFY(size.width() * dialog.zoomFactor() <= area->viewport()->width() + 1.0);
        QVERIFY(size.height() * dialog.zoomFactor() <= area->viewport()->height() + 1.0);
        auto* combo = dialog.findChild<QComboBox*>(QStringLiteral("jpeg2000ZoomPreset"));
        QVERIFY(combo);
        for (double step : {0.03125, 0.0625, 0.125, 0.25, 0.5, 1.0, 2.0, 4.0, 8.0, 16.0})
            QVERIFY(combo->findData(step) >= 0);
        const int zoom = combo->findData(2.0);
        combo->setCurrentIndex(zoom);
        QVERIFY(QMetaObject::invokeMethod(combo, "activated", Q_ARG(int, zoom)));
        QCOMPARE(dialog.zoomFactor(), 2.0);
        const QPointF point = area->viewport()->rect().center() - QPoint(30, 20);
        const int beforeWheel = area->horizontalScrollBar()->value();
        QWheelEvent wheel(point, area->viewport()->mapToGlobal(point.toPoint()), QPoint(), QPoint(0, 120),
                          Qt::NoButton, Qt::NoModifier, Qt::NoScrollPhase, false);
        QApplication::sendEvent(area->viewport(), &wheel);
        QCOMPARE(dialog.zoomFactor(), 4.0);
        if (size == QSize(4096, 3072)) {
            const int afterWheel = area->horizontalScrollBar()->value();
            QVERIFY(qAbs(afterWheel - 2 * beforeWheel - point.x()) <= 2.0);
            QTest::mousePress(area->viewport(), Qt::LeftButton, Qt::NoModifier, point.toPoint());
            const QPointF moved = point - QPoint(24, 0);
            QMouseEvent drag(QEvent::MouseMove, moved, area->viewport()->mapToGlobal(moved.toPoint()),
                             Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
            QApplication::sendEvent(area->viewport(), &drag);
            QTest::mouseRelease(area->viewport(), Qt::LeftButton, Qt::NoModifier, moved.toPoint());
            QCOMPARE(area->horizontalScrollBar()->value(), afterWheel + 24);
        }
        QCOMPARE(pictura::document_api::isDirty(*view), dirtyBefore);
        dialog.close();
        closeActive();
    }
}

void Jpeg2000OptionsTest::jpeg2000PyramidDetail()
{
    QImage stripes(4096, 1024, QImage::Format_RGB32);
    for (int y = 0; y < stripes.height(); ++y) {
        auto* row = reinterpret_cast<QRgb*>(stripes.scanLine(y));
        for (int x = 0; x < stripes.width(); ++x) row[x] = x % 2 ? qRgb(255, 255, 255) : qRgb(0, 0, 0);
    }
    const QString file = dir_.filePath(QStringLiteral("detail.png"));
    QVERIFY(stripes.save(file));
    auto* view = makeView(8, 8, QStringLiteral("white"));
    QVERIFY(view);
    QVERIFY(pictura::document_api::openImage(*view, file));
    pictura::Jpeg2000OptionsDialog dialog(view, true, false, 0, window_.get());
    dialog.show();
    dialog.resize(3100, 720);
    auto* actual = dialog.findChild<QPushButton*>(QStringLiteral("jpeg2000ZoomActual"));
    auto* area = dialog.findChild<QAbstractScrollArea*>(QStringLiteral("jpeg2000Preview"));
    QVERIFY(actual && area);
    QTRY_VERIFY(area->viewport()->width() > 2048);
    actual->click();
    const auto hasFineDetail = [&] {
        const QImage image = area->viewport()->grab().toImage();
        const QPoint middle = image.rect().center();
        const QPoint farEdge(image.width() - 3, middle.y());
        const auto contrast = [&](const QPoint& point) {
            return qAbs(qGray(image.pixel(point)) - qGray(image.pixel(point + QPoint(1, 0))));
        };
        return contrast(middle) > 180 && contrast(farEdge) > 180;
    };
    QTRY_VERIFY(hasFineDetail());
    const QSize crop = dialog.previewSampleSize();
    QVERIFY(crop.width() <= 2048);
    QVERIFY(crop.height() < stripes.height());
    auto* horizontal = area->horizontalScrollBar();
    QVERIFY(horizontal->maximum() > 0);
    horizontal->setValue(horizontal->maximum());
    QTRY_VERIFY(hasFineDetail());
    dialog.close();
    closeActive();
}

void Jpeg2000OptionsTest::jpeg2000CopyKeepsSaveSettings()
{
    auto* view = makeView(128, 128, QStringLiteral("transparent"));
    QVERIFY(view);
    auto* coordinator = window_->findChild<pictura::ImportSaveCoordinator*>();
    QVERIFY(coordinator);
    const QString primary = dir_.filePath(QStringLiteral("primary.jp2"));
    const QString copy = dir_.filePath(QStringLiteral("flattened-copy.jp2"));
    QTimer::singleShot(0, this, [this] {
        if (auto* dialog = activeDialog()) dialog->accept();
    });
    QVERIFY(window_->saveActiveAsWithOptions(primary, pictura::SaveFormatKind::Jp2));

    const auto chooseFlattened = [this] {
        auto* dialog = activeDialog();
        if (!dialog) return;
        auto* lossless = dialog->findChild<QCheckBox*>(QStringLiteral("jpeg2000Lossless"));
        auto* transparency = dialog->findChild<QCheckBox*>(QStringLiteral("jpeg2000Transparency"));
        if (!lossless || !transparency) {
            dialog->reject();
            return;
        }
        lossless->setChecked(false);
        transparency->setChecked(false);
        dialog->accept();
    };
    QTimer::singleShot(0, this, chooseFlattened);
    QVERIFY(coordinator->saveCopyAsWithOptions(copy, pictura::SaveFormatKind::Jp2));
    const QString failed = dir_.filePath(QStringLiteral("missing-subdirectory/failed.jp2"));
    QTimer::singleShot(0, this, chooseFlattened);
    QVERIFY(!window_->saveActiveAsWithOptions(failed, pictura::SaveFormatKind::Jp2));
    QVERIFY(!QFile::exists(failed));
    const QJsonObject stepOptions{{QStringLiteral("lossless"), false},
                                  {QStringLiteral("transparency"), false}};
    QVERIFY(!coordinator->saveActiveAtPath(failed, stepOptions));
    QVERIFY(pictura::document_api::save(*view, primary));

    const auto channels = [](const QString& path) {
        QFile input(path);
        if (!input.open(QIODevice::ReadOnly)) return -1;
        const QByteArray bytes = input.readAll();
        const auto siz = bytes.indexOf(QByteArray::fromHex("ff51"));
        return siz < 0 || bytes.size() <= siz + 39 ? -1 : int(uchar(bytes.at(siz + 39)));
    };
    QCOMPARE(channels(copy), 3);
    QCOMPARE(channels(primary), 4);
    closeActive();
}

void Jpeg2000OptionsTest::jpeg2000EncoderOptions()
{
    QVERIFY(makeView(512, 512, QStringLiteral("white")));
    const QString file = dir_.filePath(QStringLiteral("custom-encoding.jp2"));
    bool changed = false;
    QTimer::singleShot(0, this, [&] {
        auto* dialog = activeDialog();
        if (!dialog) return;
        auto* lossless = dialog->findChild<QCheckBox*>(QStringLiteral("jpeg2000Lossless"));
        auto* quality = dialog->findChild<QSpinBox*>(QStringLiteral("jpeg2000Quality"));
        auto* tile = dialog->findChild<QComboBox*>(QStringLiteral("jpeg2000TileSize"));
        auto* order = dialog->findChild<QComboBox*>(QStringLiteral("jpeg2000Progression"));
        if (!(lossless && quality && tile && order)) {
            dialog->reject();
            return;
        }
        lossless->setChecked(true);
        const bool disabledWhenLossless = !quality->isEnabled();
        lossless->setChecked(false);
        quality->setValue(65);
        tile->setCurrentIndex(tile->findData(256));
        order->setCurrentIndex(order->findData(1));
        changed = disabledWhenLossless && quality->isEnabled() && tile->currentData().toInt() == 256;
        dialog->accept();
    });
    QVERIFY(window_->saveActiveAsWithOptions(file, pictura::SaveFormatKind::Jp2));
    QVERIFY(changed);
    QFile saved(file);
    QVERIFY(saved.open(QIODevice::ReadOnly));
    const QByteArray bytes = saved.readAll();
    const auto siz = bytes.indexOf(QByteArray::fromHex("ff51"));
    QVERIFY(siz >= 0);
    QCOMPARE(bytes.mid(siz + 22, 8), QByteArray::fromHex("0000010000000100"));
    const auto cod = bytes.indexOf(QByteArray::fromHex("ff52"), siz + 2);
    QVERIFY(cod >= 0);
    QCOMPARE(int(uchar(bytes.at(cod + 5))), 1);
    closeActive();
}

void Jpeg2000OptionsTest::jpeg2000TransformIndependentOfLossless()
{
    QVERIFY(makeView(64, 64, QStringLiteral("white")));
    const QString file = dir_.filePath(QStringLiteral("irreversible-lossless.jp2"));
    bool selected = false;
    QTimer::singleShot(0, this, [&] {
        auto* dialog = activeDialog();
        if (!dialog) return;
        auto* lossless = dialog->findChild<QCheckBox*>(QStringLiteral("jpeg2000Lossless"));
        auto* wavelet = dialog->findChild<QComboBox*>(QStringLiteral("jpeg2000Wavelet"));
        if (!(lossless && wavelet)) {
            dialog->reject();
            return;
        }
        lossless->setChecked(true);
        wavelet->setCurrentIndex(2);
        selected = wavelet->currentIndex() == 2;
        dialog->accept();
    });
    QVERIFY(window_->saveActiveAsWithOptions(file, pictura::SaveFormatKind::Jp2));
    QVERIFY(selected);
    QFile saved(file);
    QVERIFY(saved.open(QIODevice::ReadOnly));
    const QByteArray bytes = saved.readAll();
    const auto siz = bytes.indexOf(QByteArray::fromHex("ff51"));
    QVERIFY(siz >= 0);
    const auto cod = bytes.indexOf(QByteArray::fromHex("ff52"), siz + 2);
    QVERIFY(cod >= 0);
    QCOMPARE(int(uchar(bytes.at(cod + 13))), 0);
    closeActive();
}

void Jpeg2000OptionsTest::jpeg2000PreviewMatte()
{
    auto* view = makeView(8, 8, QStringLiteral("transparent"));
    QVERIFY(view);
    pictura::Jpeg2000OptionsDialog jp2(view, true, false, 0, window_.get());
    pictura::Jpeg2000OptionsDialog raw(view, false, false, 2, window_.get());
    jp2.show(); raw.show();
    QCoreApplication::processEvents();
    auto* left = jp2.findChild<QWidget*>(QStringLiteral("jpeg2000Preview"));
    auto* right = raw.findChild<QWidget*>(QStringLiteral("jpeg2000Preview"));
    QVERIFY(left && right);
    const QImage jp2Pixels = left->grab().toImage();
    const QImage rawPixels = right->grab().toImage();
    const QPoint center = rawPixels.rect().center();
    QCOMPARE(rawPixels.pixelColor(center), QColor(Qt::white));
    const QPoint jp2Center = jp2Pixels.rect().center();
    QVERIFY(jp2Pixels.pixelColor(jp2Center) != jp2Pixels.pixelColor(jp2Center + QPoint(12, 0)));
    jp2.close(); raw.close(); closeActive();
}

void Jpeg2000OptionsTest::jpeg2000PreviewProfile()
{
    auto* view = makeView(16, 16, QStringLiteral("white"));
    QVERIFY(view);
    QCOMPARE(pictura::jpeg2000_raw_loss_flags(*view) & 2, 0);
    QVERIFY(view->assign_profile(1));
    auto* coordinator = window_->findChild<pictura::ImportSaveCoordinator*>();
    QVERIFY(coordinator);
    int duplicatePrompts = 0;
    window_->setProfileDialogForTest([&](bool, bool&) { ++duplicatePrompts; return true; });
    for (bool embed : {false, true}) {
        bool opened = false;
        QTimer::singleShot(0, this, [&, embed] {
            if (auto* dialog = activeDialog()) {
                opened = true;
                if (auto* check = dialog->findChild<QCheckBox*>(QStringLiteral("jpeg2000EmbedProfile"))) check->setChecked(embed);
                dialog->accept();
            }
        });
        const QString file = dir_.filePath(embed ? QStringLiteral("embed.jp2") : QStringLiteral("no-profile.jp2"));
        const bool saved = embed ? coordinator->saveCopyAsWithOptions(file, pictura::SaveFormatKind::Jp2)
                                 : window_->saveActiveAsWithOptions(file, pictura::SaveFormatKind::Jp2);
        QVERIFY(saved);
        QVERIFY(opened);
        QFile result(file); QVERIFY(result.open(QIODevice::ReadOnly));
        const QByteArray bytes = result.readAll();
        const int colr = bytes.indexOf("colr"); QVERIFY(colr >= 0);
        QCOMPARE(quint8(bytes.at(colr + 4)), quint8(embed ? 2 : 1));
    }
    QCOMPARE(duplicatePrompts, 0);
    window_->setProfileDialogForTest(nullptr);
    closeActive();
}

void Jpeg2000OptionsTest::jpeg2000PreviewRaw()
{
    auto* view = makeView(8, 8, QStringLiteral("transparent"));
    QVERIFY(view);
    QVERIFY(view->assign_profile(1));
    auto* coordinator = window_->findChild<pictura::ImportSaveCoordinator*>();
    QVERIFY(coordinator);
    coordinator->setFeatureWarningForTest([] { return true; });
    bool sawAlpha = false, sawProfile = false;
    QString observedNotice;
    const auto flags = pictura::jpeg2000_raw_loss_flags(*view);
    QTimer::singleShot(0, this, [&] {
        if (auto* dialog = activeDialog()) {
            auto* notice = dialog->findChild<QLabel*>(QStringLiteral("jpeg2000LossNotice"));
            const QString text = notice ? notice->text() : QString();
            observedNotice = text;
            sawAlpha = text.contains(QStringLiteral("transparen"), Qt::CaseInsensitive);
            sawProfile = text.contains(QStringLiteral("profile"), Qt::CaseInsensitive);
            dialog->reject();
        }
    });
    const QString file = dir_.filePath(QStringLiteral("raw-cancel.j2k"));
    QVERIFY(!window_->saveActiveAsWithOptions(file, pictura::SaveFormatKind::J2k));
    QVERIFY2(sawAlpha && sawProfile, qPrintable(QStringLiteral("flags=%1 notice=%2").arg(flags).arg(observedNotice)));
    QVERIFY(!QFile::exists(file));
    closeActive();

    const QString indexed = QFINDTESTDATA("../../../../crates/pictura-codec/tests/fixtures/jpeg2000/indexed16.jp2");
    QVERIFY(!indexed.isEmpty());
    QVERIFY(window_->openImagePath(indexed));
    bool sawPalette = false;
    QTimer::singleShot(0, this, [&] {
        if (auto* dialog = activeDialog()) {
            if (auto* notice = dialog->findChild<QLabel*>(QStringLiteral("jpeg2000LossNotice")))
                sawPalette = notice->text().contains(QStringLiteral("palette"), Qt::CaseInsensitive);
            dialog->reject();
        }
    });
    QVERIFY(!window_->saveActiveAsWithOptions(file, pictura::SaveFormatKind::J2k));
    QVERIFY(sawPalette);
    QVERIFY(!QFile::exists(file));
    coordinator->setFeatureWarningForTest(nullptr);
    closeActive();
}

void Jpeg2000OptionsTest::jpeg2000PreviewCancel()
{
    auto* view = makeView(16, 16, QStringLiteral("white"));
    QVERIFY(view);
    auto* coordinator = window_->findChild<pictura::ImportSaveCoordinator*>();
    QVERIFY(coordinator);
    const auto pixel = view->sample_argb(0, 0);
    const bool dirtyBefore = pictura::document_api::isDirty(*view);
    for (bool copy : {false, true}) {
        const QString file = dir_.filePath(copy ? QStringLiteral("copy.jp2") : QStringLiteral("save.jp2"));
        QFile before(file); QVERIFY(before.open(QIODevice::WriteOnly)); before.write("original"); before.close();
        QTimer::singleShot(0, this, [this] { if (auto* dialog = activeDialog()) dialog->reject(); });
        const bool ok = copy ? coordinator->saveCopyAsWithOptions(file, pictura::SaveFormatKind::Jp2)
                             : window_->saveActiveAsWithOptions(file, pictura::SaveFormatKind::Jp2);
        QVERIFY(!ok);
        QFile after(file); QVERIFY(after.open(QIODevice::ReadOnly)); QCOMPARE(after.readAll(), QByteArray("original"));
        QCOMPARE(view->sample_argb(0, 0), pixel);
        QCOMPARE(pictura::document_api::isDirty(*view), dirtyBefore);
    }
    closeActive();
}

void Jpeg2000OptionsTest::jpeg2000PreviewFormat()
{
    QVERIFY(makeView(16, 16, QStringLiteral("white")));
    for (const auto& pair : {qMakePair(QStringLiteral("chosen.j2k"), pictura::SaveFormatKind::Jp2),
                             qMakePair(QStringLiteral("chosen.jp2"), pictura::SaveFormatKind::J2k)}) {
        bool seen = false;
        QTimer::singleShot(0, this, [&] {
            if (auto* dialog = activeDialog()) {
                seen = dialog->isJp2() == (pair.second == pictura::SaveFormatKind::Jp2);
                dialog->accept();
            }
        });
        const QString file = dir_.filePath(pair.first);
        QVERIFY(window_->saveActiveAsWithOptions(file, pair.second));
        QVERIFY(seen);
        QFile result(file); QVERIFY(result.open(QIODevice::ReadOnly));
        const QByteArray bytes = result.readAll();
        QVERIFY(pair.second == pictura::SaveFormatKind::Jp2 ? bytes.startsWith(QByteArray::fromHex("0000000c6a5020200d0a870a")) : bytes.startsWith(QByteArray::fromHex("ff4f")));
    }
    closeActive();
}

void Jpeg2000OptionsTest::jpeg2000PreviewTargetChange()
{
    QVERIFY(makeView(8, 8, QStringLiteral("white")));
    auto* original = window_->activeView();
    bool created = false;
    QTimer::singleShot(0, this, [&] {
        if (auto* dialog = activeDialog()) {
            created = window_->newDocument(QStringLiteral("Other"), 8, 8, QStringLiteral("rgb"), 8, QStringLiteral("white"));
            dialog->accept();
        }
    });
    const QString file = dir_.filePath(QStringLiteral("changed-target.jp2"));
    QVERIFY(!window_->saveActiveAsWithOptions(file, pictura::SaveFormatKind::Jp2));
    QVERIFY(created);
    QVERIFY(window_->activeView() != original);
    QVERIFY(!QFile::exists(file));
    closeActive();
    closeActive();
}

PICTURA_QT_TEST_MAIN(Jpeg2000OptionsTest)
#include "tst_jpeg2000_options.moc"
