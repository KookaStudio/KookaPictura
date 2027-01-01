// The Info panel's before/after readouts (#1972): the pointer and the colour
// samplers pair the picture without and with the adjustment being previewed by
// an Image > Adjustments dialog or edited in the Properties panel.

#include <QtTest/QtTest>

#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtGui/QMouseEvent>
#include <QtGui/QShortcut>
#include <QtGui/QWindow>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>

#include "adjustment_dialog.h"
#include "dialogs.h"
#include "frame.h"
#include "image_view.h"
#include "panels/info_panel.h"
#include "panels/layers_panel_test_access.h"
#include "panels/properties_panel.h"
#include "tools.h"

#include "api/document_bridge.h"
#include "api/engine_bridge.h"
#include "api/filters_bridge.h"
#include "api/layers_api.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/view_bridge.h"

#include <memory>

#include "qt_test_support.h"

namespace {

QString single(QRgb c)
{
    return QStringLiteral("R : %1  G : %2  B : %3").arg(qRed(c)).arg(qGreen(c)).arg(qBlue(c));
}

QString pair(QRgb before, QRgb after)
{
    return QStringLiteral("R : %1/%2  G : %3/%4  B : %5/%6")
        .arg(qRed(before)).arg(qRed(after))
        .arg(qGreen(before)).arg(qGreen(after))
        .arg(qBlue(before)).arg(qBlue(after));
}

} // namespace

class InfoBeforeAfterTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void dialogPairsPointerAndSamplers();
    void pairsFollowModeAndDepth();
    void previewOffAndCancelRevert();
    void samplerOutsideTheSectionIsAdjusted();
    void filterPreviewStaysSingle();
    void propertiesEditPairsUntilCommit();
    void pausedDragKeepsThePairs();
    void soloedMaskEditPairs();
    void heldButtonElsewhereDoesNotDelayTheCommit();
    void escapeRevertsTheProperties();
    void hoverReachesTheInfoPanelDuringADialog();
    void pairsAverageOverTheSampleSize();
    void gamutMarkIsPerSide();

private:
    // A 20 × 20 picture, by default (120, 100, 80) left and (60, 140, 200) right,
    // with a sampler at (15, 5) and the pointer at (5, 5).
    void open(QRgb left = qRgb(120, 100, 80), QRgb right = qRgb(60, 140, 200));
    std::unique_ptr<pictura::AdjustmentDialog> adjustmentDialog(const QString& kind);
    std::unique_ptr<pictura::AdjustmentDialog> brightnessDialog();
    // A Brightness/Contrast layer over the picture, open in Properties.
    QSlider* brightnessLayer();
    QString pointer() const { return info_->colorBlockTextForTest(0); }
    QString sampler() const { return info_->samplerCellTextForTest(0); }

    pictura::test::ScopedDefaultLocale baseline_{QLocale::c()};
    pictura::test::ScopedStateHome stateHome_;
    QTemporaryDir dir_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::InfoPanel* info_ = nullptr;
    pictura::PropertiesPanel* properties_ = nullptr;
};

