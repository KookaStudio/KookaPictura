// File > Save for Web (#61, #629).

#include <QtTest/QtTest>

#include "api/engine_bridge.h"
#include "api/transform_bridge.h"
#include "commands.h"
#include "frame.h"
#include "save_for_web_dialog.h"
#include "web_output_settings.h"
#include "save_optimized_dialog.h"

#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QAction>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QWidget>

#include <cstdint>

#include "qt_test_support.h"

namespace {

// A 64 x 48 colour field with a clear 8 x 8 top-left corner.
QImage picture()
{
    QImage image(64, 48, QImage::Format_RGBA8888);
    for (int y = 0; y < 48; ++y) {
        for (int x = 0; x < 64; ++x) {
            const int alpha = (x < 8 && y < 8) ? 0 : 255;
            image.setPixel(x, y, qRgba(x * 4, y * 5, (x + y) * 2, alpha));
        }
    }
    return image;
}

QImage opaquePicture()
{
    QImage image(8, 8, QImage::Format_RGB32);
    image.fill(qRgb(200, 20, 20));
    return image;
}

template <typename T>
T* child(QObject& parent, const char* name)
{
    return parent.findChild<T*>(QString::fromLatin1(name));
}

int distinctColors(const QImage& image)
{
    QSet<QRgb> seen;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            seen.insert(image.pixel(x, y));
        }
    }
    return int(seen.size());
}

int usedSwatch(const QImage& image, const QVector<QRgb>& table)
{
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QRgb pixel = image.pixel(x, y);
            if (qAlpha(pixel) == 0) {
                continue;
            }
            for (int i = 0; i < table.size(); ++i) {
                if (qRgba(qRed(table[i]), qGreen(table[i]), qBlue(table[i]), 255) == pixel) {
                    return i;
                }
            }
        }
    }
    return -1;
}

::rust::Vec<std::uint8_t> rustBytes(const QByteArray& data)
{
    ::rust::Vec<std::uint8_t> out;
    for (char byte : data) {
        out.push_back(static_cast<std::uint8_t>(byte));
    }
    return out;
}

pictura::WebMetadata metadataWith(const QByteArray& exif = QByteArray(),
                                  const QByteArray& iptc = QByteArray(),
                                  const QByteArray& xmp = QByteArray())
{
    pictura::WebMetadata metadata;
    metadata.exif = rustBytes(exif);
    metadata.iptc = rustBytes(iptc);
    metadata.xmp = rustBytes(xmp);
    return metadata;
}

QVector<pictura::ExportSlice> twoSlices()
{
    return {{0, 0, 32, 48, 1, 0}, {32, 0, 32, 48, 2, 1}};
}

QByteArray fileBytes(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QByteArray();
    }
    return file.readAll();
}

} // namespace

class SaveForWebTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void formats();
    void sizePresetsSaveAndDone();
    void dialogSurfaces();
    void fourUp();
    void repopulate();
    void colorTableEdit();
    void colorTableDeleteKeepsEdit();
    void colorTableTransparency();
    void colorTableUnmap();
    void colorBudget();
    void colorTableSortAct();
    void packedCacheUsesDimensions();
    void metadataAllNone();
    void metadataFormats();
    void metadataRemember();
    void sliceImages();
    void sliceImageSize();
    void htmlTable();
    void htmlOnly();
    void cssLayout();
    void saveFormats();
    void saveCancel();
    void unslicedSave();
    void perSliceOptimization();
    void selectedSlicesOnly();
    void multiSliceControlPreservesOtherOptions();
    void paletteEditsApplyToSelectedSlices();
    void selectedExportsKeepStableNames();
    void declinedOverwriteKeepsFiles();
    void linkedSlicesShareIndexedPass();
    void autoSlicesShareOptimization();
    void webSnapChangesPalette();
    void colorTableAcoRoundTrip();
    void namedSliceMetadataExportsSafely();
    void outputSettingsRoundTrip();
    void invalidOutputSettingsKeepCurrentValues();
    void outputNamingAndBackground();
    void menuCommand();
    void commandUsesUndimmedDialog();
    void largePreviewUsesLatestSelection();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void SaveForWebTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void SaveForWebTest::formats()
{
    pictura::SaveForWebDialog dialog(picture());
    auto* format = child<QComboBox>(dialog, "saveForWebFormat");
    QVERIFY(format);

    // The first open is GIF 128 Dithered: a GIF that decodes to the image's
    // size, its clear corner still clear.
    QCOMPARE(child<QComboBox>(dialog, "saveForWebPreset")->currentText(),
             QStringLiteral("GIF 128 Dithered"));
    QByteArray gif = dialog.encoded();
    QVERIFY(gif.startsWith("GIF89a"));
    QImage decoded = QImage::fromData(gif).convertToFormat(QImage::Format_RGBA8888);
    QCOMPARE(decoded.size(), QSize(64, 48));
    QCOMPARE(qAlpha(decoded.pixel(2, 2)), 0);
    QCOMPARE(qAlpha(decoded.pixel(30, 30)), 255);
    QVERIFY(child<QLabel>(dialog, "saveForWebOptimizedInfo")->text().contains(
        QStringLiteral("sec @ 56.6 Kbps")));
    child<QCheckBox>(dialog, "saveForWebInterlaced")->setChecked(true);
    QVERIFY(dialog.encoded() != gif);

    // JPEG: quality trades size.
    format->setCurrentIndex(pictura::SaveForWebDialog::Jpeg);
    auto* quality = child<QSpinBox>(dialog, "saveForWebQuality");
    quality->setValue(10);
    const QByteArray low = dialog.encoded();
    quality->setValue(100);
    const QByteArray high = dialog.encoded();
    QVERIFY(low.startsWith("\xff\xd8") && high.startsWith("\xff\xd8"));
    QVERIFY(low.size() < high.size());
    QCOMPARE(dialog.suffix(), QStringLiteral("jpg"));

    // PNG-8 keeps to its colour table (plus the clear entry).
    format->setCurrentIndex(pictura::SaveForWebDialog::Png8);
    child<QSpinBox>(dialog, "saveForWebColors")->setValue(16);
    const QImage png8 = QImage::fromData(dialog.encoded());
    QCOMPARE(png8.size(), QSize(64, 48));
    QVERIFY2(distinctColors(png8) <= 17, qPrintable(QString::number(distinctColors(png8))));

    // PNG-24 without transparency lays the corner over the white matte.
    format->setCurrentIndex(pictura::SaveForWebDialog::Png24);
    child<QCheckBox>(dialog, "saveForWebPngTransparency")->setChecked(false);
    const QImage png24 = QImage::fromData(dialog.encoded());
    QCOMPARE(png24.pixel(2, 2), qRgb(255, 255, 255));

    // WBMP: a type-0 header and one bit per pixel.
    format->setCurrentIndex(pictura::SaveForWebDialog::Wbmp);
    const QByteArray wbmp = dialog.encoded();
    QCOMPARE(QByteArray(wbmp.constData(), 4), QByteArray("\x00\x00\x40\x30", 4));
    QCOMPARE(wbmp.size(), 4 + 8 * 48);
    QCOMPARE(dialog.suffix(), QStringLiteral("wbmp"));
}

