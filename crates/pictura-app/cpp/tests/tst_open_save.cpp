// Open/Save fixes (#874, #875): a raster open records its path, the Save As
// filter owns the extension, and JPEG/TIFF keep the document metadata.

#include <QtTest/QtTest>

#include "dialogs.h"
#include "api/layers_bridge.h"
#include "frame.h"

#include "api/view_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QDir>
#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonDocument>
#include <QtCore/QJsonObject>
#include <QtCore/QProcess>
#include <QtCore/QStandardPaths>
#include <QtCore/QTemporaryDir>
#include <QtGui/QImage>
#include <QtGui/QImageReader>

#include "qt_test_support.h"

class OpenSaveTest : public QObject {
    Q_OBJECT

private slots:
    void rasterOpenKeepsFilePath();
    void chosenFormatWinsOverTypedSuffix();
    void rasterSaveKeepsFileInfo();
    void untitledSaveRequestsPath();
    void saveAsDefaultsToImportedFormat();
    void layeredFlatSaveWarnsAndFlattens();
    void layeredRasterDefaultsToPsd();
    void layeredRasterSaveOpensSaveAs();
    void misnamedFileSaveOpensSaveAs();
    void revertReadsMisnamedFilesByContent();

private:
    pictura::test::ScopedStateHome stateHome_;
};

void OpenSaveTest::rasterOpenKeepsFilePath()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString path = dir.filePath(QStringLiteral("source.png"));
    QImage image(16, 16, QImage::Format_RGBA8888);
    image.fill(QColor(10, 20, 30));
    QVERIFY(image.save(path));
    const QByteArray before = [&path] {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }();

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->openDocumentAtPath(path));
    QCOMPARE(window->documentCount(), 1);
    QCOMPARE(window->documentPath(0), path);

    pictura::PictureView* view = window->viewAt(0);
    QVERIFY(view);
    view->set_active_layer(QStringLiteral("0"));
    QVERIFY(view->begin_paint(0xFFFF0000u, 0xFFFFFFFFu, 8, 100, 100, 0, 100, 100, 25,
                              QStringLiteral("normal"), false, false));
    QVERIFY(view->paint_dab(8.0, 8.0, 1.0));
    QVERIFY(view->end_paint());
    QVERIFY(window->isDocumentDirty(0));

    QVERIFY2(window->saveActive(), "Save writes the recorded path without Save As");
    QFile saved(path);
    QVERIFY(saved.open(QIODevice::ReadOnly));
    QVERIFY2(saved.readAll() != before, "the source file is rewritten in place");
    QVERIFY2(window->revertActive(), "Revert is available for a raster open");
}

void OpenSaveTest::chosenFormatWinsOverTypedSuffix()
{
    const QStringList& filters = pictura::saveFileFilters();
    const int png = filters.indexOf(QStringLiteral("PNG (*.PNG)"));
    QVERIFY(png >= 0);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    const QString typed = dir.filePath(QStringLiteral("report.jpg"));
    const QString normalized = pictura::pathForSaveFilter(typed, png, 0);
    QCOMPARE(normalized, dir.filePath(QStringLiteral("report.png")));
    QCOMPARE(pictura::pathForSaveFilter(typed, filters.size() - 1, 0), typed);

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->newDocument(QStringLiteral("Save"), 8, 8, QStringLiteral("rgb"), 8,
                                QStringLiteral("white")));
    QVERIFY(window->saveActiveAs(normalized));
    QVERIFY2(QFileInfo::exists(normalized), "the PNG is written");
    QVERIFY2(!QFileInfo::exists(typed), "the typed suffix does not win");
    QImageReader reader(normalized);
    QCOMPARE(reader.format(), QByteArrayLiteral("png"));
}