void InfoBeforeAfterTest::initTestCase()
{
    QVERIFY(stateHome_.isValid() && dir_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void InfoBeforeAfterTest::cleanup()
{
    while (window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    view_ = nullptr;
}

void InfoBeforeAfterTest::open(QRgb left, QRgb right)
{
    QImage image(20, 20, QImage::Format_RGB32);
    for (int y = 0; y < 20; ++y) {
        for (int x = 0; x < 20; ++x) {
            image.setPixel(x, y, x < 10 ? left : right);
        }
    }
    const QString path = dir_.filePath(QStringLiteral("picture.png"));
    QVERIFY(image.save(path));
    QVERIFY(window_->openDocumentAtPath(path));
    QCoreApplication::processEvents();
    view_ = window_->activeView();
    info_ = window_->findChild<pictura::InfoPanel*>(QStringLiteral("infoPanel"));
    QVERIFY(view_ && info_);
    info_->setView(view_);
    info_->setColorModeForTest(0, QStringLiteral("Actual Color"));
    info_->setBitDepthForTest(0, 8);
    QVERIFY(pictura::add_marker(*view_, 0, 15, 5) >= 0);
    info_->refresh();
    info_->setCursorPosition(QPointF(5, 5));
    QCOMPARE(pointer(), single(view_->composite_argb(5, 5)));
    QVERIFY(sampler().endsWith(single(view_->composite_argb(15, 5))));
}

std::unique_ptr<pictura::AdjustmentDialog> InfoBeforeAfterTest::adjustmentDialog(
    const QString& kind)
{
    const auto block = pictura::image_adjustment_default(kind, 0x000000u, 0xffffffu, false);
    return pictura::makeAdjustmentDialog(
        kind, view_,
        QByteArray(reinterpret_cast<const char*>(block.data()), qsizetype(block.size())), QRect());
}

std::unique_ptr<pictura::AdjustmentDialog> InfoBeforeAfterTest::brightnessDialog()
{
    return adjustmentDialog(QStringLiteral("brightness-contrast"));
}

// [iba_dialog]
void InfoBeforeAfterTest::dialogPairsPointerAndSamplers()
{
    open();
    if (QTest::currentTestFailed()) return;
    const QRgb left = view_->composite_argb(5, 5);
    const QRgb right = view_->composite_argb(15, 5);
    const auto dialog = brightnessDialog();
    auto* brightness = dialog->findChild<QSpinBox*>(QStringLiteral("brightness"));
    QVERIFY(brightness);
    brightness->setValue(60);
    QTRY_VERIFY(view_->composite_argb(5, 5) != left);
    QTRY_COMPARE(pointer(), pair(left, view_->composite_argb(5, 5)));
    QVERIFY2(sampler().endsWith(pair(right, view_->composite_argb(15, 5))), qPrintable(sampler()));

    const QRgb first = view_->composite_argb(5, 5);
    brightness->setValue(-60);
    QTRY_VERIFY(view_->composite_argb(5, 5) != first);
    QTRY_COMPARE(pointer(), pair(left, view_->composite_argb(5, 5)));
    info_->setCursorPosition(QPointF(12, 3));
    QCOMPARE(pointer(), pair(right, view_->composite_argb(12, 3)));
    dialog->reject();
}

// [iba_modes]
void InfoBeforeAfterTest::pairsFollowModeAndDepth()
{
    open();
    if (QTest::currentTestFailed()) return;
    const QRgb before = view_->composite_argb(5, 5);
    const auto dialog = brightnessDialog();
    dialog->findChild<QSpinBox*>(QStringLiteral("brightness"))->setValue(60);
    QTRY_VERIFY(view_->composite_argb(5, 5) != before);
    const QRgb after = view_->composite_argb(5, 5);
    info_->setColorModeForTest(0, QStringLiteral("Grayscale"));
    QCOMPARE(pointer(), QStringLiteral("K : %1/%2").arg(qGray(before)).arg(qGray(after)));
    info_->setBitDepthForTest(0, 16);
    QCOMPARE(pointer(),
             QStringLiteral("K : %1/%2").arg(qGray(before) * 257).arg(qGray(after) * 257));
    info_->setColorModeForTest(0, QStringLiteral("Opacity"));
    QVERIFY2(!pointer().contains(QLatin1Char('/')), qPrintable(pointer()));
    dialog->reject();
}

// [iba_cancel]
void InfoBeforeAfterTest::previewOffAndCancelRevert()
{
    open();
    if (QTest::currentTestFailed()) return;
    const QRgb left = view_->composite_argb(5, 5);
    const QRgb right = view_->composite_argb(15, 5);
    const auto dialog = brightnessDialog();
    auto* preview = dialog->findChild<QCheckBox*>(QStringLiteral("adjustmentPreview"));
    QVERIFY(preview);
    dialog->findChild<QSpinBox*>(QStringLiteral("brightness"))->setValue(60);
    QTRY_VERIFY(pointer().contains(QLatin1Char('/')));

    preview->setChecked(false);
    QTRY_COMPARE(pointer(), single(left));
    QTRY_VERIFY(sampler().endsWith(single(right)));
    preview->setChecked(true);
    QTRY_VERIFY(pointer().contains(QLatin1Char('/')));

    dialog->reject();
    QTRY_COMPARE(pointer(), single(left));
    QTRY_VERIFY(sampler().endsWith(single(right)));
}

// [iba_section]
void InfoBeforeAfterTest::samplerOutsideTheSectionIsAdjusted()
{
    open();
    if (QTest::currentTestFailed()) return;
    const QRgb left = view_->composite_argb(5, 5);
    const QRgb right = view_->composite_argb(15, 5);
    QList<double> values(13, 0.0);
    values[4] = 60.0;
    QVERIFY(pictura::image_variations_preview(*view_, values, 0, 0, 10, 20));
    QCOMPARE(view_->composite_argb(15, 5), right);
    QCoreApplication::processEvents();
    const QString pointerPair = pointer();
    const QString samplerPair = sampler();
    QVERIFY(pictura::filter_preview_cancel(*view_));

    QVERIFY(pictura::image_variations_apply(*view_, values));
    const QRgb applied = view_->composite_argb(15, 5);
    QVERIFY(applied != right);
    QCOMPARE(pointerPair, pair(left, view_->composite_argb(5, 5)));
    QVERIFY2(samplerPair.endsWith(pair(right, applied)), qPrintable(samplerPair));
}

// [iba_filter]
void InfoBeforeAfterTest::filterPreviewStaysSingle()
{
    open();
    if (QTest::currentTestFailed()) return;
    info_->setCursorPosition(QPointF(10, 5));
    const QRgb before = view_->composite_argb(10, 5);
    QVERIFY(pictura::filter_preview(*view_, QStringLiteral("gaussian-blur"), {3.0}));
    const QRgb blurred = view_->composite_argb(10, 5);
    QVERIFY(blurred != before);
    info_->refresh();
    QCOMPARE(pointer(), single(blurred));
    QVERIFY(pictura::filter_preview_cancel(*view_));
}

QSlider* InfoBeforeAfterTest::brightnessLayer()
{
    properties_ = window_->findChild<pictura::PropertiesPanel*>(QStringLiteral("propertiesPanel"));
    auto* layers = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    if (!properties_ || !layers || !view_->add_adjustment(QStringLiteral("brightness-contrast"))) {
        return nullptr;
    }
    QString path;
    for (int i = 0; i < pictura::layers_api::rowCount(*view_); ++i) {
        const auto row = pictura::layers_api::rowAt(*view_, i);
        if (row.hasAdjustment) {
            path = row.path;
        }
    }
    properties_->setView(view_);
    layers->setView(view_);
    if (path.isEmpty() || !layersTest(*layers).selectRowForTest(path)) {
        return nullptr;
    }
    view_->set_presented_view(0, 0, 0, 20, 20);
    properties_->refresh();
    QCoreApplication::processEvents();
    return qobject_cast<QSlider*>(properties_->controlForTest(QStringLiteral("brightness")));
}

// [iba_properties]
void InfoBeforeAfterTest::propertiesEditPairsUntilCommit()
{
    open();
    if (QTest::currentTestFailed()) return;
    QSlider* brightness = brightnessLayer();
    QVERIFY(brightness);
    QCOMPARE(pointer(), single(view_->composite_argb(5, 5)));
    // The second edit starts from the first one's result, not from the picture
    // without the layer.
    for (const int value : {60, -40}) {
        const QRgb left = view_->composite_argb(5, 5);
        const QRgb right = view_->composite_argb(15, 5);
        qInfo() << "DBG set" << value;
        brightness->setValue(value);
        QTRY_COMPARE(pointer(), pair(left, view_->composite_argb(5, 5)));
        QVERIFY(view_->composite_argb(5, 5) != left);
        QVERIFY2(sampler().endsWith(pair(right, view_->composite_argb(15, 5))),
                 qPrintable(sampler()));
        properties_->commitForTest();
        QTRY_COMPARE(pointer(), single(view_->composite_argb(5, 5)));
        QTRY_VERIFY(sampler().endsWith(single(view_->composite_argb(15, 5))));
    }
}

// [iba_pause]
void InfoBeforeAfterTest::pausedDragKeepsThePairs()
{
    open();
    if (QTest::currentTestFailed()) return;
    window_->resize(1600, 1000);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    QSlider* brightness = brightnessLayer();
    QVERIFY(brightness);
    const QRgb left = view_->composite_argb(5, 5);
    const int base = view_->history_index();
    // Window events, so the application knows the button is held.
    QWindow* window = brightness->window()->windowHandle();
    const auto at = [&](double part) {
        return brightness->mapTo(brightness->window(),
                                 QPoint(int(brightness->width() * part), brightness->height() / 2));
    };
    QCOMPARE(brightness->window()->childAt(at(0.5)), brightness);
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, at(0.5));
    QTest::mouseMove(window, at(0.8));
    QTRY_VERIFY(pointer().contains(QLatin1Char('/')));
    // Fixed wait: nothing may happen while the pause outlasts the commit delay.
    QTest::qWait(1200);
    QCOMPARE(pointer(), pair(left, view_->composite_argb(5, 5)));
    QCOMPARE(view_->history_index(), base);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, at(0.8));
    QTRY_COMPARE(pointer(), single(view_->composite_argb(5, 5)));
    QCOMPARE(view_->history_index(), base + 1);
}

// [iba_exact] A soloed mask keeps the edit off the display-only path: the exact
// present reports the damage while the preview state is set aside.
void InfoBeforeAfterTest::soloedMaskEditPairs()
{
    open();
    if (QTest::currentTestFailed()) return;
    QSlider* brightness = brightnessLayer();
    QVERIFY(brightness);
    pictura::mask_solo_set(*view_, QStringLiteral("1"));
    QCOMPARE(QString(pictura::mask_solo_get(*view_)), QStringLiteral("1"));
    // A panel outside the dock: other panels' refreshes cannot stand in for its
    // own, which a present that reports only a region would leave it with.
    pictura::InfoPanel panel;
    panel.setView(view_);
    panel.setCursorPosition(QPointF(5, 5));
    const QRgb left = view_->composite_argb(5, 5);
    const QRgb right = view_->composite_argb(15, 5);
    for (const int value : {30, 60}) {
        const QRgb last = view_->composite_argb(5, 5);
        brightness->setValue(value);
        QTRY_VERIFY(view_->composite_argb(5, 5) != last);
        QTRY_COMPARE(panel.colorBlockTextForTest(0), pair(left, view_->composite_argb(5, 5)));
        QTRY_VERIFY(panel.samplerCellTextForTest(0).endsWith(
            pair(right, view_->composite_argb(15, 5))));
    }
    properties_->commitForTest();
    QTRY_COMPARE(panel.colorBlockTextForTest(0), single(view_->composite_argb(5, 5)));
    QTRY_VERIFY(panel.samplerCellTextForTest(0).endsWith(single(view_->composite_argb(15, 5))));
}

// [iba_pause] Only a drag of the panel's own controls holds the commit back.
void InfoBeforeAfterTest::heldButtonElsewhereDoesNotDelayTheCommit()
{
    open();
    if (QTest::currentTestFailed()) return;
    window_->resize(1600, 1000);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    QSlider* brightness = brightnessLayer();
    QVERIFY(brightness);
    const int base = view_->history_index();
    QWindow* window = window_->windowHandle();
    const QPoint status(window_->width() / 2, window_->height() - 4);
    brightness->setValue(60);
    QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, status);
    QVERIFY(QGuiApplication::mouseButtons() & Qt::LeftButton);
    const bool committed = QTest::qWaitFor([&] { return view_->history_index() == base + 1; }, 3000);
    QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, status);
    QVERIFY(committed);
}