void SaveForWebTest::sizePresetsSaveAndDone()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    {
        pictura::SaveForWebDialog dialog(picture());
        // Remembered settings persist across tests; pin the format this check decodes.
        child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
        // Image Size: 50 % halves both sides, proportions kept.
        child<QSpinBox>(dialog, "saveForWebPercent")->setValue(50);
        QCOMPARE(child<QSpinBox>(dialog, "saveForWebWidth")->value(), 32);
        QCOMPARE(dialog.sized().size(), QSize(32, 24));
        QCOMPARE(QImage::fromData(dialog.encoded()).size(), QSize(32, 24));

        // A preset sets the format and its settings.
        child<QComboBox>(dialog, "saveForWebPreset")->setCurrentText(QStringLiteral("JPEG Low"));
        QCOMPARE(child<QComboBox>(dialog, "saveForWebFormat")->currentIndex(),
                 int(pictura::SaveForWebDialog::Jpeg));
        QCOMPARE(child<QSpinBox>(dialog, "saveForWebQuality")->value(), 10);

        // Save writes exactly the optimised file.
        const QString path = dir.filePath(QStringLiteral("web.jpg"));
        QVERIFY(dialog.saveTo(path));
        QCOMPARE(fileBytes(path), dialog.encoded());

        // Done keeps the settings for the next open.
        child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Png24);
        child<QPushButton>(dialog, "saveForWebDone")->click();
    }
    pictura::SaveForWebDialog again(picture());
    QCOMPARE(child<QComboBox>(again, "saveForWebFormat")->currentIndex(),
             int(pictura::SaveForWebDialog::Png24));
    QCOMPARE(child<QComboBox>(again, "saveForWebPreset")->currentIndex(), 0);
}

void SaveForWebTest::dialogSurfaces()
{
    pictura::SaveForWebDialog dialog(picture());
    auto* tabs = child<QTabBar>(dialog, "saveForWebTabs");
    QVERIFY(tabs);
    for (int i = 0; i < 4; ++i) {
        QVERIFY(tabs->isTabEnabled(i));
    }
    auto* format = child<QComboBox>(dialog, "saveForWebFormat");
    auto* table = child<QWidget>(dialog, "saveForWebColorTable");
    auto* metadata = child<QComboBox>(dialog, "saveForWebMetadata");
    QVERIFY(table);
    QVERIFY(metadata);
    format->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    QVERIFY(!table->isHidden());
    format->setCurrentIndex(pictura::SaveForWebDialog::Png8);
    QVERIFY(!table->isHidden());
    format->setCurrentIndex(pictura::SaveForWebDialog::Jpeg);
    QVERIFY(table->isHidden());
    format->setCurrentIndex(pictura::SaveForWebDialog::Png24);
    QVERIFY(table->isHidden());
}

void SaveForWebTest::fourUp()
{
    pictura::SaveForWebDialog dialog(picture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    const int otherQuality = dialog.paneSettingsForTest(1).quality;
    child<QTabBar>(dialog, "saveForWebTabs")->setCurrentIndex(3);
    dialog.show();
    auto* pane3 = child<QLabel>(dialog, "saveForWebPane3");
    QVERIFY(pane3);
    QTest::mouseClick(pane3, Qt::LeftButton);
    QCOMPARE(dialog.activePaneForTest(), 2);
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Jpeg);
    child<QSpinBox>(dialog, "saveForWebQuality")->setValue(10);
    QCOMPARE(dialog.paneSettingsForTest(2).format, int(pictura::SaveForWebDialog::Jpeg));
    QCOMPARE(dialog.paneSettingsForTest(2).quality, 10);
    QCOMPARE(dialog.paneSettingsForTest(1).format, int(pictura::SaveForWebDialog::Gif));
    QCOMPARE(dialog.paneSettingsForTest(1).quality, otherQuality);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("pane.jpg"));
    QVERIFY(dialog.saveTo(path));
    QVERIFY(fileBytes(path).startsWith("\xff\xd8"));
}

void SaveForWebTest::repopulate()
{
    pictura::SaveForWebDialog dialog(picture());
    child<QTabBar>(dialog, "saveForWebTabs")->setCurrentIndex(3);
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    child<QSpinBox>(dialog, "saveForWebColors")->setValue(128);
    dialog.repopulateForTest();
    QVERIFY(dialog.paneSettingsForTest(2).colors <= 128);
    QVERIFY(dialog.paneSettingsForTest(3).colors <= dialog.paneSettingsForTest(2).colors);

    // An active non-default pane keeps its own settings; only the others lower.
    dialog.setActivePaneForTest(2);
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    child<QSpinBox>(dialog, "saveForWebColors")->setValue(128);
    dialog.repopulateForTest();
    QCOMPARE(dialog.paneSettingsForTest(2).colors, 128);
    QVERIFY(dialog.paneSettingsForTest(1).colors <= 128);
    QVERIFY(dialog.paneSettingsForTest(3).colors <= 128);

    // A custom table does not survive Repopulate: the lowered panes re-reduce.
    child<QSpinBox>(dialog, "saveForWebColors")->setValue(16);
    dialog.editSwatchForTest(0, QColor(Qt::red));
    QVERIFY(!dialog.paneSettingsForTest(2).custom.isEmpty());
    dialog.repopulateForTest();
    QVERIFY(dialog.paneSettingsForTest(1).custom.isEmpty());
    QVERIFY(dialog.paneSettingsForTest(3).custom.isEmpty());
}

