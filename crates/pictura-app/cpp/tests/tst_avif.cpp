// AVIF through the engine codec (#1834): Open, Open As and Place without a Qt
// AVIF plugin, content-based detection, and Save As through the AVIF Options
// dialog.

#include <QtTest/QtTest>

#include "avif_options_dialog.h"
#include "dialogs.h"
#include "frame.h"
#include "save_format_options.h"
#include "session.h"

#include "api/document_api.h"
#include "api/paint_bridge.h"

#include <QtCore/QFile>
#include <QtCore/QFileInfo>
#include <QtCore/QTemporaryDir>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>

#include "qt_test_support.h"

namespace {

QString fixture(const char* name)
{
    return QFINDTESTDATA(QStringLiteral("../../../../crates/pictura-codec/tests/fixtures/avif/")
                         + QString::fromLatin1(name));
}

bool isAvifFile(const QString& path)
{
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return false;
    }
    const QByteArray head = file.read(12);
    return head.mid(4, 4) == "ftyp" && head.mid(8, 4) == "avif";
}

// A tolerance comparison for lossy output and placement.
bool near(QRgb a, QRgb b, int tolerance)
{
    return qAbs(qRed(a) - qRed(b)) <= tolerance && qAbs(qGreen(a) - qGreen(b)) <= tolerance
        && qAbs(qBlue(a) - qBlue(b)) <= tolerance && qAlpha(a) == qAlpha(b);
}

} // namespace

class AvifTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void openOpenAsAndPlace();
    void contentDeterminesFormat();
    void optionsDialogDrivesSave();
    void optionsCancelWritesNothing();
    void plainSaveReusesAvif();

private:
    pictura::PictureView* newPainted();
    void closeActive() { window_->closeDocument(window_->activeDocumentIndex(), false); }

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    QTemporaryDir dir_;
};

void AvifTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(dir_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    window_->setProfileDialogForTest([](bool, bool&) { return true; });
    window_->setWarningDriverForTest([](const QString&, const QString&) { return true; });
}

// A 16 x 12 RGB document with a coloured block, so pixels differ by position.
pictura::PictureView* AvifTest::newPainted()
{
    if (!window_->newDocument(QStringLiteral("Avif"), 16, 12, QStringLiteral("rgb"), 8,
                              QStringLiteral("white"))) {
        return nullptr;
    }
    pictura::PictureView* view = window_->activeView();
    view->select_all();
    pictura::edit_fill(*view, qRgb(40, 140, 220), -1, QStringLiteral("normal"), 100, false);
    view->deselect();
    return view;
}

