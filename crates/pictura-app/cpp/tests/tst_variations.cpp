// Image > Adjustments > Variations (#1859): the command is 8-bit only, the
// dialog previews and commits one "Variations" state inside the selection,
// Fine-Coarse scales the step, Saturation mode swaps the lower thumbnails, and
// thumbnails refresh with Show Clipping.

#include <QtTest/QtTest>

#include "adjustment_catalogue.h"
#include "commands.h"
#include "frame.h"
#include "image_view.h"
#include "variations_dialog.h"

#include "api/document_bridge.h"
#include "api/view_bridge.h"

#include <QtCore/QTemporaryDir>
#include <QtGui/QAction>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QToolButton>

#include "qt_test_support.h"

namespace {

QImage thumbnailOf(pictura::VariationsDialog& dialog, const char* name)
{
    auto* button = dialog.findChild<QToolButton*>(QString::fromLatin1(name));
    if (!button || button->icon().isNull()) {
        return {};
    }
    return button->icon().pixmap(button->iconSize()).toImage().convertToFormat(QImage::Format_ARGB32);
}

int spread(QRgb pixel)
{
    return qMax(qMax(qRed(pixel), qGreen(pixel)), qBlue(pixel))
           - qMin(qMin(qRed(pixel), qGreen(pixel)), qBlue(pixel));
}

} // namespace

class VariationsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void menuAndDepthAvailability();
    void enabledInEightBitModes();
    void disabledOnSmartObjectAndNoLayerEntry();
    void previewAndCancelRestores();
    void zeroValuesOkAddsNoHistory();
    void appliesWithinSelectionAsOneState();
    void fineCoarseScalesStep();
    void saturationModeChangesSaturation();
    void thumbnailsUpdateAndShowClipping();

private:
    bool openImage(const QColor& color, const QString& name = QStringLiteral("photo.png"));
    QAction* leaf() const;

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    QTemporaryDir dir_;
    pictura::PictureView* view_ = nullptr;
};

void VariationsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid() && dir_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void VariationsTest::cleanup()
{
    while (window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    view_ = nullptr;
}

bool VariationsTest::openImage(const QColor& color, const QString& name)
{
    QImage image(20, 20, QImage::Format_RGB32);
    image.fill(color);
    const QString path = dir_.filePath(name);
    if (!image.save(path) || !window_->openDocumentAtPath(path)) {
        return false;
    }
    QCoreApplication::processEvents();
    view_ = window_->activeView();
    window_->registry()->refresh();
    return view_ != nullptr;
}

QAction* VariationsTest::leaf() const
{
    return window_->registry()->action(pictura::commandIdForPath(
        {QStringLiteral("Image"), QStringLiteral("Adjustments"), QStringLiteral("Variations")}));
}

void VariationsTest::menuAndDepthAvailability()
{
    QVERIFY(openImage(QColor(128, 128, 128)));
    QAction* action = leaf();
    QVERIFY(action);
    QCOMPARE(action->text(), QStringLiteral("Variations…"));
    window_->registry()->refresh();
    QVERIFY(action->isEnabled());
    QVERIFY(pictura::convert_image_depth(*view_, 16));
    window_->registry()->refresh();
    QVERIFY(!action->isEnabled());
    QVERIFY(pictura::convert_image_depth(*view_, 32));
    window_->registry()->refresh();
    QVERIFY(!action->isEnabled());
}

void VariationsTest::enabledInEightBitModes()
{
    for (const QString& mode :
         {QStringLiteral("rgb"), QStringLiteral("cmyk"), QStringLiteral("lab"),
          QStringLiteral("grayscale")}) {
        QVERIFY2(openImage(QColor(120, 100, 80), QStringLiteral("mode-%1.png").arg(mode)),
                 qPrintable(mode));
        if (mode != QLatin1String("rgb")) {
            QVERIFY2(pictura::convert_image_mode(*view_, mode), qPrintable(mode));
        }
        window_->registry()->refresh();
        QVERIFY2(leaf() && leaf()->isEnabled(), qPrintable(mode));
        window_->closeDocument(window_->activeDocumentIndex(), false);
        view_ = nullptr;
    }
    QVERIFY(openImage(QColor(120, 100, 80), QStringLiteral("bitmap.png")));
    QVERIFY(pictura::convert_image_mode(*view_, QStringLiteral("grayscale")));
    QVERIFY(pictura::convert_to_bitmap(*view_, 0));
    window_->registry()->refresh();
    QVERIFY(!leaf()->isEnabled());
    window_->closeDocument(window_->activeDocumentIndex(), false);
    view_ = nullptr;

    QVERIFY(openImage(QColor(120, 100, 80), QStringLiteral("indexed.png")));
    QVERIFY(pictura::convert_to_indexed(*view_, 0, 256, 0, 0));
    window_->registry()->refresh();
    QVERIFY(!leaf()->isEnabled());
}

void VariationsTest::disabledOnSmartObjectAndNoLayerEntry()
{
    QVERIFY(window_->newDocument(QStringLiteral("Smart"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    view_ = window_->activeView();
    QVERIFY(view_);
    const QString path = view_->add_solid_fill(0xff808080u);
    QVERIFY(!path.isEmpty());
    QVERIFY(view_->rasterize_fill_content(path));
    QVERIFY(view_->convert_to_smart_object(path));
    view_->set_active_layer(path);
    window_->registry()->refresh();
    QAction* action = leaf();
    QVERIFY(action);
    QVERIFY(!action->isEnabled());
    QVERIFY(!window_->registry()->action(pictura::commandIdForPath(
        {QStringLiteral("Layer"), QStringLiteral("New Adjustment Layer"),
         QStringLiteral("Variations")})));
    for (const pictura::AdjustmentKind& entry : pictura::adjustmentCatalogue()) {
        QVERIFY(entry.kind != QLatin1String("variations"));
    }
}

void VariationsTest::previewAndCancelRestores()
{
    QVERIFY(openImage(QColor(120, 100, 90)));
    const QRgb before = view_->composite_argb(5, 5);
    const int history = view_->history_count();
    {
        pictura::VariationsDialog dialog(view_, window_->imageView());
        auto* moreRed = dialog.findChild<QToolButton*>(QStringLiteral("variationMoreRed"));
        auto* preview = dialog.findChild<QCheckBox*>(QStringLiteral("variationPreview"));
        QVERIFY(moreRed && preview);
        QVERIFY(preview->isChecked());
        moreRed->click();
        QVERIFY(view_->composite_argb(5, 5) != before);
        const QImage thumbOn = thumbnailOf(dialog, "variationCurrentPick");
        preview->setChecked(false);
        QCOMPARE(view_->composite_argb(5, 5), before);
        const QImage thumbOff = thumbnailOf(dialog, "variationCurrentPick");
        QCOMPARE(thumbOff, thumbOn);
        preview->setChecked(true);
        QVERIFY(view_->composite_argb(5, 5) != before);
        QCOMPARE(thumbnailOf(dialog, "variationCurrentPick"), thumbOn);
        dialog.reject();
    }
    QCOMPARE(view_->composite_argb(5, 5), before);
    QCOMPARE(view_->history_count(), history);
}

void VariationsTest::zeroValuesOkAddsNoHistory()
{
    QVERIFY(openImage(QColor(100, 150, 200)));
    const QRgb before = view_->composite_argb(5, 5);
    const int history = view_->history_count();
    pictura::VariationsDialog dialog(view_, window_->imageView());
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QCOMPARE(view_->composite_argb(5, 5), before);
    QCOMPARE(view_->history_count(), history);
}

void VariationsTest::appliesWithinSelectionAsOneState()
{
    QVERIFY(openImage(QColor(128, 128, 128)));
    QVERIFY(view_->select_rect(0, 0, 10, 20, QStringLiteral("new"), 0.0));
    const QRgb inside = view_->composite_argb(5, 5);
    const QRgb outside = view_->composite_argb(15, 5);
    const int history = view_->history_count();
    pictura::VariationsDialog dialog(view_, window_->imageView());
    dialog.findChild<QToolButton*>(QStringLiteral("variationMoreRed"))->click();
    dialog.accept();
    QCOMPARE(dialog.result(), int(QDialog::Accepted));
    QVERIFY(view_->composite_argb(5, 5) != inside);
    QCOMPARE(view_->composite_argb(15, 5), outside);
    QCOMPARE(view_->history_count(), history + 1);
    QCOMPARE(view_->history_label(view_->history_index()), QStringLiteral("Variations"));
    QVERIFY(view_->undo());
    QCOMPARE(view_->composite_argb(5, 5), inside);
    QCOMPARE(view_->composite_argb(15, 5), outside);
}

void VariationsTest::fineCoarseScalesStep()
{
    QVERIFY(openImage(QColor(128, 128, 128)));
    const QRgb before = view_->composite_argb(5, 5);
    int fineDelta = 0;
    {
        pictura::VariationsDialog dialog(view_, window_->imageView());
        dialog.findChild<QSlider*>(QStringLiteral("variationFineCoarse"))->setValue(1);
        dialog.findChild<QToolButton*>(QStringLiteral("variationMoreRed"))->click();
        fineDelta = int(qRed(view_->composite_argb(5, 5))) - int(qRed(before));
        dialog.reject();
    }
    int coarseDelta = 0;
    {
        pictura::VariationsDialog dialog(view_, window_->imageView());
        dialog.findChild<QSlider*>(QStringLiteral("variationFineCoarse"))->setValue(10);
        dialog.findChild<QToolButton*>(QStringLiteral("variationMoreRed"))->click();
        coarseDelta = int(qRed(view_->composite_argb(5, 5))) - int(qRed(before));
        dialog.reject();
    }
    QVERIFY(fineDelta > 0);
    QVERIFY2(coarseDelta > fineDelta,
             qPrintable(QStringLiteral("fine=%1 coarse=%2").arg(fineDelta).arg(coarseDelta)));
    QCOMPARE(view_->composite_argb(5, 5), before);
}

void VariationsTest::saturationModeChangesSaturation()
{
    QVERIFY(openImage(QColor(200, 100, 50)));
    const QRgb before = view_->composite_argb(5, 5);
    pictura::VariationsDialog dialog(view_, window_->imageView());
    auto* saturation = dialog.findChild<QRadioButton*>(QStringLiteral("variationSaturation"));
    auto* less = dialog.findChild<QToolButton*>(QStringLiteral("variationLighter"));
    auto* more = dialog.findChild<QToolButton*>(QStringLiteral("variationDarker"));
    auto* moreRed = dialog.findChild<QToolButton*>(QStringLiteral("variationMoreRed"));
    QVERIFY(saturation && less && more && moreRed);
    saturation->setChecked(true);
    QCOMPARE(less->text(), QStringLiteral("Less Saturated"));
    QCOMPARE(more->text(), QStringLiteral("More Saturated"));
    QVERIFY(!moreRed->isEnabled());

    const int initial = spread(before);
    less->click();
    const int lowered = spread(view_->composite_argb(5, 5));
    QVERIFY2(lowered < initial, qPrintable(QStringLiteral("initial=%1 lowered=%2").arg(initial).arg(lowered)));
    more->click();
    more->click();
    const int raised = spread(view_->composite_argb(5, 5));
    QVERIFY2(raised > lowered, qPrintable(QStringLiteral("lowered=%1 raised=%2").arg(lowered).arg(raised)));
    dialog.reject();
    QCOMPARE(view_->composite_argb(5, 5), before);
}

void VariationsTest::thumbnailsUpdateAndShowClipping()
{
    QVERIFY(openImage(QColor(128, 128, 128)));
    pictura::VariationsDialog dialog(view_, window_->imageView());
    const QImage originalBefore = thumbnailOf(dialog, "variationOriginal");
    const QImage currentBefore = thumbnailOf(dialog, "variationCurrentPick");
    QVERIFY(!originalBefore.isNull() && !currentBefore.isNull());
    auto* moreRed = dialog.findChild<QToolButton*>(QStringLiteral("variationMoreRed"));
    auto* clipping = dialog.findChild<QCheckBox*>(QStringLiteral("variationShowClipping"));
    auto* fine = dialog.findChild<QSlider*>(QStringLiteral("variationFineCoarse"));
    QVERIFY(moreRed && clipping && fine);
    fine->setValue(10);
    for (int i = 0; i < 10; ++i) {
        moreRed->click();
    }
    const QImage originalAfter = thumbnailOf(dialog, "variationOriginal");
    const QImage currentAfter = thumbnailOf(dialog, "variationCurrentPick");
    QCOMPARE(originalAfter, originalBefore);
    QVERIFY(currentAfter != currentBefore);
    QVERIFY(clipping->isChecked() == false);
    clipping->setChecked(true);
    const QImage clipped = thumbnailOf(dialog, "variationCurrentPick");
    QVERIFY(clipped != currentAfter);
    dialog.reject();
}

PICTURA_QT_TEST_MAIN(VariationsTest)
#include "tst_variations.moc"