void SaveForWebTest::colorTableEdit()
{
    pictura::SaveForWebDialog dialog(picture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    child<QSpinBox>(dialog, "saveForWebColors")->setValue(16);
    QVERIFY(!dialog.colorTableForTest().isEmpty());
    // Shift a swatch that the image actually uses and that is opaque. The GIF
    // decoder may return ARGB32 rather than Indexed8, so match the decoded
    // colour against the dialog's palette instead of reading palette indices.
    const QImage before =
        QImage::fromData(dialog.encoded()).convertToFormat(QImage::Format_RGBA8888);
    const QVector<QRgb> table = dialog.colorTableForTest();
    const int used = usedSwatch(before, table);
    QVERIFY(used >= 0);
    dialog.editSwatchForTest(used, QColor(Qt::red));
    const QByteArray gif = dialog.encoded();
    const QImage decoded = QImage::fromData(gif).convertToFormat(QImage::Format_RGBA8888);
    QVERIFY(!decoded.isNull());
    bool red = false;
    for (int y = 0; y < decoded.height() && !red; ++y) {
        for (int x = 0; x < decoded.width() && !red; ++x) {
            red = decoded.pixel(x, y) == qRgba(255, 0, 0, 255);
        }
    }
    QVERIFY(red);
    const QVector<QRgb> edited = dialog.colorTableForTest();
    QCOMPARE(edited[used], QColor(Qt::red).rgba());
    // Changing Colors drops the custom table so the reduction takes effect.
    child<QSpinBox>(dialog, "saveForWebColors")->setValue(8);
    QVERIFY(dialog.colorTableForTest() != edited);
}

void SaveForWebTest::colorTableDeleteKeepsEdit()
{
    pictura::SaveForWebDialog dialog(picture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    child<QSpinBox>(dialog, "saveForWebColors")->setValue(16);
    const QVector<QRgb> table = dialog.colorTableForTest();
    const QImage before =
        QImage::fromData(dialog.encoded()).convertToFormat(QImage::Format_RGBA8888);
    const int used = usedSwatch(before, table);
    QVERIFY(used >= 0);
    dialog.editSwatchForTest(used, QColor(Qt::red));
    const int removed = used == 0 ? 1 : 0;
    QVERIFY(removed < dialog.colorTableForTest().size());
    dialog.deleteSwatchForTest(removed);
    const QImage decoded =
        QImage::fromData(dialog.encoded()).convertToFormat(QImage::Format_RGBA8888);
    QVERIFY(!decoded.isNull());
    bool red = false;
    for (int y = 0; y < decoded.height() && !red; ++y) {
        for (int x = 0; x < decoded.width() && !red; ++x) {
            red = qRed(decoded.pixel(x, y)) == 255
                && qGreen(decoded.pixel(x, y)) == 0
                && qBlue(decoded.pixel(x, y)) == 0;
        }
    }
    QVERIFY(red);
}

void SaveForWebTest::colorTableTransparency()
{
    pictura::SaveForWebDialog dialog(opaquePicture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    child<QSpinBox>(dialog, "saveForWebColors")->setValue(16);
    const QVector<QRgb> table = dialog.colorTableForTest();
    QVERIFY(!table.isEmpty());
    const QRgb swatch = qRgb(qRed(table.first()), qGreen(table.first()), qBlue(table.first()));
    QCOMPARE(swatch, qRgb(200, 20, 20));
    dialog.mapSwatchForTest(0, true);
    const QImage decoded =
        QImage::fromData(dialog.encoded()).convertToFormat(QImage::Format_RGBA8888);
    QVERIFY(!decoded.isNull());
    QCOMPARE(decoded.size(), QSize(8, 8));
    // The picture was solid in the mapped swatch, so every pixel is transparent.
    for (int y = 0; y < decoded.height(); ++y) {
        for (int x = 0; x < decoded.width(); ++x) {
            QCOMPARE(qAlpha(decoded.pixel(x, y)), 0);
        }
    }
}

void SaveForWebTest::colorTableUnmap()
{
    pictura::SaveForWebDialog dialog(opaquePicture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    dialog.editSwatchForTest(0, QColor(Qt::red));
    dialog.mapSwatchForTest(0, true);
    dialog.mapSwatchForTest(0, false);
    const QVector<QRgb> table = dialog.colorTableForTest();
    QVERIFY(!table.isEmpty());
    QCOMPARE(qAlpha(table.first()), 255);
    const QByteArray gif = dialog.encoded();
    QVERIFY(!gif.contains(QByteArray("\x21\xf9", 2)));
    const QImage decoded = QImage::fromData(gif).convertToFormat(QImage::Format_RGBA8888);
    QVERIFY(!decoded.isNull());
    for (int y = 0; y < decoded.height(); ++y) {
        for (int x = 0; x < decoded.width(); ++x) {
            QCOMPARE(qAlpha(decoded.pixel(x, y)), 255);
            QCOMPARE(decoded.pixel(x, y), qRgba(255, 0, 0, 255));
        }
    }
}

void SaveForWebTest::colorBudget()
{
    pictura::SaveForWebDialog dialog(opaquePicture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    for (int i = 0; i < 256; ++i) {
        dialog.addSwatchForTest(QColor(i, (i * 7) % 256, (i * 13) % 256));
    }
    const int pane = dialog.activePaneForTest();
    QCOMPARE(int(dialog.paneSettingsForTest(pane).locked.size()), 256);
    dialog.addSwatchForTest(QColor(Qt::red));
    QCOMPARE(int(dialog.paneSettingsForTest(pane).locked.size()), 256);
}

void SaveForWebTest::colorTableSortAct()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    child<QSpinBox>(dialog, "saveForWebColors")->setValue(16);
    const QImage before =
        QImage::fromData(dialog.encoded()).convertToFormat(QImage::Format_RGBA8888);
    dialog.sortSwatchesForTest(1);
    const QImage after =
        QImage::fromData(dialog.encoded()).convertToFormat(QImage::Format_RGBA8888);
    QCOMPARE(after, before);
    const QVector<QRgb> sorted = dialog.colorTableForTest();
    const QString path = dir.filePath(QStringLiteral("table.act"));
    QVERIFY(dialog.saveColorTableForTest(path));
    QVERIFY(dialog.loadColorTableForTest(path));
    QCOMPARE(dialog.colorTableForTest().size(), sorted.size());

    pictura::SaveForWebDialog opaque(opaquePicture());
    const QString opaquePath = dir.filePath(QStringLiteral("opaque.act"));
    QVERIFY(opaque.saveColorTableForTest(opaquePath));
    QVERIFY(opaque.loadColorTableForTest(opaquePath));
}

void SaveForWebTest::packedCacheUsesDimensions()
{
    pictura::WebSettings settings;
    settings.format = pictura::SaveForWebDialog::Gif;
    settings.colors = 2;
    settings.dither = 0;
    settings.transparency = false;
    QByteArray old;
    old.append(char(0));
    old.append(char(2));
    old.append(QByteArray(4, '\0'));
    old.append(QByteArray(4, '\xff'));
    old.append(QByteArray(64 * 48, '\0'));
    settings.packed = old;
    settings.packedWidth = 64;
    settings.packedHeight = 48;
    QImage resized(48, 64, QImage::Format_RGBA8888);
    resized.fill(qRgba(255, 0, 0, 255));
    QVERIFY(pictura::quantizeWebImage(resized, settings) != old);
}

void SaveForWebTest::metadataAllNone()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray iptc = QByteArray("\x1c\x02\x74\x00\x09(c) Kooka", 14);
    const QByteArray xmp = "<x:xmpmeta/>";
    const QByteArray exif = QByteArray("II*\0exif", 7);
    pictura::SaveForWebDialog dialog(picture(), metadataWith(exif, iptc, xmp));
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Jpeg);
    child<QComboBox>(dialog, "saveForWebMetadata")->setCurrentIndex(4);
    const QString allPath = dir.filePath(QStringLiteral("all.jpg"));
    QVERIFY(dialog.saveTo(allPath));
    const QByteArray all = fileBytes(allPath);
    QVERIFY(all.contains("Exif\0\0"));
    QVERIFY(all.contains("http://ns.adobe.com/xap/1.0/"));
    QVERIFY(all.contains("Photoshop 3.0\0"));
    child<QComboBox>(dialog, "saveForWebMetadata")->setCurrentIndex(0);
    const QString nonePath = dir.filePath(QStringLiteral("none.jpg"));
    QVERIFY(dialog.saveTo(nonePath));
    const QByteArray none = fileBytes(nonePath);
    QVERIFY(!none.contains("Exif\0\0"));
    QVERIFY(!none.contains("http://ns.adobe.com/xap/1.0/"));
    QVERIFY(!none.contains("Photoshop 3.0\0"));
}

void SaveForWebTest::metadataFormats()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QByteArray xmp = "<x:xmpmeta/>";
    pictura::SaveForWebDialog dialog(picture(), metadataWith(QByteArray(), QByteArray(), xmp));
    child<QComboBox>(dialog, "saveForWebMetadata")->setCurrentIndex(4);
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Png24);
    const QString pngPath = dir.filePath(QStringLiteral("all.png"));
    QVERIFY(dialog.saveTo(pngPath));
    QVERIFY(fileBytes(pngPath).contains("XML:com.adobe.xmp"));
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    const QString gifPath = dir.filePath(QStringLiteral("all.gif"));
    QVERIFY(dialog.saveTo(gifPath));
    QVERIFY(!fileBytes(gifPath).contains("XML:com.adobe.xmp"));
}