// Open, Open As AVIF on a `.dat` copy, and Place each show the fixture's pixels
// through the engine decoder.
void AvifTest::openOpenAsAndPlace()
{
    const QString source = fixture("rgb8-444.avif");
    QVERIFY(!source.isEmpty());
    QVERIFY(window_->openImagePath(source));
    pictura::PictureView* opened = window_->activeView();
    QCOMPARE(opened->document_width(), 16);
    QCOMPARE(opened->document_height(), 12);
    QCOMPARE(pictura::document_api::documentDepthBits(*opened), 8);
    const QRgb corner = opened->sample_argb(0, 0);
    const QRgb far = opened->sample_argb(15, 11);
    QVERIFY(corner != far);
    closeActive();

    const QString dat = dir_.filePath(QStringLiteral("picture.dat"));
    QVERIFY(QFile::copy(source, dat));
    const int filter = int(pictura::openAsFileFilters().indexOf(QStringLiteral("AVIF (*.AVIF)")));
    QVERIFY(filter >= 0);
    QVERIFY(window_->openAsPath(dat, filter));
    QCOMPARE(window_->activeView()->document_width(), 16);
    QCOMPARE(window_->activeView()->sample_argb(0, 0), corner);
    closeActive();

    QVERIFY(window_->newDocument(QStringLiteral("Host"), 16, 12, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* host = window_->activeView();
    QVERIFY(!host->place_image(source).isEmpty());
    QVERIFY(near(host->sample_argb(0, 0), corner, 2));
    QVERIFY(near(host->sample_argb(15, 11), far, 2));
    closeActive();
}

// The bytes decide: an AVIF under a `.png` name opens as AVIF, and a HEIF
// with only the `heic` brand under an `.avif` name is refused.
void AvifTest::contentDeterminesFormat()
{
    const QString misnamed = dir_.filePath(QStringLiteral("really-avif.png"));
    QVERIFY(QFile::copy(fixture("rgb8-420.avif"), misnamed));
    QVERIFY(window_->openImagePath(misnamed));
    QCOMPARE(window_->activeView()->document_width(), 16);
    QCOMPARE(window_->activeView()->document_height(), 12);
    closeActive();

    const QString heic = dir_.filePath(QStringLiteral("really-heic.avif"));
    QVERIFY(QFile::copy(fixture("heic-brand.avif"), heic));
    const int documents = window_->documentCount();
    QVERIFY(!window_->openImagePath(heic));
    QCOMPARE(window_->documentCount(), documents);
}

// The dialog's controls set the AVIF options: Lossless disables Quality and
// Chroma, the chosen options drive the encoder, and they are remembered.
void AvifTest::optionsDialogDrivesSave()
{
    pictura::SaveFormatOptions initial = pictura::default_save_options();
    pictura::AvifOptionsDialog dialog(initial);
    auto* quality = dialog.findChild<QSpinBox*>(QStringLiteral("avifOptionsQuality"));
    auto* slider = dialog.findChild<QSlider*>(QStringLiteral("avifOptionsQualitySlider"));
    auto* speed = dialog.findChild<QSlider*>(QStringLiteral("avifOptionsSpeed"));
    auto* chroma = dialog.findChild<QComboBox*>(QStringLiteral("avifOptionsChroma"));
    auto* lossless = dialog.findChild<QCheckBox*>(QStringLiteral("avifOptionsLossless"));
    QVERIFY(quality && slider && speed && chroma && lossless);
    QCOMPARE(lossless->text(), QStringLiteral("Lossless"));
    QCOMPARE(dialog.quality(), 80);
    QCOMPARE(dialog.speed(), 6);
    QVERIFY(dialog.chroma444());
    QVERIFY(!dialog.lossless());
    slider->setValue(35);
    QCOMPARE(dialog.quality(), 35);
    speed->setValue(9);
    chroma->setCurrentIndex(1);
    QVERIFY(!dialog.chroma444());
    QVERIFY(quality->isEnabled() && chroma->isEnabled());
    lossless->setChecked(true);
    QVERIFY(!quality->isEnabled() && !slider->isEnabled() && !chroma->isEnabled());
    QVERIFY(speed->isEnabled());

    pictura::PictureView* view = newPainted();
    QVERIFY(view);
    const QRgb painted = view->sample_argb(3, 3);
    pictura::SaveFormatKind seen = pictura::SaveFormatKind::None;
    window_->setSaveFormatDialogForTest(
        [&dialog, &seen](pictura::SaveFormatKind kind, pictura::SaveFormatOptions& options) {
            seen = kind;
            options.avifQuality = dialog.quality();
            options.avifSpeed = dialog.speed();
            options.avifLossless = dialog.lossless();
            options.avifChroma444 = dialog.chroma444();
            return true;
        });
    const QString path = dir_.filePath(QStringLiteral("lossless.avif"));
    QVERIFY(window_->saveActiveAsWithOptions(path));
    window_->setSaveFormatDialogForTest(nullptr);
    QCOMPARE(seen, pictura::SaveFormatKind::Avif);
    QVERIFY(isAvifFile(path));
    closeActive();

    QVERIFY(window_->openImagePath(path));
    QCOMPARE(window_->activeView()->sample_argb(3, 3), painted);
    closeActive();

    const pictura::SaveFormatOptions stored =
        pictura::saveFormatOptionsFromJson(pictura::loadSession().saveFormatOptions);
    QCOMPARE(stored.avifQuality, 35);
    QCOMPARE(stored.avifSpeed, 9);
    QVERIFY(stored.avifLossless);
    QVERIFY(!stored.avifChroma444);
}

// Cancelling the AVIF Options dialog writes nothing and leaves the document's
// path, modified state and history as they were.
void AvifTest::optionsCancelWritesNothing()
{
    pictura::PictureView* view = newPainted();
    QVERIFY(view);
    const QString pathBefore = pictura::document_api::filePath(*view);
    const bool dirtyBefore = view->is_dirty();
    const int historyBefore = view->history_count();
    window_->setSaveFormatDialogForTest(
        [](pictura::SaveFormatKind, pictura::SaveFormatOptions&) { return false; });
    const QString path = dir_.filePath(QStringLiteral("cancelled.avif"));
    QVERIFY(!window_->saveActiveAsWithOptions(path));
    window_->setSaveFormatDialogForTest(nullptr);
    QVERIFY(!QFileInfo::exists(path));
    QCOMPARE(pictura::document_api::filePath(*view), pathBefore);
    QCOMPARE(view->is_dirty(), dirtyBefore);
    QCOMPARE(view->history_count(), historyBefore);
    closeActive();
}

// File > Save on an AVIF document rewrites AVIF with the remembered options:
// lossless here, so the edited pixel reopens exactly.
void AvifTest::plainSaveReusesAvif()
{
    pictura::PictureView* view = newPainted();
    QVERIFY(view);
    window_->setSaveFormatDialogForTest(
        [](pictura::SaveFormatKind, pictura::SaveFormatOptions& options) {
            options.avifLossless = true;
            return true;
        });
    const QString path = dir_.filePath(QStringLiteral("plain.avif"));
    QVERIFY(window_->saveActiveAsWithOptions(path));
    window_->setSaveFormatDialogForTest(nullptr);
    closeActive();

    QVERIFY(window_->openImagePath(path));
    view = window_->activeView();
    view->select_all();
    pictura::edit_fill(*view, qRgb(200, 30, 90), -1, QStringLiteral("normal"), 100, false);
    view->deselect();
    QVERIFY(view->is_dirty());
    const QRgb edited = view->sample_argb(5, 5);
    QVERIFY(window_->saveActive(false));
    QVERIFY(!view->is_dirty());
    QVERIFY(isAvifFile(path));
    closeActive();

    QVERIFY(window_->openImagePath(path));
    QCOMPARE(window_->activeView()->sample_argb(5, 5), edited);
    closeActive();
}

PICTURA_QT_TEST_MAIN(AvifTest)
#include "tst_avif.moc"
