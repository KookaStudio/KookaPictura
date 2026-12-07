// The live lasso outline chooses its base and dash colours from the displayed
// image underneath the trace (#1675): dark pixels get white, light pixels get
// black, muted pixels get the stronger neutral, and saturated midtones get a
// complementary hue.

#include <QtTest/QtTest>

#include "image_view.h"
#include "qt_test_support.h"
#include "selftest_paint_fixture.h"

#include <QtCore/QCoreApplication>
#include <QtGui/QColor>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPixmap>
#include <QtGui/QPolygonF>
#include <QtWidgets/QApplication>

#include <algorithm>
#include <cmath>
#include <memory>

namespace {

using paint_fixture::Fixture;

constexpr int kCanvas = 64;
constexpr int kTraceY = 32;

QImage bandSeed()
{
    QImage image(kCanvas, kCanvas, QImage::Format_RGB32);
    QPainter painter(&image);
    painter.fillRect(0, 0, 16, kCanvas, QColor(8, 8, 8));
    painter.fillRect(16, 0, 16, kCanvas, QColor(128, 128, 128));
    painter.fillRect(32, 0, 16, kCanvas, QColor(40, 160, 40));
    painter.fillRect(48, 0, 16, kCanvas, QColor(250, 250, 250));
    painter.end();
    return image;
}

bool near(const QColor& a, const QColor& b, int tolerance = 10)
{
    return std::abs(a.red() - b.red()) <= tolerance
        && std::abs(a.green() - b.green()) <= tolerance
        && std::abs(a.blue() - b.blue()) <= tolerance;
}

bool hasColour(const QImage& shot, const QPoint& centre, const QColor& colour, int radius = 3)
{
    for (int dy = -radius; dy <= radius; ++dy) {
        for (int dx = -radius; dx <= radius; ++dx) {
            const int x = centre.x() + dx;
            const int y = centre.y() + dy;
            if (x < 0 || y < 0 || x >= shot.width() || y >= shot.height()) {
                continue;
            }
            if (near(shot.pixelColor(x, y), colour)) {
                return true;
            }
        }
    }
    return false;
}

bool showWindow(pictura::PicturaMainWindow& frame)
{
    frame.show();
    const bool exposed = QTest::qWaitForWindowExposed(&frame);
    QCoreApplication::processEvents();
    return exposed;
}

void setCentreZoom(pictura::ImageView* canvas, double zoom)
{
    canvas->setZoom(zoom, QPointF(canvas->width() / 2.0, canvas->height() / 2.0));
    QCoreApplication::processEvents();
}

QPoint devicePoint(pictura::ImageView* canvas, const QPointF& image, const QPixmap& shot)
{
    return (canvas->imageToWidget(image) * shot.devicePixelRatio()).toPoint();
}

} // namespace

class LassoOutlineContrastTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void darkBackgroundUsesWhiteBase();
    void lightBackgroundUsesBlackBase();
    void mutedAndMidGreyUseNeutralStroke();
    void saturatedMidtoneUsesComplementaryHue();
    void oneTraceAdaptsAcrossBands();
    void dashedTraceUsesLocalDashColour();
    void onlyLassoPreviewsAdapt();
    void commitAndCancelAreUnchanged();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void LassoOutlineContrastTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void LassoOutlineContrastTest::darkBackgroundUsesWhiteBase()
{
    const auto colors = pictura::ImageView::lassoOutlineColorsFor(QColor(8, 8, 8));
    QVERIFY(colors.first.lightnessF() > 0.9);
    QVERIFY(colors.second.lightnessF() < 0.1);
}

void LassoOutlineContrastTest::lightBackgroundUsesBlackBase()
{
    const auto colors = pictura::ImageView::lassoOutlineColorsFor(QColor(250, 250, 250));
    QVERIFY(colors.first.lightnessF() < 0.1);
    QVERIFY(colors.second.lightnessF() > 0.9);
}

void LassoOutlineContrastTest::mutedAndMidGreyUseNeutralStroke()
{
    for (const QColor background : {QColor(128, 128, 128), QColor(120, 124, 128),
                                    QColor(70, 72, 74), QColor(200, 198, 195)}) {
        const auto colors = pictura::ImageView::lassoOutlineColorsFor(background);
        QCOMPARE(colors.first.red(), colors.first.green());
        QCOMPARE(colors.first.green(), colors.first.blue());
    }
    const auto midGrey = pictura::ImageView::lassoOutlineColorsFor(QColor(128, 128, 128));
    QCOMPARE(midGrey.first, QColor(Qt::black));
    QCOMPARE(midGrey.second, QColor(Qt::white));

    const auto darkGrey = pictura::ImageView::lassoOutlineColorsFor(QColor(30, 30, 30));
    QCOMPARE(darkGrey.first, QColor(Qt::white));
    QCOMPARE(darkGrey.second, QColor(Qt::black));
}