void SaveForWebTest::metadataRemember()
{
    {
        pictura::SaveForWebDialog dialog(picture());
        child<QComboBox>(dialog, "saveForWebMetadata")->setCurrentIndex(4);
        child<QPushButton>(dialog, "saveForWebDone")->click();
    }
    pictura::SaveForWebDialog again(picture());
    QCOMPARE(child<QComboBox>(again, "saveForWebMetadata")->currentIndex(), 4);
}

void SaveForWebTest::sliceImages()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    const QImage preview =
        QImage::fromData(dialog.encoded()).convertToFormat(QImage::Format_RGBA8888);
    const int used = usedSwatch(preview, dialog.colorTableForTest());
    QVERIFY(used >= 0);
    dialog.editSwatchForTest(used, QColor(Qt::red));
    const QVector<pictura::SlicePlacement> cells = pictura::SaveForWebDialog::buildSliceCells(
        twoSlices(), QSize(64, 48), QSize(64, 48), QStringLiteral("doc"), QStringLiteral("gif"));
    QCOMPARE(cells.size(), 2);
    const QString path = dir.filePath(QStringLiteral("doc.html"));
    QVERIFY(dialog.writeSlices(path, 0, 0, cells, QStringLiteral("doc")));
    const QImage full =
        QImage::fromData(dialog.encoded()).convertToFormat(QImage::Format_RGBA8888);
    const QImage first = QImage::fromData(fileBytes(dir.filePath(QStringLiteral("images/doc_01.gif"))))
                             .convertToFormat(QImage::Format_RGBA8888);
    const QImage second = QImage::fromData(fileBytes(dir.filePath(QStringLiteral("images/doc_02.gif"))))
                              .convertToFormat(QImage::Format_RGBA8888);
    QCOMPARE(first.size(), QSize(32, 48));
    QCOMPARE(second.size(), QSize(32, 48));
    QCOMPARE(first, full.copy(0, 0, 32, 48));
    QCOMPARE(second, full.copy(32, 0, 32, 48));

    // PNG-24 is lossless: a slice must equal the matching region of the
    // image the dialog sized.
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Png24);
    const QVector<pictura::SlicePlacement> exactCells = pictura::SaveForWebDialog::buildSliceCells(
        twoSlices(), QSize(64, 48), QSize(64, 48), QStringLiteral("exact"),
        QStringLiteral("png"));
    const QString exactPath = dir.filePath(QStringLiteral("exact.html"));
    QVERIFY(dialog.writeSlices(exactPath, 1, 0, exactCells, QStringLiteral("exact")));
    const QImage exact = QImage::fromData(fileBytes(dir.filePath(QStringLiteral("images/exact_01.png"))))
                             .convertToFormat(QImage::Format_RGBA8888);
    const QImage expected =
        dialog.sized().copy(0, 0, 32, 48).convertToFormat(QImage::Format_RGBA8888);
    QCOMPARE(exact.size(), QSize(32, 48));
    for (int y = 0; y < expected.height(); ++y) {
        for (int x = 0; x < expected.width(); ++x) {
            if (qAlpha(expected.pixel(x, y)) == 0) {
                continue; // the clear corner's RGB is not meaningful
            }
            QCOMPARE(exact.pixel(x, y), expected.pixel(x, y));
        }
    }
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);

    // One user slice smaller than the canvas: auto slices fill the rest.
    auto local = pictura::test::makeMainWindow();
    QVERIFY(local != nullptr);
    QVERIFY(local->newDocument(QStringLiteral("Auto"), 64, 48, QStringLiteral("rgb"), 8,
                               QStringLiteral("white")));
    pictura::PictureView* view = local->activeView();
    QVERIFY(view);
    QVERIFY(pictura::add_user_slice(*view, 0, 0, 32, 24) >= 0);
    const ::rust::Vec<std::int32_t> flat = pictura::web_export_slices(*view);
    QVERIFY(flat.size() > 6);
    QVector<pictura::ExportSlice> resolved;
    for (qsizetype i = 0; i + 5 < flat.size(); i += 6) {
        resolved.append({flat[i], flat[i + 1], flat[i + 2], flat[i + 3], flat[i + 4],
                         flat[i + 5]});
    }
    bool userImage = false;
    bool autoImage = false;
    int area = 0;
    for (const pictura::ExportSlice& slice : resolved) {
        area += slice.width * slice.height;
        userImage |= slice.userIndex >= 0;
        autoImage |= slice.userIndex < 0;
    }
    QVERIFY(userImage);
    QVERIFY(autoImage);
    QCOMPARE(area, 64 * 48);
    const QVector<pictura::SlicePlacement> autoCells = pictura::SaveForWebDialog::buildSliceCells(
        resolved, QSize(64, 48), QSize(64, 48), QStringLiteral("auto"), QStringLiteral("gif"));
    const QString autoPath = dir.filePath(QStringLiteral("auto.html"));
    QVERIFY(dialog.writeSlices(autoPath, 0, 0, autoCells, QStringLiteral("auto")));
    for (const pictura::ExportSlice& slice : resolved) {
        const QString name =
            QStringLiteral("images/auto_%1.gif").arg(slice.number, 2, 10, QLatin1Char('0'));
        QVERIFY2(QFile::exists(dir.filePath(name)), qPrintable(name));
        QCOMPARE(QImage::fromData(fileBytes(dir.filePath(name))).size(),
                 QSize(slice.width, slice.height));
    }
}

