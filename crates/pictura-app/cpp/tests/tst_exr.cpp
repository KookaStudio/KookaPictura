// OpenEXR through the engine codec (#1507): Open, Open As and Place, what the
// user is told about omitted content and refused files, the OpenEXR Options
// dialog, File > Save and what it may not overwrite unasked, Revert, and the
// refusal of documents that are not 32-bit.

#include <QtTest/QtTest>

#include "commands.h"
#include "dialogs.h"
#include "exr_options_dialog.h"
#include "frame.h"
#include "frame_place.h"
#include "save_format_options.h"
#include "session.h"

#include "api/document_api.h"
#include "api/engine_bridge.h"
#include "api/paint_bridge.h"

#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QStatusBar>

#include "qt_test_support.h"

namespace {

QString fixture(const char* name)
{
    return QFINDTESTDATA(QStringLiteral("../../../../crates/pictura-codec/tests/fixtures/exr/")
                         + QString::fromLatin1(name));
}

QByteArray fileBytes(const QString& path)
{
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

bool isExrFile(const QString& path)
{
    return fileBytes(path).startsWith(QByteArray::fromHex("762f3101"));
}

bool near(QRgb a, QRgb b, int tolerance)
{
    return qAbs(qRed(a) - qRed(b)) <= tolerance && qAbs(qGreen(a) - qGreen(b)) <= tolerance
        && qAbs(qBlue(a) - qBlue(b)) <= tolerance && qAlpha(a) == qAlpha(b);
}

} // namespace

class ExrTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void openOpenAsAndPlace();
    void opensLuminanceChroma();
    void opensLayersAndParts();
    void omissionsAreReported();
    void refusalNamesTheReason();
    void optionsDialogDrivesSave();
    void optionsCancelWritesNothing();
    void refusedPlaceNamesTheReason();
    void revertReportsLikeOpen();
    void plainSaveRewritesExr();
    void plainSaveAsksBeforeLosingContent();
    void savingLayersOpensSaveAs();
    void otherDepthsAreRefused();

private:
    QString status() const { return window_->statusBar()->currentMessage(); }
    // A writable copy of a fixture.
    QString copyOf(const char* name, const QString& as)
    {
        const QString path = dir_.filePath(as);
        return QFile::copy(fixture(name), path)
                && QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner)
            ? path
            : QString();
    }
    void closeActive() { window_->closeDocument(window_->activeDocumentIndex(), false); }

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    QTemporaryDir dir_;
};

void ExrTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(dir_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
}

void ExrTest::cleanup()
{
    window_->setSaveFormatDialogForTest(nullptr);
    window_->setWarningDriverForTest(nullptr);
    pictura::setSaveFileNameProviderForTest({});
    while (window_->activeDocumentIndex() >= 0) {
        closeActive();
    }
}