void LassoOutlineContrastTest::saturatedMidtoneUsesComplementaryHue()
{
    for (const QColor background : {QColor(220, 30, 30), QColor(30, 180, 40),
                                    QColor(30, 80, 220)}) {
        const auto colors = pictura::ImageView::lassoOutlineColorsFor(background);
        QVERIFY(colors.first.hsvSaturationF() > 0.9);
        const double hue = background.hsvHueF();
        const double complement = colors.first.hsvHueF();
        double distance = std::abs(hue - complement);
        distance = std::min(distance, 1.0 - distance);
        QVERIFY2(distance > 0.45 && distance < 0.55, "base hue is not the complement");
        QVERIFY(colors.second == QColor(Qt::black) || colors.second == QColor(Qt::white));
    }
}

void LassoOutlineContrastTest::oneTraceAdaptsAcrossBands()
{
    Fixture f(*window_, bandSeed(), QStringLiteral("pictura_lasso_outline_bands"));
    QVERIFY2(f.ok(), "lasso outline fixture");
    QVERIFY(showWindow(*window_));
    setCentreZoom(f.canvas, 1.0);

    const QPolygonF trace{QPointF(2, kTraceY), QPointF(62, kTraceY)};
    f.canvas->setLassoPreview({trace}, false, /*solid=*/true);
    const QPixmap shot = f.canvas->grab();

    const QImage seed = bandSeed();
    for (const int x : {8, 24, 40, 56}) {
        const auto expected = pictura::ImageView::lassoOutlineColorsFor(seed.pixelColor(x, kTraceY));
        const QPoint at = devicePoint(f.canvas, QPointF(x, kTraceY), shot);
        QVERIFY2(hasColour(shot.toImage(), at, expected.first),
                 qPrintable(QStringLiteral("no local base at x=%1").arg(x)));
    }

    // The outline follows the gesture through zoom and pan; only the sampled
    // pixel under each part of the trace changes.
    setCentreZoom(f.canvas, 0.75);
    f.canvas->setOffset(f.canvas->offset() + QPointF(6, -4));
    QCoreApplication::processEvents();
    const QPixmap zoomed = f.canvas->grab();
    for (const int x : {8, 40}) {
        const auto expected = pictura::ImageView::lassoOutlineColorsFor(seed.pixelColor(x, kTraceY));
        const QPoint at = devicePoint(f.canvas, QPointF(x, kTraceY), zoomed);
        QVERIFY2(hasColour(zoomed.toImage(), at, expected.first, 4),
                 qPrintable(QStringLiteral("no local base at x=%1 after zoom/pan").arg(x)));
    }
    f.canvas->clearSelectionPreview();
}

void LassoOutlineContrastTest::dashedTraceUsesLocalDashColour()
{
    Fixture f(*window_, bandSeed(), QStringLiteral("pictura_lasso_outline_dash"));
    QVERIFY2(f.ok(), "lasso outline fixture");
    QVERIFY(showWindow(*window_));
    setCentreZoom(f.canvas, 1.0);

    // A trace inside the saturated green band: the base is the complement and
    // the animated dash is the neutral that contrasts with it.
    const QPolygonF trace{QPointF(34, 24), QPointF(34, 40)};
    f.canvas->setLassoPreview({trace}, false, /*solid=*/false);
    const QPixmap shot = f.canvas->grab();
    const auto expected =
        pictura::ImageView::lassoOutlineColorsFor(QColor(40, 160, 40));
    const QPoint at = devicePoint(f.canvas, QPointF(34, 32), shot);
    QVERIFY2(hasColour(shot.toImage(), at, expected.first, 5), "no complementary base");
    QVERIFY2(hasColour(shot.toImage(), at, expected.second, 5), "no contrasting dash");
    f.canvas->clearSelectionPreview();
}