void SaveForWebTest::sliceImageSize()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    child<QSpinBox>(dialog, "saveForWebPercent")->setValue(50);
    const QVector<pictura::SlicePlacement> cells = pictura::SaveForWebDialog::buildSliceCells(
        twoSlices(), QSize(64, 48), dialog.sized().size(), QStringLiteral("half"),
        QStringLiteral("gif"));
    QCOMPARE(cells.size(), 2);
    const QString path = dir.filePath(QStringLiteral("half.html"));
    QVERIFY(dialog.writeSlices(path, 1, 0, cells, QStringLiteral("half")));
    const QImage first = QImage::fromData(fileBytes(dir.filePath(QStringLiteral("images/half_01.gif"))));
    QCOMPARE(first.size(), QSize(16, 24));
}

void SaveForWebTest::htmlTable()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    const QVector<pictura::SlicePlacement> cells = pictura::SaveForWebDialog::buildSliceCells(
        twoSlices(), QSize(64, 48), QSize(64, 48), QStringLiteral("doc"), QStringLiteral("gif"));
    const QString path = dir.filePath(QStringLiteral("doc.html"));
    QVERIFY(dialog.writeSlices(path, 0, 0, cells, QStringLiteral("doc")));
    const QString html = QString::fromUtf8(fileBytes(path));
    QVERIFY(html.contains(QStringLiteral("<table id=\"Table_01\"")));
    QVERIFY(html.contains(QStringLiteral("images/doc_01.gif")));
    QVERIFY(html.contains(QStringLiteral("images/doc_02.gif")));
}

void SaveForWebTest::htmlOnly()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    const QVector<pictura::SlicePlacement> cells = pictura::SaveForWebDialog::buildSliceCells(
        twoSlices(), QSize(64, 48), QSize(64, 48), QStringLiteral("only"), QStringLiteral("gif"));
    const QString path = dir.filePath(QStringLiteral("only.html"));
    QVERIFY(dialog.writeSlices(path, 2, 0, cells, QStringLiteral("only")));
    QVERIFY(QFile::exists(path));
    QVERIFY(!QDir(dir.filePath(QStringLiteral("images"))).exists());
}

void SaveForWebTest::cssLayout()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    const QVector<pictura::SlicePlacement> cells = pictura::SaveForWebDialog::buildSliceCells(
        twoSlices(), QSize(64, 48), QSize(64, 48), QStringLiteral("css"), QStringLiteral("gif"));
    const QString path = dir.filePath(QStringLiteral("css.html"));
    QVERIFY(dialog.writeSlices(path, 0, 1, cells, QStringLiteral("css")));
    const QString html = QString::fromUtf8(fileBytes(path));
    QVERIFY(!html.contains(QStringLiteral("<table")));
    QVERIFY(html.contains(QStringLiteral("position:absolute")));
    QVERIFY(html.contains(QStringLiteral("left:32px")));
}

void SaveForWebTest::saveFormats()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    const QVector<pictura::SlicePlacement> cells = pictura::SaveForWebDialog::buildSliceCells(
        twoSlices(), QSize(64, 48), QSize(64, 48), QStringLiteral("fmt"), QStringLiteral("gif"));
    const QString both = dir.filePath(QStringLiteral("both.html"));
    QVERIFY(dialog.writeSlices(both, 0, 0, cells, QStringLiteral("fmt")));
    QVERIFY(QFile::exists(both));
    QVERIFY(QFile::exists(dir.filePath(QStringLiteral("images/fmt_01.gif"))));

    QTemporaryDir imagesOnly;
    QVERIFY(imagesOnly.isValid());
    const QString imagesPath = imagesOnly.filePath(QStringLiteral("images.html"));
    QVERIFY(dialog.writeSlices(imagesPath, 1, 0, cells, QStringLiteral("fmt")));
    QVERIFY(!QFile::exists(imagesPath));
    QVERIFY(QFile::exists(imagesOnly.filePath(QStringLiteral("images/fmt_01.gif"))));

    QTemporaryDir htmlOnly;
    QVERIFY(htmlOnly.isValid());
    const QString htmlPath = htmlOnly.filePath(QStringLiteral("html.html"));
    QVERIFY(dialog.writeSlices(htmlPath, 2, 0, cells, QStringLiteral("fmt")));
    QVERIFY(QFile::exists(htmlPath));
    QVERIFY(!QDir(htmlOnly.filePath(QStringLiteral("images"))).exists());
}

void SaveForWebTest::saveCancel()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("cancel.html"));
    pictura::SaveOptimizedDialog dialog(path);
    dialog.reject();
    QCOMPARE(dialog.result(), int(QDialog::Rejected));
    QVERIFY(!QFile::exists(path));
}

void SaveForWebTest::unslicedSave()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    const QString path = dir.filePath(QStringLiteral("single.gif"));
    QVERIFY(dialog.saveTo(path));
    QVERIFY(QFile::exists(path));
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("single.html"))));
    QVERIFY(!QDir(dir.filePath(QStringLiteral("images"))).exists());
}

void SaveForWebTest::perSliceOptimization()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    dialog.setExportSlices(twoSlices());
    auto* slices = child<QListWidget>(dialog, "saveForWebSlices");
    auto* format = child<QComboBox>(dialog, "saveForWebFormat");
    QVERIFY(slices && format);
    slices->setCurrentRow(0);
    format->setCurrentIndex(pictura::SaveForWebDialog::Jpeg);
    slices->setCurrentRow(1);
    format->setCurrentIndex(pictura::SaveForWebDialog::Png24);
    slices->setCurrentRow(0);
    QCOMPARE(format->currentIndex(), int(pictura::SaveForWebDialog::Jpeg));

    const QString path = dir.filePath(QStringLiteral("mixed.html"));
    QVERIFY(dialog.exportSlices(path, 0, false, QStringLiteral("mixed")));
    const QString a = dir.filePath(QStringLiteral("images/mixed_01.jpg"));
    const QString b = dir.filePath(QStringLiteral("images/mixed_02.png"));
    QCOMPARE(QImage::fromData(fileBytes(a), "JPEG").size(), QSize(32, 48));
    QCOMPARE(QImage::fromData(fileBytes(b), "PNG").size(), QSize(32, 48));
    QVERIFY(fileBytes(path).contains("images/mixed_01.jpg"));
    QVERIFY(fileBytes(path).contains("images/mixed_02.png"));
}