// [iba_escape]
void InfoBeforeAfterTest::escapeRevertsTheProperties()
{
    open();
    if (QTest::currentTestFailed()) return;
    QSlider* brightness = brightnessLayer();
    QVERIFY(brightness);
    const QRgb left = view_->composite_argb(5, 5);
    brightness->setValue(60);
    QTRY_VERIFY(pointer().contains(QLatin1Char('/')));
    QShortcut* escape = nullptr;
    for (auto* shortcut : properties_->findChildren<QShortcut*>(Qt::FindDirectChildrenOnly)) {
        if (shortcut->key() == QKeySequence(Qt::Key_Escape)) {
            escape = shortcut;
        }
    }
    QVERIFY(escape);
    emit escape->activated();
    QTRY_COMPARE(pointer(), single(left));
}

// [iba_hover]
void InfoBeforeAfterTest::hoverReachesTheInfoPanelDuringADialog()
{
    open();
    if (QTest::currentTestFailed()) return;
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    pictura::ImageView* canvas = window_->imageView();
    QVERIFY(canvas);
    const auto hover = [&](const QPointF& pixel) {
        const QPointF at = canvas->imageToWidget(pixel);
        QMouseEvent move(QEvent::MouseMove, at, canvas->mapToGlobal(at), Qt::NoButton, Qt::NoButton,
                         Qt::NoModifier);
        QApplication::sendEvent(canvas, &move);
        return info_->positionTextForTest();
    };
    const QString expected = hover(QPointF(12.5, 7.5));
    QVERIFY(hover(QPointF(3.5, 2.5)) != expected);

    QSignalSpy moved(canvas, &pictura::ImageView::mouseMoved);
    QString position;
    QDialog dialog(window_.get());
    QTimer::singleShot(0, &dialog, [&] {
        moved.clear();
        position = hover(QPointF(12.5, 7.5));
        dialog.reject();
    });
    pictura::runDialog(dialog, window_.get());
    QCOMPARE(position, expected);
    QCOMPARE(moved.count(), 0);
}