void OpenSaveTest::rasterSaveKeepsFileInfo()
{
    const QString exiftool = QStandardPaths::findExecutable(QStringLiteral("exiftool"));
    if (exiftool.isEmpty()) {
        QSKIP("exiftool is not installed");
    }
    QString fixture =
        QFINDTESTDATA("../../../../crates/pictura-codec/tests/fixtures/metadata.psd");
    if (fixture.isEmpty()) {
        QDir dir(QCoreApplication::applicationDirPath());
        for (int i = 0; i < 6 && fixture.isEmpty(); ++i) {
            const QString candidate =
                dir.filePath(QStringLiteral("crates/pictura-codec/tests/fixtures/metadata.psd"));
            if (QFileInfo::exists(candidate)) {
                fixture = candidate;
            } else if (!dir.cdUp()) {
                break;
            }
        }
    }
    if (fixture.isEmpty()) {
        QSKIP("metadata.psd fixture not found");
    }
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->openDocumentAtPath(fixture));

    for (const QString& suffix : {QStringLiteral("jpg"), QStringLiteral("tif")}) {
        const QString out = dir.filePath(QStringLiteral("metadata.") + suffix);
        QVERIFY(window->saveActiveAs(out));
        QProcess tool;
        tool.start(exiftool, {QStringLiteral("-j"), QStringLiteral("-Title"),
                              QStringLiteral("-ObjectName"), QStringLiteral("-Make"), out});
        QVERIFY(tool.waitForFinished(30000));
        const QJsonDocument json = QJsonDocument::fromJson(tool.readAllStandardOutput());
        QVERIFY(json.isArray());
        const QJsonObject fields = json.array().first().toObject();
        QCOMPARE(fields.value(QStringLiteral("Title")).toString(),
                 QStringLiteral("Fixture Title"));
        QCOMPARE(fields.value(QStringLiteral("ObjectName")).toString(),
                 QStringLiteral("Fixture Title"));
        QCOMPARE(fields.value(QStringLiteral("Make")).toString(),
                 QStringLiteral("ACME Cameras"));
    }
}

namespace {

struct SavePicker {
    explicit SavePicker(pictura::SaveFileNameProvider provider)
    {
        pictura::setSaveFileNameProviderForTest(std::move(provider));
    }
    ~SavePicker() { pictura::setSaveFileNameProviderForTest({}); }
};

bool writePng(const QString& path)
{
    QImage image(16, 16, QImage::Format_RGBA8888);
    image.fill(Qt::white);
    return image.save(path);
}

QString selectedSaveFilter(pictura::PicturaMainWindow& window, bool saveAs)
{
    QString filter;
    SavePicker picker([&](QWidget*, const QString&, const QString&, const QStringList&,
                         QString* selected) {
        if (selected) {
            filter = *selected;
        }
        return QString();
    });
    if (saveAs) {
        window.saveAsWithDialog();
    } else {
        window.saveActive();
    }
    return filter;
}

} // namespace

void OpenSaveTest::untitledSaveRequestsPath()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->newDocument(QStringLiteral("Untitled"), 16, 16, QStringLiteral("rgb"), 8,
                                QStringLiteral("white")));
    QVERIFY(!selectedSaveFilter(*window, false).isEmpty());
    QVERIFY(window->documentPath(0).isEmpty());
}

void OpenSaveTest::saveAsDefaultsToImportedFormat()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("source.png"));
    QVERIFY(writePng(path));
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->openDocumentAtPath(path));
    QVERIFY(selectedSaveFilter(*window, true).contains(QStringLiteral("*.PNG")));
}

void OpenSaveTest::layeredFlatSaveWarnsAndFlattens()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("flat.png"));
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->newDocument(QStringLiteral("Layered"), 16, 16, QStringLiteral("rgb"), 8,
                                QStringLiteral("white")));
    QVERIFY(!window->activeView()->add_solid_fill(0xff2244aau).isEmpty());
    int warnings = 0;
    window->setFeatureWarningForTest([&] { ++warnings; return true; });
    window->setSaveFormatDialogForTest([](auto, auto&) { return true; });
    SavePicker picker([&](QWidget*, const QString&, const QString&, const QStringList&,
                         QString* selected) {
        *selected = QStringLiteral("PNG (*.PNG)");
        return path;
    });
    QVERIFY(window->saveAsWithDialog());
    QCOMPARE(warnings, 1);
    QImageReader reader(path);
    QCOMPARE(reader.format(), QByteArrayLiteral("png"));
    QCOMPARE(reader.read().pixelColor(8, 8), QColor(0x22, 0x44, 0xaa));
}