void SaveForWebTest::selectedSlicesOnly()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    dialog.setExportSlices(twoSlices());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Png24);
    auto* slices = child<QListWidget>(dialog, "saveForWebSlices");
    slices->setCurrentRow(1);
    pictura::WebOutputSettings settings;
    settings.layout = 1;
    dialog.setOutputSettings(settings);
    const QString path = dir.filePath(QStringLiteral("subset.html"));
    pictura::SaveOptimizedDialog save(path, nullptr, dialog.hasSelectedSlices(), settings);
    auto* selection = child<QComboBox>(save, "saveOptimizedSlices");
    QVERIFY(selection && selection->count() == 2);
    selection->setCurrentIndex(1);
    QVERIFY(save.selectedOnly());
    QVERIFY(dialog.exportSlices(path, 0, save.selectedOnly(), QStringLiteral("subset")));
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("images/subset_01.png"))));
    QVERIFY(QFile::exists(dir.filePath(QStringLiteral("images/subset_02.png"))));
    const QByteArray html = fileBytes(path);
    QVERIFY(html.contains("left:32px"));
    QVERIFY(!html.contains("subset_01"));
}

void SaveForWebTest::multiSliceControlPreservesOtherOptions()
{
    pictura::SaveForWebDialog dialog(picture());
    dialog.setExportSlices(twoSlices());
    auto* slices = child<QListWidget>(dialog, "saveForWebSlices");
    auto* format = child<QComboBox>(dialog, "saveForWebFormat");
    auto* quality = child<QSpinBox>(dialog, "saveForWebQuality");
    QVERIFY(slices && format && quality);

    slices->setCurrentRow(0);
    format->setCurrentIndex(pictura::SaveForWebDialog::Jpeg);
    slices->setCurrentRow(1);
    format->setCurrentIndex(pictura::SaveForWebDialog::Png24);
    slices->setCurrentRow(0);
    slices->selectAll();
    quality->setValue(17);

    slices->setCurrentRow(1);
    QCOMPARE(format->currentIndex(), int(pictura::SaveForWebDialog::Png24));
    slices->setCurrentRow(0);
    QCOMPARE(quality->value(), 17);
}

void SaveForWebTest::paletteEditsApplyToSelectedSlices()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    auto* format = child<QComboBox>(dialog, "saveForWebFormat");
    auto* slices = child<QListWidget>(dialog, "saveForWebSlices");
    QVERIFY(slices && format);
    format->setCurrentIndex(pictura::SaveForWebDialog::Png8);
    child<QCheckBox>(dialog, "saveForWebTransparency")->setChecked(false);
    const QString palette = dir.filePath(QStringLiteral("table.act"));
    QVERIFY(dialog.saveColorTableForTest(palette));
    dialog.setExportSlices(twoSlices());
    slices->selectAll();
    QVERIFY(dialog.loadColorTableForTest(palette));
    dialog.editSwatchForTest(0, QColor(1, 2, 3));

    const QString path = dir.filePath(QStringLiteral("palettes.html"));
    QVERIFY(dialog.exportSlices(path, 1, false, QStringLiteral("palettes")));
    const QImage left(dir.filePath(QStringLiteral("images/palettes_01.png")));
    const QImage right(dir.filePath(QStringLiteral("images/palettes_02.png")));
    QVERIFY(!left.isNull() && !right.isNull());
    QCOMPARE(left.color(0), qRgb(1, 2, 3));
    QCOMPARE(right.color(0), qRgb(1, 2, 3));
    QVERIFY(left != right);
}

void SaveForWebTest::selectedExportsKeepStableNames()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    auto* format = child<QComboBox>(dialog, "saveForWebFormat");
    auto* slices = child<QListWidget>(dialog, "saveForWebSlices");
    QVERIFY(slices && format);
    format->setCurrentIndex(pictura::SaveForWebDialog::Png24);
    auto cells = twoSlices();
    cells[0].name = cells[1].name = QStringLiteral("product");
    dialog.setExportSlices(cells);
    const QString firstPage = dir.filePath(QStringLiteral("first.html"));
    const QString secondPage = dir.filePath(QStringLiteral("second.html"));
    const QString firstImage = dir.filePath(QStringLiteral("images/product.png"));

    slices->setCurrentRow(0);
    QVERIFY(dialog.exportSlices(firstPage, 0, true, QStringLiteral("first")));
    const QByteArray firstBytes = fileBytes(firstImage);
    QVERIFY(!firstBytes.isEmpty());

    slices->setCurrentRow(1);
    QVERIFY(dialog.exportSlices(secondPage, 0, true, QStringLiteral("second")));
    QCOMPARE(fileBytes(firstImage), firstBytes);
    QVERIFY(QFile::exists(dir.filePath(QStringLiteral("images/product_2.png"))));
    QVERIFY(fileBytes(firstPage).contains("images/product.png"));
    QVERIFY(fileBytes(secondPage).contains("images/product_2.png"));
}

void SaveForWebTest::declinedOverwriteKeepsFiles()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    child<QComboBox>(dialog, "saveForWebFormat")
        ->setCurrentIndex(pictura::SaveForWebDialog::Png24);
    dialog.setExportSlices(twoSlices());
    QVERIFY(QDir(dir.path()).mkdir(QStringLiteral("images")));
    const QString path = dir.filePath(QStringLiteral("replace.html"));
    const QString second = dir.filePath(QStringLiteral("images/replace_02.png"));
    QFile existing(second);
    QVERIFY(existing.open(QIODevice::WriteOnly));
    QCOMPARE(existing.write("existing"), qint64(8));
    existing.close();

    bool asked = false;
    QTimer::singleShot(0, &dialog, [&] {
        if (auto* message = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            asked = true;
            message->reject();
        }
    });
    QVERIFY(!dialog.exportSlices(path, 0, false, QStringLiteral("replace")));
    QVERIFY(asked);
    QCOMPARE(fileBytes(second), QByteArray("existing"));
    QVERIFY(!QFile::exists(dir.filePath(QStringLiteral("images/replace_01.png"))));
    QVERIFY(!QFile::exists(path));
}

void SaveForWebTest::linkedSlicesShareIndexedPass()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    dialog.setExportSlices(twoSlices());
    auto* format = child<QComboBox>(dialog, "saveForWebFormat");
    auto* colors = child<QSpinBox>(dialog, "saveForWebColors");
    auto* slices = child<QListWidget>(dialog, "saveForWebSlices");
    format->setCurrentIndex(pictura::SaveForWebDialog::Png8);
    colors->setValue(16);
    slices->selectAll();
    child<QPushButton>(dialog, "saveForWebLinkSlices")->click();
    QVERIFY(dialog.exportSlices(dir.filePath(QStringLiteral("linked.html")), 1, false,
                                QStringLiteral("linked")));
    const QImage a(dir.filePath(QStringLiteral("images/linked_01.png")));
    const QImage b(dir.filePath(QStringLiteral("images/linked_02.png")));
    QVERIFY(!a.isNull() && !b.isNull());
    QCOMPARE(a.colorTable(), b.colorTable());

    child<QPushButton>(dialog, "saveForWebUnlinkAll")->click();
    slices->setCurrentRow(0);
    colors->setValue(4);
    slices->setCurrentRow(1);
    colors->setValue(32);
    QVERIFY(dialog.exportSlices(dir.filePath(QStringLiteral("independent.html")), 1, false,
                                QStringLiteral("independent")));
    const QImage c(dir.filePath(QStringLiteral("images/independent_01.png")));
    const QImage d(dir.filePath(QStringLiteral("images/independent_02.png")));
    QVERIFY(c.colorCount() < d.colorCount());
}

