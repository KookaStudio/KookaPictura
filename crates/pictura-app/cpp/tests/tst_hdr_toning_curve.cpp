// The Local Adaptation Toning Curve: per-point corners on the curve widget,
// the shared page (EV histogram, Corner, Reset), and the HDR Toning dialog's
// preset reset and apply.

#include <QtTest/QtTest>

#include "api/document_bridge.h"
#include "api/filters_bridge.h"
#include "frame.h"
#include "hdr_toning_curve_page.h"
#include "hdr_toning_dialog.h"
#include "panels/curve_widget.h"
#include "qt_test_support.h"

#include <QtCore/QTemporaryDir>
#include <QtGui/QImage>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QPushButton>

#include <memory>
#include <vector>

class HdrToningCurveTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void cornerIsPerPoint();
    void pageShowsEvHistogram();
    void cornerFollowsSelectionAndResetClears();
    void toningPresetsResetTheCurve();
    void toningDialogAppliesTheCurve();

private:
    pictura::PictureView* openRamp();

    pictura::test::ScopedStateHome stateHome_;
    QTemporaryDir dir_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void HdrToningCurveTest::initTestCase()
{
    QVERIFY(stateHome_.isValid() && dir_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void HdrToningCurveTest::cleanup()
{
    while (window_ && window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
}

pictura::PictureView* HdrToningCurveTest::openRamp()
{
    QImage image(32, 4, QImage::Format_RGB32);
    for (int x = 0; x < 32; ++x) {
        const int v = 20 + x * 7;
        for (int y = 0; y < 4; ++y) {
            image.setPixel(x, y, qRgb(v, v, v));
        }
    }
    const QString path = dir_.filePath(QStringLiteral("ramp.png"));
    if (!image.save(path) || !window_->openDocumentAtPath(path)) {
        return nullptr;
    }
    QCoreApplication::processEvents();
    return window_->activeView();
}

namespace {

// The ratio of the curve's slope just right of `x` to just left of it.
double slopeRatio(const pictura::CurveWidget& curve, int x)
{
    const auto& s = curve.normalizedSamples();
    return (s[x + 2] - s[x]) / (s[x] - s[x - 2]);
}

} // namespace

void HdrToningCurveTest::cornerIsPerPoint()
{
    pictura::CurveWidget curve;
    const QVector<QPointF> points{QPointF(0, 0), QPointF(51 / 255.0, 128 / 255.0),
                                  QPointF(178 / 255.0, 153 / 255.0), QPointF(1, 1)};
    curve.setPoints(points);
    QVERIFY(slopeRatio(curve, 51) > 0.5);

    QVERIFY(curve.selectTone(51));
    QCOMPARE(curve.selected(), 1);
    QSignalSpy changed(&curve, &pictura::CurveWidget::curveChanged);
    curve.setSelectedCorner(true);
    QCOMPARE(changed.count(), 1);
    QCOMPARE(curve.corners(), (QVector<bool>{false, true, false, false}));
    const auto& s = curve.normalizedSamples();
    for (int x = 0; x <= 51; ++x) {
        QVERIFY2(qAbs(s[x] - x * (128.0 / 51.0) / 255.0) < 2e-3, qPrintable(QString::number(x)));
    }
    QVERIFY2(slopeRatio(curve, 51) < 0.5, qPrintable(QString::number(slopeRatio(curve, 51))));
    QVERIFY(!curve.isCorner(2));

    // An endpoint never becomes a corner.
    curve.selectFirstPoint();
    curve.setSelectedCorner(true);
    QVERIFY(!curve.isCorner(0));

    QVERIFY(curve.selectTone(51));
    QTest::keyClick(&curve, Qt::Key_Delete);
    QCOMPARE(curve.points().size(), 3);
    QCOMPARE(curve.corners(), (QVector<bool>{false, false, false}));
}

void HdrToningCurveTest::pageShowsEvHistogram()
{
    pictura::HdrToningCurvePage page(QStringLiteral("hdr"));
    std::vector<double> histogram{-3.0, 2.0};
    for (int i = 0; i < 256; ++i) {
        histogram.push_back(i % 7);
    }
    page.setHistogram(histogram);
    QCOMPARE(page.curve()->evTicks(), 5);
    page.setHistogram({});
    QCOMPARE(page.curve()->evTicks(), 0);
}

void HdrToningCurveTest::cornerFollowsSelectionAndResetClears()
{
    pictura::HdrToningCurvePage page(QStringLiteral("hdr"));
    auto* corner = page.findChild<QCheckBox*>(QStringLiteral("hdrCurveCorner"));
    auto* reset = page.findChild<QPushButton*>(QStringLiteral("hdrCurveReset"));
    QVERIFY(corner && reset);
    QSignalSpy edited(&page, &pictura::HdrToningCurvePage::edited);
    QVERIFY(!corner->isEnabled());
    QVERIFY(page.samples().empty());

    page.curve()->selectFirstPoint();
    QVERIFY(!corner->isEnabled());

    QVERIFY(page.curve()->selectTone(128));
    QVERIFY(corner->isEnabled());
    QVERIFY(page.samples().empty()); // the new point sits on the identity
    page.curve()->moveSelected(128, 180);
    QCOMPARE(page.samples().size(), size_t(256));
    corner->click();
    QVERIFY(page.curve()->isCorner(1));
    QVERIFY(edited.count() >= 2);

    reset->click();
    QCOMPARE(page.points().size(), 2);
    QCOMPARE(page.corners(), (QVector<bool>{false, false}));
    QVERIFY(page.samples().empty());
    QVERIFY(!corner->isEnabled());
}

void HdrToningCurveTest::toningPresetsResetTheCurve()
{
    pictura::PictureView* view = openRamp();
    QVERIFY(view);
    pictura::HdrToningDialog dialog(view, QRect());
    auto* preset = qobject_cast<QComboBox*>(dialog.controlForTest(QStringLiteral("hdrPreset")));
    auto* curve = qobject_cast<pictura::CurveWidget*>(dialog.controlForTest(QStringLiteral("hdrToneCurve")));
    QVERIFY(preset && curve);
    QVERIFY(curve->evTicks() > 0);
    QCOMPARE(preset->currentText(), QStringLiteral("Default"));

    curve->setPoints({QPointF(0, 0), QPointF(0.5, 0.8), QPointF(1, 1)});
    QCOMPARE(preset->currentText(), QStringLiteral("Custom"));

    preset->setCurrentIndex(1); // City Twilight
    QCOMPARE(curve->points().size(), 2);
    QCOMPARE(preset->currentText(), QStringLiteral("City Twilight"));
    dialog.reject();
}

void HdrToningCurveTest::toningDialogAppliesTheCurve()
{
    pictura::PictureView* view = openRamp();
    QVERIFY(view);
    const auto apply = [view](bool curved) -> QRgb {
        const int before = view->history_index();
        pictura::HdrToningDialog dialog(view, QRect());
        auto* curve = qobject_cast<pictura::CurveWidget*>(dialog.controlForTest(QStringLiteral("hdrToneCurve")));
        if (!curve) {
            return 0;
        }
        if (curved) {
            curve->setPoints({QPointF(0, 0), QPointF(0.5, 0.8), QPointF(1, 1)});
        }
        dialog.accept();
        if (dialog.result() != QDialog::Accepted || view->history_index() != before + 1
            || view->history_label(view->history_index()) != QStringLiteral("HDR Toning")) {
            return 0;
        }
        const QRgb pixel = view->composite_argb(12, 1);
        view->undo();
        return pixel;
    };
    const QRgb curved = apply(true);
    const QRgb plain = apply(false);
    QVERIFY(curved != 0 && plain != 0);
    QVERIFY2(qGray(curved) > qGray(plain),
             qPrintable(QStringLiteral("%1 vs %2").arg(qGray(curved)).arg(qGray(plain))));
}

PICTURA_QT_TEST_MAIN(HdrToningCurveTest)
#include "tst_hdr_toning_curve.moc"