void LassoOutlineContrastTest::onlyLassoPreviewsAdapt()
{
    {
        Fixture f(*window_, bandSeed(), QStringLiteral("pictura_lasso_outline_lasso"));
        QVERIFY2(f.ok(), "lasso fixture");
        window_->setActiveTool(pictura::ToolId::Lasso);
        f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, int(Qt::NoModifier));
        f.canvas->mouseMoved(QPointF(30, 30));
        QVERIFY(f.canvas->selectionPreviewAdaptiveForTest());
        f.canvas->mouseReleased(QPointF(30, 30));
    }
    {
        Fixture f(*window_, bandSeed(), QStringLiteral("pictura_lasso_outline_polygon"));
        QVERIFY2(f.ok(), "polygonal fixture");
        window_->setActiveTool(pictura::ToolId::PolygonalLasso);
        f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, int(Qt::NoModifier));
        f.canvas->mouseReleased(QPointF(10, 10));
        QVERIFY(f.canvas->selectionPreviewAdaptiveForTest());
        window_->setActiveTool(pictura::ToolId::Move);
    }
    {
        Fixture f(*window_, bandSeed(), QStringLiteral("pictura_lasso_outline_magnetic"));
        QVERIFY2(f.ok(), "magnetic fixture");
        window_->setActiveTool(pictura::ToolId::MagneticLasso);
        f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, int(Qt::NoModifier));
        f.canvas->mouseMoved(QPointF(30, 30));
        QVERIFY(f.canvas->selectionPreviewAdaptiveForTest());
        window_->setActiveTool(pictura::ToolId::Move);
    }
    {
        Fixture f(*window_, bandSeed(), QStringLiteral("pictura_lasso_outline_marquee"));
        QVERIFY2(f.ok(), "marquee fixture");
        window_->setActiveTool(pictura::ToolId::Marquee);
        f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, int(Qt::NoModifier));
        f.canvas->mouseMoved(QPointF(30, 30));
        QVERIFY(!f.canvas->selectionPreviewAdaptiveForTest());
        f.canvas->mouseReleased(QPointF(30, 30));
    }
    {
        Fixture f(*window_, bandSeed(), QStringLiteral("pictura_lasso_outline_patch"));
        QVERIFY2(f.ok(), "patch fixture");
        window_->setActiveTool(pictura::ToolId::Patch);
        f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, int(Qt::NoModifier));
        f.canvas->mouseMoved(QPointF(30, 30));
        QVERIFY(!f.canvas->selectionPreviewAdaptiveForTest());
        f.canvas->mouseReleased(QPointF(30, 30));
    }
}

void LassoOutlineContrastTest::commitAndCancelAreUnchanged()
{
    {
        Fixture f(*window_, bandSeed(), QStringLiteral("pictura_lasso_outline_commit"));
        QVERIFY2(f.ok(), "commit fixture");
        window_->setActiveTool(pictura::ToolId::Lasso);
        auto* options = f.tools->optionsFor<pictura::SelectionOptions>(pictura::ToolId::Lasso);
        QVERIFY(options);
        options->setCombineMode(pictura::SelectionMode::New);
        options->setFeather(0.0);
        options->setAntiAlias(true);

        const int base = f.view->history_index();
        f.canvas->mousePressed(QPointF(3, 3), Qt::LeftButton, int(Qt::NoModifier));
        f.canvas->mouseMoved(QPointF(27, 5));
        f.canvas->mouseMoved(QPointF(23, 27));
        f.canvas->mouseMoved(QPointF(5, 21));
        QVERIFY(f.canvas->selectionPreviewAdaptiveForTest());
        f.canvas->mouseReleased(QPointF(5, 21));
        QVERIFY(!f.canvas->selectionPreviewVisible());
        QCOMPARE(f.view->history_index(), base + 1);
        QVERIFY(f.view->has_selection());
    }
    {
        Fixture f(*window_, bandSeed(), QStringLiteral("pictura_lasso_outline_cancel"));
        QVERIFY2(f.ok(), "cancel fixture");
        window_->setActiveTool(pictura::ToolId::Lasso);

        const int base = f.view->history_index();
        f.canvas->mousePressed(QPointF(10, 10), Qt::LeftButton, int(Qt::NoModifier));
        f.canvas->mouseMoved(QPointF(30, 10));
        f.canvas->mouseMoved(QPointF(30, 30));
        QVERIFY(f.canvas->selectionPreviewAdaptiveForTest());
        f.tools->onSessionCancelled();
        QVERIFY(!f.canvas->selectionPreviewVisible());
        QCOMPARE(f.view->history_index(), base);
        QVERIFY(!f.view->has_selection());
    }
}

PICTURA_QT_TEST_MAIN(LassoOutlineContrastTest)
#include "tst_lasso_outline_contrast.moc"