void SaveForWebTest::autoSlicesShareOptimization()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(picture());
    auto resolved = twoSlices();
    resolved[0].userIndex = -1;
    resolved[1].userIndex = -1;
    dialog.setExportSlices(resolved);
    auto* slices = child<QListWidget>(dialog, "saveForWebSlices");
    auto* format = child<QComboBox>(dialog, "saveForWebFormat");
    slices->setCurrentRow(0);
    format->setCurrentIndex(pictura::SaveForWebDialog::Png8);
    child<QSpinBox>(dialog, "saveForWebColors")->setValue(8);
    slices->setCurrentRow(1);
    QCOMPARE(format->currentIndex(), int(pictura::SaveForWebDialog::Png8));
    QVERIFY(dialog.exportSlices(dir.filePath(QStringLiteral("auto.html")), 1, false,
                                QStringLiteral("auto")));
    const QImage a(dir.filePath(QStringLiteral("images/auto_01.png")));
    const QImage b(dir.filePath(QStringLiteral("images/auto_02.png")));
    QVERIFY(!a.isNull() && !b.isNull());
    QCOMPARE(a.colorTable(), b.colorTable());
}

void SaveForWebTest::webSnapChangesPalette()
{
    QImage image(4, 4, QImage::Format_RGB32);
    image.fill(qRgb(52, 97, 150));
    pictura::SaveForWebDialog dialog(image);
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Png8);
    child<QComboBox>(dialog, "saveForWebReduction")->setCurrentIndex(2);
    auto* snap = child<QSpinBox>(dialog, "saveForWebSnap");
    QVERIFY(snap);
    snap->setValue(0);
    QCOMPARE(QImage::fromData(dialog.encoded()).pixel(0, 0), qRgb(52, 97, 150));
    snap->setValue(100);
    QCOMPARE(QImage::fromData(dialog.encoded()).pixel(0, 0), qRgb(51, 102, 153));
}

void SaveForWebTest::colorTableAcoRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::SaveForWebDialog dialog(opaquePicture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Png8);
    child<QComboBox>(dialog, "saveForWebReduction")->setCurrentIndex(2);
    dialog.addSwatchForTest(QColor(Qt::yellow));
    const auto palette = dialog.colorTableForTest();
    QVERIFY(palette.size() > 1);
    const QString path = dir.filePath(QStringLiteral("table.aco"));
    QVERIFY(dialog.saveColorTableForTest(path));
    dialog.editSwatchForTest(0, QColor(Qt::blue));
    QVERIFY(dialog.loadColorTableForTest(path));
    QCOMPARE(dialog.colorTableForTest(), palette);
    QCOMPARE(QImage::fromData(dialog.encoded()).colorTable(), palette);
}

void SaveForWebTest::namedSliceMetadataExportsSafely()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto slices = twoSlices();
    slices[0].name = slices[1].name = QStringLiteral("../product:one");
    slices[0].url = QStringLiteral("https://example.test/a?x=3&y=4");
    slices[0].alt = QStringLiteral("Demo <sample>");
    pictura::SaveForWebDialog dialog(picture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Png24);
    dialog.setExportSlices(slices);
    const QString path = dir.filePath(QStringLiteral("named.html"));
    QVERIFY(dialog.exportSlices(path, 0, false, QStringLiteral("named")));
    const auto names = QDir(dir.filePath(QStringLiteral("images"))).entryList(QDir::Files);
    QCOMPARE(names.size(), 2);
    for (const QString& name : names) {
        QVERIFY(!name.contains(QLatin1Char(':')));
        QVERIFY(fileBytes(path).contains("images/" + name.toUtf8()));
    }
    QVERIFY(fileBytes(path).contains("href=\"https://example.test/a?x=3&amp;y=4\""));
    QVERIFY(fileBytes(path).contains("alt=\"Demo &lt;sample&gt;\""));
}

void SaveForWebTest::outputSettingsRoundTrip()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::WebOutputSettings settings;
    settings.layout = 1;
    settings.cssReference = 1;
    settings.comments = false;
    settings.backgroundColor = QStringLiteral("#123456");
    settings.imageFolder = QStringLiteral("media");
    const QString portable = dir.filePath(QStringLiteral("output.json"));
    QVERIFY(pictura::writeWebOutputSettings(portable, settings));
    const auto loaded = pictura::readWebOutputSettings(portable);
    QVERIFY(loaded.has_value());
    QVERIFY(*loaded == settings);
    pictura::rememberWebOutputSettings(*loaded);
    pictura::SaveForWebDialog dialog(picture());
    QVERIFY(dialog.outputSettings() == settings);
    dialog.setExportSlices(twoSlices());
    const QString path = dir.filePath(QStringLiteral("restored.html"));
    QVERIFY(dialog.exportSlices(path, 0, false, QStringLiteral("restored")));
    const QByteArray html = fileBytes(path);
    QVERIFY(html.contains("position:absolute"));
    QVERIFY(html.contains("#123456"));
    QVERIFY(html.contains("media/restored_01"));
    QVERIFY(!html.contains("<!--"));
    pictura::rememberWebOutputSettings({});
}

void SaveForWebTest::invalidOutputSettingsKeepCurrentValues()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    pictura::WebOutputSettings settings;
    settings.layout = 1;
    pictura::rememberWebOutputSettings(settings);
    const QString path = dir.filePath(QStringLiteral("invalid.json"));
    QFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QVERIFY(file.write("{\"version\":99}") > 0);
    file.close();
    QVERIFY(!pictura::readWebOutputSettings(path).has_value());
    QVERIFY(pictura::currentWebOutputSettings() == settings);
    pictura::rememberWebOutputSettings({});
}

