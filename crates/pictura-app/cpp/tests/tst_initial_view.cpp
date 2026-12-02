// The automatic initial view (#324): a document set before the canvas has its
// laid-out viewport settles once the real size arrives — 100% and centred when
// the document fits, fit-to-screen and centred when it does not — while an
// explicit user adjustment is kept by later resizes.

#include <QtTest/QtTest>
#include <QtWidgets/QScrollBar>
#include <QtWidgets/QScrollArea>

#include "frame.h"
#include "image_view.h"

#include "qt_test_support.h"

namespace {

double distance(const QPointF& a, const QPointF& b) { return QLineF(a, b).length(); }

QPointF viewportCentre(const pictura::ImageView& canvas)
{
    return QPointF(canvas.width() / 2.0, canvas.height() / 2.0);
}

} // namespace

class InitialViewTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void smallDocumentCentresAtHundredPercent();
    void largeDocumentFitsAndCentres();
    void userZoomSurvivesLaterResizes();
    void explicitFitSurvivesInitialSettleAndResize();
    void fitSettlesWithTabOverflow();
    void tabStripSettlesBeforeCanvasInput();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;

    bool openDocument(int width, int height);
    void closeActiveDocument();
};

void InitialViewTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

bool InitialViewTest::openDocument(int width, int height)
{
    return window_->newDocument(QStringLiteral("InitialView"), width, height,
                                QStringLiteral("rgb"), 8, QStringLiteral("white"));
}

void InitialViewTest::closeActiveDocument()
{
    window_->closeDocument(window_->activeDocumentIndex(), false);
}

void InitialViewTest::smallDocumentCentresAtHundredPercent()
{
    QVERIFY(openDocument(512, 512));
    window_->resize(1400, 1000);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    QCoreApplication::processEvents();

    pictura::ImageView* canvas = window_->imageView();
    QVERIFY(canvas != nullptr);
    QCOMPARE(canvas->zoom(), 1.0);
    const QPointF docCentre(256.0, 256.0);
    QVERIFY2(distance(canvas->imageToWidget(docCentre), viewportCentre(*canvas)) < 1.0,
             "a document smaller than the viewport must be centred at 100%");
    closeActiveDocument();
}

void InitialViewTest::largeDocumentFitsAndCentres()
{
    QVERIFY(openDocument(2000, 2000));
    window_->resize(900, 700);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    QCoreApplication::processEvents();

    pictura::ImageView* canvas = window_->imageView();
    QVERIFY(canvas != nullptr);
    const double fit = std::min(double(canvas->width()) / 2000.0,
                                double(canvas->height()) / 2000.0)
                       * 0.95;
    QVERIFY2(qAbs(canvas->zoom() - fit) < 0.001,
             "a document larger than the viewport must settle at the laid-out fit zoom");
    const QPointF docCentre(1000.0, 1000.0);
    QVERIFY2(distance(canvas->imageToWidget(docCentre), viewportCentre(*canvas)) < 1.0,
             "a fit document must be centred in the viewport");
    closeActiveDocument();
}

void InitialViewTest::userZoomSurvivesLaterResizes()
{
    QVERIFY(openDocument(512, 512));
    window_->resize(1400, 1000);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    QCoreApplication::processEvents();

    pictura::ImageView* canvas = window_->imageView();
    QVERIFY(canvas != nullptr);
    canvas->setZoom(2.0, viewportCentre(*canvas));
    window_->resize(1600, 1100);
    QCoreApplication::processEvents();
    QCOMPARE(canvas->zoom(), 2.0);
    closeActiveDocument();
}

void InitialViewTest::explicitFitSurvivesInitialSettleAndResize()
{
    pictura::ImageView canvas;
    canvas.resize(320, 240);
    QImage image(32, 32, QImage::Format_RGB32);
    image.fill(Qt::white);
    canvas.setImage(image);
    canvas.show();
    canvas.fitOnScreen();
    QCoreApplication::processEvents();
    const auto expectedFit = [&canvas] {
        return std::min(double(canvas.width()), double(canvas.height())) / 32.0 * 0.95;
    };
    QVERIFY(qAbs(canvas.zoom() - expectedFit()) < 0.001);
    canvas.resize(480, 320);
    QCoreApplication::processEvents();
    QVERIFY(qAbs(canvas.zoom() - expectedFit()) < 0.001);
    canvas.setZoom(2.0, viewportCentre(canvas));
    canvas.resize(520, 360);
    QCoreApplication::processEvents();
    QCOMPARE(canvas.zoom(), 2.0);
}

void InitialViewTest::fitSettlesWithTabOverflow()
{
    QVERIFY(openDocument(32, 32));
    window_->resize(1200, 900);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    auto* canvas = window_->imageView();
    auto* scroll = window_->findChild<QScrollBar*>(QStringLiteral("documentTabScrollBar"));
    QVERIFY(canvas && scroll);
    canvas->fitOnScreen();
    window_->setDocumentNameForTest(0, QString(180, QLatin1Char('W')));
    QTRY_VERIFY(scroll->maximum() > 0);
    window_->resize(1000, 700);
    const auto expectedFit = [canvas] {
        return std::min(double(canvas->width()), double(canvas->height())) / 32.0 * 0.95;
    };
    QTRY_VERIFY(qAbs(canvas->zoom() - expectedFit()) < 0.001);
    QSignalSpy zoomChanges(canvas, &pictura::ImageView::zoomChanged);
    QVERIFY(zoomChanges.isValid());
    // A settled fit must not continue oscillating with title and scrollbar layout.
    QVERIFY(!zoomChanges.wait(150));
    QCOMPARE(zoomChanges.count(), 0);
    closeActiveDocument();
}

void InitialViewTest::tabStripSettlesBeforeCanvasInput()
{
    window_->resize(1200, 900);
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    for (bool oversized : {false, true}) {
        QVERIFY(openDocument(1280, 800));
        if (oversized) window_->setDocumentNameForTest(0, QString(180, QLatin1Char('W')));
        auto* canvas = window_->imageView();
        auto* strip = window_->findChild<QScrollArea*>(QStringLiteral("documentTabScroll"));
        QVERIFY(canvas && strip);
        QVERIFY(strip->minimumHeight() > 0);
        const int stripHeight = strip->height();
        const QSize canvasSize = canvas->size();
        QCoreApplication::processEvents();
        QCOMPARE(strip->height(), stripHeight);
        QCOMPARE(canvas->size(), canvasSize);
        closeActiveDocument();
        QCoreApplication::processEvents();
    }
}

PICTURA_QT_TEST_MAIN(InitialViewTest)
#include "tst_initial_view.moc"