// Open and Open As on a `.dat` copy give the 32-bit document with the file's
// linear values; Place brings in the same colours.
void ExrTest::openOpenAsAndPlace()
{
    const QString source = fixture("rgb-half.exr");
    QVERIFY(!source.isEmpty());
    QVERIFY(window_->openImagePath(source));
    pictura::PictureView* opened = window_->activeView();
    QCOMPARE(opened->document_width(), 16);
    QCOMPARE(opened->document_height(), 12);
    QCOMPARE(pictura::document_api::documentDepthBits(*opened), 32);
    auto pixel = pictura::hdr_scene_pixel(*opened, 8, 4);
    QCOMPARE(pixel.size(), size_t(4));
    QCOMPARE(pixel[0], 2.0);
    QCOMPARE(pixel[1], 0.25);
    QCOMPARE(pixel[2], 0.75);
    // 0.25 and 0.75 in linear light are 137 and 225 in sRGB.
    const QRgb shown = opened->sample_argb(8, 4);
    closeActive();

    const QString dat = dir_.filePath(QStringLiteral("picture.dat"));
    QVERIFY(QFile::copy(source, dat));
    const int filter = int(pictura::openAsFileFilters().indexOf(QStringLiteral("OpenEXR (*.EXR)")));
    QVERIFY(filter >= 0);
    QVERIFY(window_->openAsPath(dat, filter));
    pixel = pictura::hdr_scene_pixel(*window_->activeView(), 8, 4);
    QCOMPARE(pixel.size(), size_t(4));
    QCOMPARE(pixel[0], 2.0);
    QCOMPARE(window_->activeView()->sample_argb(8, 4), shown);
    closeActive();

    QVERIFY(pictura::openFileFilters().first().contains(QStringLiteral("*.EXR")));
    QVERIFY(window_->newDocument(QStringLiteral("Host"), 16, 12, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* host = window_->activeView();
    QVERIFY(!host->place_image(source).isEmpty());
    QVERIFY(near(host->sample_argb(8, 4), qRgb(255, 137, 225), 2));
}

// Subsampled chroma (#2067): the generator's hue at 0.25 + (x + y) / 16.
void ExrTest::opensLuminanceChroma()
{
    QVERIFY2(window_->openImagePath(fixture("yc-window.exr")), qPrintable(status()));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view);
    for (const auto& [x, y] : {std::pair(0, 0), std::pair(7, 4), std::pair(14, 10)}) {
        const auto pixel = pictura::hdr_scene_pixel(*view, x, y);
        QCOMPARE(pixel.size(), size_t(4));
        const double level = 0.25 + (x + 2 + y + 2) / 16.0;
        QVERIFY(qAbs(pixel[0] - level) < 0.003);
        QVERIFY(qAbs(pixel[1] - level * 0.5) < 0.003);
        QVERIFY(qAbs(pixel[2] - level * 1.5) < 0.003);
    }
}

// Every image is a layer (#2068): the main one shows and is active, and a
// hidden one can be shown. Place still brings in the main image alone.
void ExrTest::opensLayersAndParts()
{
    const QString path = fixture("parts.exr");
    QVERIFY2(window_->openImagePath(path), qPrintable(status()));
    QVERIFY2(status().contains(QStringLiteral("depth.Z")), qPrintable(status()));
    pictura::PictureView* view = window_->activeView();
    QStringList names;
    int main = -1;
    int small = -1;
    for (int i = 0; i < view->layer_count(); ++i) {
        const QString name = view->layer_name(i);
        names << name;
        main = name == QStringLiteral("beauty") ? i : main;
        small = name == QStringLiteral("small") ? i : small;
        QCOMPARE(view->layer_visible(i), name == QStringLiteral("beauty"));
    }
    names.sort();
    QCOMPARE(names, QStringList({"beauty", "light.glow", "small", "wide"}));
    QVERIFY(view->active_layer_visible());

    // Premultiplied half floats: near the formula at (9, 5), not equal to it.
    auto pixel = pictura::hdr_scene_pixel(*view, 9, 5);
    QVERIFY(qAbs(pixel[0] - 2.25) < 0.01);
    view->set_layer_visible(small, true);
    pixel = pictura::hdr_scene_pixel(*view, 9, 5);
    QCOMPARE(pixel[0], 1.25);
    QCOMPARE(pixel[1], 0.125);
    view->set_layer_visible(small, false);
    closeActive();

    QVERIFY(window_->newDocument(QStringLiteral("Host"), 16, 12, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* host = window_->activeView();
    const int before = host->layer_count();
    QVERIFY(!host->place_image(path).isEmpty());
    QCOMPARE(host->layer_count(), before + 1);
    // 0.375 in linear light is 165 in sRGB.
    QVERIFY(near(host->sample_argb(11, 5), qRgb(255, 165, 255), 2));
}

void ExrTest::omissionsAreReported()
{
    QVERIFY(window_->openImagePath(fixture("multipart.exr")));
    QVERIFY2(status().contains(QStringLiteral("depth.Z, beauty.N.X")), qPrintable(status()));
    // Set apart from the depth and profile notices before it.
    QVERIFY2(status().contains(QStringLiteral("preserved; Part of the OpenEXR file")), qPrintable(status()));
}

void ExrTest::refusalNamesTheReason()
{
    const int documents = window_->documentCount();
    const std::pair<const char*, const char*> refused[] = {
        {"subsampled-rgb.exr", "subsampling"},
        {"deep.exr", "deep"},
        {"depth.exr", "without an RGB or luminance image"},
    };
    const int filter = int(pictura::openAsFileFilters().indexOf(QStringLiteral("OpenEXR (*.EXR)")));
    for (const auto& [name, reason] : refused) {
        const QString file = QString::fromLatin1(name);
        for (const bool openAs : {false, true}) {
            window_->statusBar()->clearMessage();
            QVERIFY(!(openAs ? window_->openAsPath(fixture(name), filter)
                             : window_->openImagePath(fixture(name))));
            QCOMPARE(window_->documentCount(), documents);
            QVERIFY2(status().contains(file), qPrintable(status()));
            QVERIFY2(status().contains(QString::fromLatin1(reason)), qPrintable(status()));
        }
    }
}

void ExrTest::refusedPlaceNamesTheReason()
{
    QVERIFY(window_->newDocument(QStringLiteral("Host"), 16, 12, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    QString summary;
    QTimer answer;
    connect(&answer, &QTimer::timeout, this, [&summary] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* box = qobject_cast<QMessageBox*>(widget);
            if (box && box->isVisible()
                && box->objectName() == QStringLiteral("placeSummaryDialog")) {
                summary = box->text();
                box->accept();
            }
        }
    });
    answer.start(10);
    pictura::placeDocuments(*window_, {fixture("subsampled-rgb.exr"), fixture("deep.exr")});
    QVERIFY2(summary.contains(QStringLiteral("subsampled-rgb.exr: ")), qPrintable(summary));
    QVERIFY2(summary.contains(QStringLiteral("subsampling")), qPrintable(summary));
    QVERIFY2(summary.contains(QStringLiteral("deep OpenEXR")), qPrintable(summary));
}

void ExrTest::revertReportsLikeOpen()
{
    const QString path = copyOf("multipart.exr", QStringLiteral("revert.exr"));
    QVERIFY(!path.isEmpty());
    QVERIFY(window_->openImagePath(path));
    window_->statusBar()->clearMessage();
    QVERIFY(window_->revertActive());
    QVERIFY2(status().contains(QStringLiteral("depth.Z")), qPrintable(status()));
    // The reverted document still knows what its file holds.
    const QByteArray before = fileBytes(path);
    QVERIFY(!window_->saveActive(false));
    QCOMPARE(fileBytes(path), before);

    QVERIFY(QFile::remove(path));
    QVERIFY(QFile::copy(fixture("deep.exr"), path));
    window_->statusBar()->clearMessage();
    QVERIFY(!window_->revertActive());
    QVERIFY2(status().contains(QStringLiteral("deep")), qPrintable(status()));
}

// The dialog's controls set the options, the options drive the encoder, and
// they are remembered.
void ExrTest::optionsDialogDrivesSave()
{
    pictura::ExrOptionsDialog dialog(pictura::default_save_options());
    auto* pixelType = dialog.findChild<QComboBox*>(QStringLiteral("exrOptionsPixelType"));
    auto* compression = dialog.findChild<QComboBox*>(QStringLiteral("exrOptionsCompression"));
    QVERIFY(pixelType && compression);
    QVERIFY(!dialog.half());
    QCOMPARE(dialog.compression(), 3);
    QCOMPARE(compression->count(), 10);
    pixelType->setCurrentIndex(1);
    compression->setCurrentIndex(4);

    QVERIFY(window_->openImagePath(fixture("rgb-float-zip.exr")));
    pictura::SaveFormatKind seen = pictura::SaveFormatKind::None;
    window_->setSaveFormatDialogForTest(
        [&dialog, &seen](pictura::SaveFormatKind kind, pictura::SaveFormatOptions& options) {
            seen = kind;
            options.exrHalf = dialog.half();
            options.exrCompression = dialog.compression();
            return true;
        });
    const QString path = dir_.filePath(QStringLiteral("options.exr"));
    QVERIFY(window_->saveActiveAsWithOptions(path));
    QCOMPARE(seen, pictura::SaveFormatKind::Exr);
    QVERIFY(isExrFile(path));
    const QByteArray bytes = fileBytes(path);
    // The attribute's name, type and size, then the PIZ code.
    const QByteArray attribute("compression\0compression\0\x01\0\0\0\x04", 29);
    QVERIFY(bytes.contains(attribute));
    // The channel's name, then the half-float type code.
    QVERIFY(bytes.contains(QByteArray("R\0\x01\0\0\0", 6)));

    const pictura::SaveFormatOptions stored =
        pictura::saveFormatOptionsFromJson(pictura::loadSession().saveFormatOptions);
    QVERIFY(stored.exrHalf);
    QCOMPARE(stored.exrCompression, 4);
    closeActive();
    QVERIFY(window_->openImagePath(path));
    QCOMPARE(pictura::hdr_scene_pixel(*window_->activeView(), 8, 4)[0], 2.0);
}

void ExrTest::optionsCancelWritesNothing()
{
    QVERIFY(window_->openImagePath(fixture("rgb-half.exr")));
    pictura::PictureView* view = window_->activeView();
    const QString pathBefore = pictura::document_api::filePath(*view);
    const int historyBefore = view->history_count();
    window_->setSaveFormatDialogForTest(
        [](pictura::SaveFormatKind, pictura::SaveFormatOptions&) { return false; });
    const QString path = dir_.filePath(QStringLiteral("cancelled.exr"));
    QVERIFY(!window_->saveActiveAsWithOptions(path));
    QVERIFY(!QFileInfo::exists(path));
    QCOMPARE(pictura::document_api::filePath(*view), pathBefore);
    QVERIFY(!view->is_dirty());
    QCOMPARE(view->history_count(), historyBefore);
}

// File > Save on an opened OpenEXR file rewrites it with the edit, keeping the
// values above 1 outside it.
void ExrTest::plainSaveRewritesExr()
{
    const QString path = dir_.filePath(QStringLiteral("plain.exr"));
    QVERIFY(QFile::copy(fixture("rgb-half.exr"), path));
    QVERIFY(QFile::setPermissions(path, QFile::ReadOwner | QFile::WriteOwner));
    QVERIFY(window_->openImagePath(path));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view->select_rect(0, 0, 4, 4, QStringLiteral("new"), 0.0));
    pictura::edit_fill(*view, qRgb(200, 30, 90), -1, QStringLiteral("normal"), 100, false);
    view->deselect();
    QVERIFY(view->is_dirty());
    const auto edited = pictura::hdr_scene_pixel(*view, 1, 1);
    const auto kept = pictura::hdr_scene_pixel(*view, 12, 8);
    QCOMPARE(kept[0], 3.0);
    QVERIFY2(edited[0] > 0.7, "the fill reaches the float samples");
    QVERIFY(window_->saveActive(false));
    QVERIFY(!view->is_dirty());
    QVERIFY(isExrFile(path));
    // The file's own half floats and no compression, not the remembered options.
    const QByteArray bytes = fileBytes(path);
    QVERIFY(bytes.contains(QByteArray("R\0\x01\0\0\0", 6)));
    QVERIFY(bytes.contains(QByteArray("compression\0compression\0\x01\0\0\0\0", 29)));
    closeActive();

    QVERIFY(window_->openImagePath(path));
    view = window_->activeView();
    const auto savedEdit = pictura::hdr_scene_pixel(*view, 1, 1);
    const auto savedKept = pictura::hdr_scene_pixel(*view, 12, 8);
    for (size_t c = 0; c < 4; ++c) {
        QVERIFY(qAbs(savedEdit[c] - edited[c]) < 1e-3);
        QVERIFY(qAbs(savedKept[c] - kept[c]) < 1e-3);
    }
}

// File > Save on a file with content that was not opened, or with pixels off
// the canvas, asks first; without a user it refuses. Save As leaves the file
// alone and stops the question.
void ExrTest::plainSaveAsksBeforeLosingContent()
{
    const std::pair<const char*, const char*> files[] = {
        {"multipart.exr", "depth.Z"},
        {"overscan.exr", "outside the display window"},
    };
    for (const auto& [name, lost] : files) {
        const QString path = copyOf(name, QStringLiteral("keep-") + QString::fromLatin1(name));
        QVERIFY(!path.isEmpty());
        const QByteArray before = fileBytes(path);
        int asked = 0;
        QString text;
        bool accept = false;
        window_->setWarningDriverForTest([&](const QString&, const QString& message) {
            ++asked;
            text = message;
            return accept;
        });

        QVERIFY(window_->openImagePath(path));
        QVERIFY(!window_->saveActive(true));
        QCOMPARE(asked, 1);
        QVERIFY2(text.contains(QString::fromLatin1(lost)), qPrintable(text));
        QCOMPARE(fileBytes(path), before);

        window_->statusBar()->clearMessage();
        QVERIFY(!window_->saveActive(false));
        QVERIFY(!window_->saveActiveAsWithRememberedOptions(path));
        QCOMPARE(asked, 1);
        QVERIFY2(status().contains(QString::fromLatin1(lost)), qPrintable(status()));
        QCOMPARE(fileBytes(path), before);

        const QString other = dir_.filePath(QStringLiteral("other-") + QString::fromLatin1(name));
        QVERIFY(window_->saveActiveAsWithRememberedOptions(other));
        QVERIFY(window_->saveActive(true));
        QCOMPARE(asked, 1);
        QCOMPARE(fileBytes(path), before);
        closeActive();

        accept = true;
        QVERIFY(window_->openImagePath(path));
        QVERIFY(window_->saveActive(true));
        QCOMPARE(asked, 2);
        QVERIFY(fileBytes(path) != before);
        // The file is now what the document holds.
        QVERIFY(window_->saveActive(true));
        QCOMPARE(asked, 2);
        closeActive();
    }
}

// A layered document does not fit a flat file, so File > Save opens Save As
// with Photoshop chosen (#2068). Picking the same OpenEXR file warns first, and
// a save without a user refuses.
void ExrTest::savingLayersOpensSaveAs()
{
    const QString path = copyOf("layers.exr", QStringLiteral("layers.exr"));
    QVERIFY(!path.isEmpty());
    const QByteArray before = fileBytes(path);
    QVERIFY(window_->openImagePath(path));
    QCOMPARE(window_->activeView()->layer_count(), 2);

    window_->statusBar()->clearMessage();
    QVERIFY(!window_->saveActiveAsWithRememberedOptions(path));
    QVERIFY2(status().contains(QStringLiteral("1 other layer")), qPrintable(status()));

    int prompts = 0;
    QString offered;
    QString answer;
    pictura::setSaveFileNameProviderForTest(
        [&](QWidget*, const QString&, const QString&, const QStringList& filters,
            QString* selected) {
            ++prompts;
            offered = selected ? *selected : QString();
            if (selected && !answer.isEmpty()) {
                *selected = filters.at(filters.indexOf(QStringLiteral("OpenEXR (*.EXR)")));
            }
            return answer;
        });
    QVERIFY(!window_->saveActive(true));
    QCOMPARE(prompts, 1);
    QVERIFY2(offered.contains(QStringLiteral("*.PSD")), qPrintable(offered));
    QCOMPARE(fileBytes(path), before);

    int warnings = 0;
    bool accept = false;
    window_->setWarningDriverForTest([&](const QString&, const QString&) {
        ++warnings;
        return accept;
    });
    window_->setSaveFormatDialogForTest(
        [](pictura::SaveFormatKind, pictura::SaveFormatOptions&) { return true; });
    answer = path;
    QVERIFY(!window_->saveActive(true));
    QCOMPARE(warnings, 1);
    QCOMPARE(fileBytes(path), before);
    accept = true;
    QVERIFY(window_->saveActive(true));
    QVERIFY(fileBytes(path) != before);
    closeActive();
    QVERIFY(window_->openImagePath(path));
    QCOMPARE(window_->activeView()->layer_count(), 1);
}

// Every save route refuses an 8-bit or 16-bit document with the way out, and
// writes nothing.
void ExrTest::otherDepthsAreRefused()
{
    int warnings = 0;
    QString text;
    window_->setWarningDriverForTest([&](const QString&, const QString& message) {
        ++warnings;
        text = message;
        return true;
    });
    window_->setSaveFormatDialogForTest(
        [](pictura::SaveFormatKind, pictura::SaveFormatOptions&) { return true; });
    QVERIFY(window_->newDocument(QStringLiteral("Eight"), 16, 12, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    const QString path = dir_.filePath(QStringLiteral("refused.exr"));
    QVERIFY(!window_->saveActiveAsWithOptions(path));
    QCOMPARE(warnings, 1);
    QVERIFY(text.contains(QStringLiteral("32 Bits/Channel")));

    pictura::setSaveFileNameProviderForTest(
        [path](QWidget*, const QString&, const QString&, const QStringList& filters,
               QString* selected) {
            if (selected) {
                *selected = filters.at(filters.indexOf(QStringLiteral("OpenEXR (*.EXR)")));
            }
            return path;
        });
    QVERIFY(!window_->saveCopyWithDialog());
    QCOMPARE(warnings, 2);

    pictura::CommandParams params;
    params.values = QJsonObject{{QStringLiteral("as"), QStringLiteral("EXR")},
                                {QStringLiteral("in"), path}};
    window_->statusBar()->clearMessage();
    window_->registry()->executeRecorded(QStringLiteral("file.saveAs"), params);
    QCOMPARE(warnings, 2);
    QVERIFY(!QFileInfo::exists(path));
    closeActive();

    // An opened file converted to another depth keeps its bytes.
    const QString converted = dir_.filePath(QStringLiteral("converted.exr"));
    QVERIFY(QFile::copy(fixture("rgb-half.exr"), converted));
    QVERIFY(QFile::setPermissions(converted, QFile::ReadOwner | QFile::WriteOwner));
    const QByteArray before = fileBytes(converted);
    QVERIFY(window_->openImagePath(converted));
    QVERIFY(window_->activeView()->convert_depth(16, 0.0, 1.0));
    QVERIFY(!window_->saveActive(false));
    QVERIFY2(status().contains(QStringLiteral("32 Bits/Channel")), qPrintable(status()));
    QCOMPARE(fileBytes(converted), before);
}

PICTURA_QT_TEST_MAIN(ExrTest)
#include "tst_exr.moc"