// [iss_before_after]
void InfoBeforeAfterTest::pairsAverageOverTheSampleSize()
{
    open();
    if (QTest::currentTestFailed()) return;
    auto* eyedropper = window_->findChild<pictura::ToolController*>()
                           ->optionsFor<pictura::EyedropperGroup>(pictura::ToolId::Eyedropper);
    const pictura::EyedropperOptions point = eyedropper->get();
    const auto restore = qScopeGuard([&] { eyedropper->set(point); });
    pictura::EyedropperOptions average = point;
    average.sampleSize = 3;
    eyedropper->set(average);
    info_->setCursorPosition(QPointF(9, 5));
    // Six of the nine pixels are left of the edge.
    const auto mean = [this] {
        const QRgb left = view_->composite_argb(5, 5);
        const QRgb right = view_->composite_argb(15, 5);
        return qRgb((6 * qRed(left) + 3 * qRed(right)) / 9,
                    (6 * qGreen(left) + 3 * qGreen(right)) / 9,
                    (6 * qBlue(left) + 3 * qBlue(right)) / 9);
    };
    const QRgb before = mean();
    QCOMPARE(pointer(), single(before));
    const auto dialog = brightnessDialog();
    dialog->findChild<QSpinBox*>(QStringLiteral("brightness"))->setValue(60);
    QTRY_VERIFY(mean() != before);
    QTRY_COMPARE(pointer(), pair(before, mean()));
    dialog->reject();
}

// [iss_gamut_pair]
void InfoBeforeAfterTest::gamutMarkIsPerSide()
{
    open(qRgb(0, 255, 0), qRgb(0, 255, 0));
    if (QTest::currentTestFailed()) return;
    info_->setColorModeForTest(0, QStringLiteral("CMYK"));
    QCOMPARE(pointer().count(QLatin1Char('!')), 4);
    const auto dialog = adjustmentDialog(QStringLiteral("vibrance"));
    auto* saturation = dialog->findChild<QSpinBox*>(QStringLiteral("saturation"));
    QVERIFY(saturation);
    saturation->setValue(-100);
    QTRY_VERIFY(pointer().contains(QLatin1Char('/')));
    const QColor after = QColor::fromRgb(view_->composite_argb(5, 5));
    QVERIFY(pictura::picker_in_gamut(after.red(), after.green(), after.blue()));
    QTRY_COMPARE(pointer().count(QStringLiteral("!/")), 4);
    QCOMPARE(pointer().count(QLatin1Char('!')), 4);
    dialog->reject();
}

PICTURA_QT_TEST_MAIN(InfoBeforeAfterTest)
#include "tst_info_before_after.moc"