void SaveForWebTest::outputNamingAndBackground()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString background = dir.filePath(QStringLiteral("background.png"));
    QVERIFY(opaquePicture().save(background));
    const QString output = dir.filePath(QStringLiteral("output"));
    QVERIFY(QDir().mkpath(output));

    pictura::WebOutputSettings settings;
    settings.imageFolder = QStringLiteral("media");
    settings.fileNaming = QStringLiteral("{document}-{number}.{extension}");
    settings.backgroundImage = background;
    settings.copyBackground = true;
    pictura::SaveForWebDialog dialog(picture());
    child<QComboBox>(dialog, "saveForWebFormat")->setCurrentIndex(pictura::SaveForWebDialog::Png24);
    dialog.setExportSlices(twoSlices());
    dialog.setOutputSettings(settings);
    const QString path = output + QStringLiteral("/layout.html");
    QVERIFY(dialog.exportSlices(path, 0, false, QStringLiteral("layout")));
    QVERIFY(QFile::exists(output + QStringLiteral("/media/layout-01.png")));
    QVERIFY(QFile::exists(output + QStringLiteral("/media/background.png")));
    QVERIFY(fileBytes(path).contains("media/layout-01.png"));
    QVERIFY(fileBytes(path).contains("media/background.png"));

    const QString tiled = dir.filePath(QStringLiteral("tile"));
    QVERIFY(QDir().mkpath(tiled));
    settings.tileBackground = true;
    dialog.setOutputSettings(settings);
    const QString tiledPage = tiled + QStringLiteral("/layout.html");
    QVERIFY(dialog.exportSlices(tiledPage, 0, false, QStringLiteral("layout")));
    QVERIFY(QFile::exists(tiled + QStringLiteral("/media/background.png")));
    QVERIFY(fileBytes(tiledPage).contains("background=\"media/background.png\""));
    QVERIFY(!fileBytes(tiledPage).contains("layout-01.png"));
}

void SaveForWebTest::menuCommand()
{
    pictura::CommandRegistry* registry = window_->registry();
    QAction* action = registry->action(QString::fromLatin1(pictura::command_ids::FileSaveForWeb));
    QVERIFY(action);
    QCOMPARE(action->shortcut(), QKeySequence(QStringLiteral("Ctrl+Alt+Shift+S")));
    registry->refresh();
    QVERIFY(!action->isEnabled());
    QVERIFY(window_->newDocument(QStringLiteral("Web"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    registry->refresh();
    QVERIFY(action->isEnabled());
}

void SaveForWebTest::commandUsesUndimmedDialog()
{
    auto* registry = window_->registry();
    const QString id = QString::fromLatin1(pictura::command_ids::FileSaveForWeb);
    auto* action = registry->action(id);
    QVERIFY(action);
    QCOMPARE(action->text().remove(u'&'), QStringLiteral("Save for Web"));
    if (!window_->activeView()) {
        QVERIFY(window_->newDocument(QStringLiteral("Web"), 16, 16, QStringLiteral("rgb"), 8,
                                     QStringLiteral("white")));
    }
    registry->refresh();
    QVERIFY(action->isEnabled());
    QPushButton parentControl(window_.get());
    int parentClicks = 0;
    connect(&parentControl, &QPushButton::clicked, this, [&] { ++parentClicks; });
    window_->show();
    parentControl.show();
    bool opened = false;
    Qt::WindowModality modality = Qt::ApplicationModal;
    QString title;
    QTimer::singleShot(0, window_.get(), [&] {
        auto* dialog = window_->findChild<pictura::SaveForWebDialog*>();
        if (!dialog) {
            for (auto* other : window_->findChildren<QDialog*>()) {
                if (other->isVisible()) {
                    other->reject();
                }
            }
            return;
        }
        opened = true;
        title = dialog->windowTitle();
        modality = dialog->windowModality();
        QTest::mouseClick(&parentControl, Qt::LeftButton);
        dialog->reject();
    });
    registry->dispatch(id);
    QVERIFY(opened);
    QCOMPARE(title, QStringLiteral("Save for Web"));
    QCOMPARE(modality, Qt::NonModal);
    QCOMPARE(parentClicks, 0);
    QTest::mouseClick(&parentControl, Qt::LeftButton);
    QCOMPARE(parentClicks, 1);
}

void SaveForWebTest::largePreviewUsesLatestSelection()
{
    QImage source(1024, 512, QImage::Format_RGBA8888);
    source.fill(Qt::red);
    for (int y = 0; y < source.height(); ++y) {
        for (int x = 512; x < source.width(); ++x) {
            source.setPixelColor(x, y, Qt::blue);
        }
    }
    pictura::SaveForWebDialog dialog(source);
    dialog.setExportSlices({{0, 0, 512, 512, 1, 0}, {512, 0, 512, 512, 2, 1}});
    auto* list = child<QListWidget>(dialog, "saveForWebSlices");
    auto* format = child<QComboBox>(dialog, "saveForWebFormat");
    auto* info = child<QLabel>(dialog, "saveForWebOptimizedInfo");
    QVERIFY(list && format && info);
    list->setCurrentRow(0);
    format->setCurrentIndex(pictura::SaveForWebDialog::Png8);
    QVERIFY(dialog.colorTableForTest().isEmpty());
    QTRY_VERIFY_WITH_TIMEOUT(dialog.colorTableForTest().contains(qRgb(255, 0, 0)), 10000);

    auto* tabs = child<QTabBar>(dialog, "saveForWebTabs");
    auto* overview = child<QLabel>(dialog, "saveForWebOriginal");
    auto* overviewInfo = child<QLabel>(dialog, "saveForWebOriginalInfo");
    QVERIFY(tabs && overview && overviewInfo);
    tabs->setCurrentIndex(0);
    dialog.show();
    QTRY_VERIFY_WITH_TIMEOUT(overviewInfo->text().startsWith(QStringLiteral("Original")), 10000);
    // The full-image overview is centered. Just right of center is deep
    // inside the right slice at any supported dialog aspect ratio.
    QTest::mouseClick(overview, Qt::LeftButton, Qt::NoModifier,
                     overview->rect().center() + QPoint(8, 0));
    QCOMPARE(list->currentRow(), 1);
    tabs->setCurrentIndex(1);
    format->setCurrentIndex(pictura::SaveForWebDialog::Jpeg);
    list->setCurrentRow(0);
    list->setCurrentRow(1);
    format->setCurrentIndex(pictura::SaveForWebDialog::Gif);
    QVERIFY(dialog.colorTableForTest().isEmpty());
    const QByteArray output = dialog.encoded();
    QVERIFY(output.startsWith("GIF89a"));
    const auto exported = QImage::fromData(output);
    QCOMPARE(exported.size(), QSize(512, 512));
    QCOMPARE(exported.pixelColor(20, 20), QColor(Qt::blue));
    QTRY_VERIFY_WITH_TIMEOUT(dialog.colorTableForTest().contains(qRgb(0, 0, 255)), 10000);
    QVERIFY(!dialog.colorTableForTest().contains(qRgb(255, 0, 0)));
    QVERIFY(info->text().startsWith(QStringLiteral("GIF")));
}

PICTURA_QT_TEST_MAIN(SaveForWebTest)
#include "tst_save_for_web.moc"