void OpenSaveTest::layeredRasterDefaultsToPsd()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("source.png"));
    QVERIFY(writePng(path));
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->openDocumentAtPath(path));
    QVERIFY(!window->activeView()->add_solid_fill(0xff2244aau).isEmpty());
    QVERIFY(selectedSaveFilter(*window, true).contains(QStringLiteral("*.PSD")));
}

void OpenSaveTest::layeredRasterSaveOpensSaveAs()
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("source.png"));
    QVERIFY(writePng(path));
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window->openDocumentAtPath(path));
    QVERIFY(!window->activeView()->add_solid_fill(0xff2244aau).isEmpty());
    QVERIFY(selectedSaveFilter(*window, false).contains(QStringLiteral("*.PSD")));
    QCOMPARE(QImage(path).pixelColor(8, 8), QColor(Qt::white));
    QVERIFY(window->isDocumentDirty(0));
}

// dl_save_unknown_extension
void OpenSaveTest::misnamedFileSaveOpensSaveAs()
{
    QTemporaryDir dir;
    const int png = int(pictura::openAsFileFilters().indexOf(QStringLiteral("PNG (*.PNG)")));
    QVERIFY(png >= 0);
    auto window = pictura::test::makeMainWindow();
    for (const QString& name : {QStringLiteral("renamed.dat"), QStringLiteral("renamed")}) {
        const QString path = dir.filePath(name);
        QImage image(16, 16, QImage::Format_RGBA8888);
        image.fill(Qt::white);
        QVERIFY(image.save(path, "PNG"));
        QFile file(path);
        QVERIFY(file.open(QIODevice::ReadOnly));
        const QByteArray before = file.readAll();
        file.close();
        QVERIFY(window->openAsPath(path, png));
        const int index = window->activeDocumentIndex();

        QVERIFY2(!selectedSaveFilter(*window, false).isEmpty(), "Save opens Save As");
        QCOMPARE(window->documentPath(index), path);

        const QString target = dir.filePath(name + QStringLiteral("-saved.png"));
        SavePicker picker([&](QWidget*, const QString&, const QString&, const QStringList&,
                             QString* selected) {
            *selected = QStringLiteral("PNG (*.PNG)");
            return target;
        });
        window->setSaveFormatDialogForTest([](auto, auto&) { return true; });
        QVERIFY(window->saveActive());
        QCOMPARE(QImageReader(target).format(), QByteArrayLiteral("png"));
        QCOMPARE(window->documentPath(index), target);
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), before);
    }
}

// dl_revert_by_content
void OpenSaveTest::revertReadsMisnamedFilesByContent()
{
    QTemporaryDir dir;
    const QStringList& types = pictura::openAsFileFilters();
    auto window = pictura::test::makeMainWindow();

    const QString psd = dir.filePath(QStringLiteral("renamed.dat"));
    QVERIFY(QFile::copy(
        QFINDTESTDATA("../../../../crates/pictura-codec/tests/fixtures/two_layers.psd"), psd));
    QVERIFY(window->openAsPath(psd, 0));
    QCOMPARE(window->activeView()->layer_count(), 2);
    QVERIFY(window->activeView()->remove_layer(1));
    QVERIFY(window->revertActive());
    QCOMPARE(window->activeView()->layer_count(), 2);
    QVERIFY(!window->isDocumentDirty(window->activeDocumentIndex()));

    const QString png = dir.filePath(QStringLiteral("image.psd"));
    QImage image(16, 16, QImage::Format_RGBA8888);
    image.fill(Qt::white);
    QVERIFY(image.save(png, "PNG"));
    QVERIFY(window->openAsPath(png, int(types.indexOf(QStringLiteral("PNG (*.PNG)")))));
    QVERIFY(!window->activeView()->add_solid_fill(0xff2244aau).isEmpty());
    QVERIFY(window->revertActive());
    QCOMPARE(window->activeView()->layer_count(), 1);
    QCOMPARE(window->activeView()->sample_argb(8, 8), 0xffffffffu);
}

PICTURA_QT_TEST_MAIN(OpenSaveTest)
#include "tst_open_save.moc"
