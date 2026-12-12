#include "api/document_bridge.h"
#include "api/history_api.h"
#include "api/paint_bridge.h"
#include "api/engine_bridge.h"
#include "commands.h"
#include "frame.h"
#include "image_view.h"
#include "image_view_compare.h"
#include "options_bar.h"
#include "qt_test_support.h"
#include "quick_compare_bar.h"
#include "toolbox.h"
#include "tools.h"
#include <QtCore/QTemporaryDir>
#include <QtGui/QAction>
#include <QtGui/QMouseEvent>
#include <QtTest/QtTest>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QToolButton>

using namespace pictura;

class QuickCompareTest : public QObject {
    Q_OBJECT
private slots:
    void init();
    void cleanup();
    void toolboxButtonToggles();
    void menuCommandSharesState();
    void commandHasNoDefaultShortcut();
    void disabledWithoutDocument();
    void footerLayoutBothColumnModes();
    void baselineIsOpenedState();
    void newDocumentBaseline();
    void saveKeepsBaseline();
    void reopenTakesNewBaseline();
    void historyLeavesBaseline();
    void leftRightSplit();
    void topBottomSplit();
    void dividerDrag();
    void dividerClampsToDocumentBounds();
    void dividerChromeStaysInsideDocument();
    void dividerClampsWithRotatedView();
    void dividerStaysWhilePanning();
    void singleViewFlips();
    void barsStayInSync();
    void windowRemembersMode();
    void sizeChangeDrawsOriginalSize();
    void toolsGetNoCanvasInput();
    void zoomAndHandWhileComparing();
    void comparisonPreservesEdits();
    void optionsBarComparePage();
    void floatingBarAnatomyAndGrip();
    void moreMenuFollowsMode();
    void exitControls();
    void pickingToolEnds();
    void toolInputResumesAfterExit();
    void windowsCompareIndependently();

private:
    ImageView* canvas() { return window_->imageView(); }
    QuickCompare* compare() { return canvas()->quickCompare(); }
    QToolButton* button()
    {
        return window_->findChild<QToolButton*>(QStringLiteral("quickCompareButton"));
    }
    QAction* action() { return window_->registry()->action(QStringLiteral("view.quickCompare")); }
    OptionsBar* optionsBar() { return window_->findChild<OptionsBar*>(); }
    QuickCompareOptionsPage* page()
    {
        return window_->findChild<QuickCompareOptionsPage*>(QStringLiteral("quickCompareOptions"));
    }
    bool enter()
    {
        if (!compare()->active()) {
            button()->click();
        }
        QCoreApplication::processEvents();
        return compare()->active();
    }
    bool fill(QRgb color)
    {
        PictureView* view = window_->activeView();
        return view && edit_fill(*view, color, -1, QStringLiteral("normal"), 100, false);
    }
    QImage shot()
    {
        QCoreApplication::processEvents();
        return canvas()->grab().toImage();
    }
    // The rendered canvas colour at the centre of document pixel `doc`,
    // shifted `dx` widget pixels along x. Centres keep clear of the pixel grid.
    QColor sample(const QImage& image, QPointF doc, int dx = 0)
    {
        const QPoint p = canvas()->imageToWidget(doc + QPointF(0.5, 0.5)).toPoint() + QPoint(dx, 0);
        const qreal dpr = image.devicePixelRatio();
        return image.pixelColor(int(p.x() * dpr), int(p.y() * dpr));
    }
    static QByteArray name(const QColor& c) { return c.name(QColor::HexArgb).toLatin1(); }
    static bool isWhite(const QColor& c) { return c.red() > 235 && c.green() > 235 && c.blue() > 235; }
    static bool isRed(const QColor& c) { return c.red() > 200 && c.green() < 60 && c.blue() < 60; }
    static bool isBlue(const QColor& c) { return c.blue() > 200 && c.red() < 60 && c.green() < 60; }
    static bool isGray(const QColor& c) { return c.red() == c.green() && c.green() == c.blue(); }
    void mouse(QEvent::Type type, QWidget* target, QPointF pos, Qt::MouseButton button,
               Qt::MouseButtons buttons, Qt::KeyboardModifiers mods = Qt::NoModifier)
    {
        QMouseEvent event(type, pos, target->mapToGlobal(pos), button, buttons, mods);
        QApplication::sendEvent(target, &event);
    }
    void drag(QWidget* target, QPointF from, QPointF to, Qt::KeyboardModifiers mods = Qt::NoModifier)
    {
        mouse(QEvent::MouseButtonPress, target, from, Qt::LeftButton, Qt::LeftButton, mods);
        for (int i = 1; i <= 4; ++i) {
            mouse(QEvent::MouseMove, target, from + (to - from) * (i / 4.0), Qt::NoButton,
                  Qt::LeftButton, mods);
        }
        mouse(QEvent::MouseButtonRelease, target, to, Qt::LeftButton, Qt::NoButton, mods);
        QCoreApplication::processEvents();
    }
    void click(QPointF pos, Qt::KeyboardModifiers mods = Qt::NoModifier)
    {
        drag(canvas(), pos, pos, mods);
    }
    QString tempPath(const QString& name) { return dir_.filePath(name); }

    test::ScopedStateHome stateHome_;
    QTemporaryDir dir_;
    std::unique_ptr<PicturaMainWindow> window_;
};

void QuickCompareTest::init()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(dir_.isValid());
    window_ = test::makeMainWindow();
    QVERIFY(window_);
    window_->resize(1200, 900);
    QVERIFY(window_->newDocument(QStringLiteral("Compare"), 32, 32, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    window_->activeView()->set_gpu_compute(false);
    window_->setActiveTool(ToolId::Brush);
    window_->show();
    QCoreApplication::processEvents();
    QVERIFY(canvas());
    // A small document opens at 100%; fit it so samples land well inside it.
    canvas()->fitOnScreen();
}

void QuickCompareTest::cleanup()
{
    while (window_ && window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    window_.reset();
}

void QuickCompareTest::toolboxButtonToggles()
{
    QVERIFY(button() && button()->isEnabled());
    button()->click();
    QVERIFY(compare()->active());
    QVERIFY(button()->isChecked());
    button()->click();
    QVERIFY(!compare()->active());
    QVERIFY(!button()->isChecked());
}

void QuickCompareTest::menuCommandSharesState()
{
    QVERIFY(action() && action()->isCheckable());
    action()->trigger();
    QVERIFY(compare()->active());
    QVERIFY(action()->isChecked());
    QVERIFY(button()->isChecked());
    action()->trigger();
    QVERIFY(!compare()->active());
    QVERIFY(!action()->isChecked());
}

void QuickCompareTest::commandHasNoDefaultShortcut()
{
    CommandRegistry* registry = window_->registry();
    const QString id = QStringLiteral("view.quickCompare");
    QVERIFY(registry->action(id) != nullptr);
    QVERIFY(registry->defaultShortcuts(id).isEmpty());
    QVERIFY(registry->shortcuts(id).isEmpty());
    const QKeySequence assigned(QStringLiteral("Ctrl+Alt+Shift+F12"));
    registry->setShortcuts(id, {assigned});
    QCOMPARE(registry->commandForShortcut(assigned), id);
    QCOMPARE(registry->action(id)->shortcut(), assigned);
    registry->setShortcuts(id, {});
}

void QuickCompareTest::disabledWithoutDocument()
{
    window_->closeDocument(window_->activeDocumentIndex(), false);
    QCoreApplication::processEvents();
    QVERIFY(!button()->isEnabled());
    window_->registry()->refresh();
    QVERIFY(!action()->isEnabled());
}

void QuickCompareTest::footerLayoutBothColumnModes()
{
    auto* toolbox = window_->findChild<Toolbox*>(QStringLiteral("toolsPanel"));
    QVERIFY(toolbox);
    auto* mask = toolbox->findChild<QToolButton*>(QStringLiteral("paintMaskButton"));
    auto* screen = toolbox->findChild<QToolButton*>(QStringLiteral("screenModeButton"));
    QVERIFY(mask && screen && button());
    const QSize slot = toolbox->slotButtons().first()->size();
    toolbox->setColumns(1);
    QCoreApplication::processEvents();
    QVERIFY(mask->y() < button()->y());
    QVERIFY(button()->y() < screen->y());
    QCOMPARE(button()->size(), slot);
    QCOMPARE(toolbox->minimumWidth(), toolbox->contentWidthForTest());
    const int oneColumn = toolbox->contentWidthForTest();
    toolbox->setColumns(2);
    QCoreApplication::processEvents();
    QCOMPARE(mask->y(), screen->y());
    QVERIFY(button()->y() > mask->y());
    QCOMPARE(button()->size(), slot);
    QCOMPARE(toolbox->minimumWidth(), toolbox->contentWidthForTest());
    const int grid = 2 * slot.width();
    QVERIFY2(button()->width() + mask->width() <= toolbox->contentWidthForTest(),
             "two-column footer fits the grid");
    QVERIFY(toolbox->contentWidthForTest() >= grid);
    // Back to one column: the footer narrows to one slot again.
    toolbox->setColumns(1);
    QCoreApplication::processEvents();
    QVERIFY(mask->y() < button()->y() && button()->y() < screen->y());
    QCOMPARE(toolbox->minimumWidth(), toolbox->contentWidthForTest());
    QCOMPARE(toolbox->contentWidthForTest(), oneColumn);
}

void QuickCompareTest::baselineIsOpenedState()
{
    QVERIFY(fill(qRgba(255, 0, 0, 255)));
    const QString path = tempPath(QStringLiteral("opened.psd"));
    QVERIFY(window_->saveActiveAs(path));
    window_->closeDocument(window_->activeDocumentIndex(), false);
    QVERIFY(window_->openDocumentAtPath(path, false));
    QTRY_VERIFY(window_->activeView() && window_->activeView()->has_document());
    window_->activeView()->set_gpu_compute(false);
    QVERIFY(fill(qRgba(0, 0, 255, 255)));
    QVERIFY(enter());
    compare()->setMode(QuickCompare::Single);
    QVERIFY(isRed(sample(shot(), {16, 24})));
    compare()->setShowingAfter(true);
    QVERIFY(isBlue(sample(shot(), {16, 24})));
}

void QuickCompareTest::newDocumentBaseline()
{
    QVERIFY(fill(qRgba(255, 0, 0, 255)));
    QVERIFY(enter());
    const QImage image = shot();
    QVERIFY(isWhite(sample(image, {8, 24})));
    QVERIFY(isRed(sample(image, {24, 24})));
}

void QuickCompareTest::saveKeepsBaseline()
{
    QVERIFY(fill(qRgba(255, 0, 0, 255)));
    QVERIFY(window_->saveActiveAs(tempPath(QStringLiteral("saved.psd"))));
    QVERIFY(fill(qRgba(0, 0, 255, 255)));
    QVERIFY(enter());
    const QImage image = shot();
    QVERIFY(isWhite(sample(image, {8, 24})));
    QVERIFY(isBlue(sample(image, {24, 24})));
}

void QuickCompareTest::reopenTakesNewBaseline()
{
    QVERIFY(fill(qRgba(255, 0, 0, 255)));
    const QString path = tempPath(QStringLiteral("reopen.psd"));
    QVERIFY(window_->saveActiveAs(path));
    window_->closeDocument(window_->activeDocumentIndex(), false);
    QVERIFY(window_->openDocumentAtPath(path, false));
    QTRY_VERIFY(window_->activeView() && window_->activeView()->has_document());
    QVERIFY(enter());
    QVERIFY(isRed(sample(shot(), {8, 24})));
}

void QuickCompareTest::historyLeavesBaseline()
{
    PictureView* view = window_->activeView();
    QVERIFY(fill(qRgba(255, 0, 0, 255)));
    QVERIFY(history_api::undo(*view));
    QVERIFY(history_api::redo(*view));
    QVERIFY(history_api::purgeHistories(*view));
    QVERIFY(enter());
    const QImage image = shot();
    QVERIFY(isWhite(sample(image, {8, 24})));
    QVERIFY(isRed(sample(image, {24, 24})));
}

void QuickCompareTest::leftRightSplit()
{
    QVERIFY(fill(qRgba(255, 0, 0, 255)));
    QVERIFY(enter());
    QCOMPARE(compare()->mode(), QuickCompare::LeftRight);
    QCOMPARE(compare()->divider(), 0.5);
    QCOMPARE(compare()->dividerWidgetPos(), canvas()->width() / 2.0);
    const QImage image = shot();
    QVERIFY(isWhite(sample(image, {8, 24})));
    QVERIFY(isRed(sample(image, {24, 24})));
}

void QuickCompareTest::topBottomSplit()
{
    QVERIFY(fill(qRgba(255, 0, 0, 255)));
    QVERIFY(enter());
    page()->modeCombo()->setCurrentIndex(1);
    emit page()->modeCombo()->activated(1);
    QCOMPARE(compare()->mode(), QuickCompare::TopBottom);
    const QImage image = shot();
    const QColor top = sample(image, {8, 8});
    QVERIFY2(isWhite(top), name(top));
    QVERIFY(isRed(sample(image, {8, 24})));
}

void QuickCompareTest::dividerDrag()
{
    QVERIFY(fill(qRgba(255, 0, 0, 255)));
    PictureView* view = window_->activeView();
    const int states = history_api::count(*view);
    QVERIFY(enter());
    const double h = canvas()->height();
    const QPointF from(compare()->dividerWidgetPos(), h * 0.3);
    drag(canvas(), from, QPointF(canvas()->width() * 0.25, h * 0.3));
    QVERIFY(qAbs(compare()->divider() - 0.25) < 0.01);
    QCOMPARE(history_api::count(*view), states);
    const double docX = canvas()->widgetToImage(QPointF(canvas()->width() * 0.35, 0)).x();
    const QColor right = sample(shot(), {docX, 24});
    QVERIFY2(isRed(right), name(right));
}

void QuickCompareTest::dividerClampsToDocumentBounds()
{
    QVERIFY(fill(qRgba(255, 0, 0, 255)));
    QVERIFY(enter());
    const QPointF topLeft = canvas()->imageToWidget(QPointF(0, 0));
    const QPointF bottomRight = canvas()->imageToWidget(QPointF(32, 32));
    const double docLeft = topLeft.x();
    const double docRight = bottomRight.x();
    const double docTop = topLeft.y();
    const double docBottom = bottomRight.y();
    QVERIFY(docLeft > 10 && docRight < canvas()->width() - 10);
    QVERIFY(docTop > 10 && docBottom < canvas()->height() - 10);
    const double midY = canvas()->height() / 2.0;
    drag(canvas(), QPointF(compare()->dividerWidgetPos(), midY), QPointF(2, midY));
    QVERIFY2(qAbs(compare()->dividerWidgetPos() - docLeft) <= 1.0, "pinned to the left edge");
    QVERIFY2(isRed(sample(shot(), {16, 16})), "the whole document shows the after side");
    drag(canvas(), QPointF(compare()->dividerWidgetPos(), midY),
         QPointF(canvas()->width() - 2, midY));
    QVERIFY2(qAbs(compare()->dividerWidgetPos() - docRight) <= 1.0, "pinned to the right edge");
    QVERIFY2(isWhite(sample(shot(), {16, 16})), "the whole document shows the before side");
    // Top/Bottom clamps the other axis the same way.
    compare()->setMode(QuickCompare::TopBottom);
    const double midX = canvas()->width() / 2.0;
    drag(canvas(), QPointF(midX, compare()->dividerWidgetPos()), QPointF(midX, 2));
    QVERIFY2(qAbs(compare()->dividerWidgetPos() - docTop) <= 1.0, "pinned to the top edge");
    QVERIFY2(isRed(sample(shot(), {16, 16})), "the whole document shows the after side");
    drag(canvas(), QPointF(midX, compare()->dividerWidgetPos()),
         QPointF(midX, canvas()->height() - 2));
    QVERIFY2(qAbs(compare()->dividerWidgetPos() - docBottom) <= 1.0, "pinned to the bottom edge");
    QVERIFY2(isWhite(sample(shot(), {16, 16})), "the whole document shows the before side");
}

void QuickCompareTest::dividerChromeStaysInsideDocument()
{
    QVERIFY(fill(qRgba(255, 0, 0, 255)));
    QVERIFY(enter());
    const double docTop = canvas()->imageToWidget(QPointF(0, 0)).y();
    QVERIFY(docTop > 6);
    const QImage image = shot();
    const qreal dpr = image.devicePixelRatio();
    const auto pixel = [&](double x, double y) {
        return image.pixelColor(qRound(x * dpr), qRound(y * dpr));
    };
    const int at = qRound(compare()->dividerWidgetPos());
    const double row = docTop - 4.0;
    const QColor margin = pixel(5, row);
    for (int dx = -3; dx <= 3; ++dx) {
        QVERIFY2(pixel(at + dx, row) == margin,
                 "the divider line stops at the document's top edge");
    }
    // The grab zone matches the line: a press in the margin at the divider
    // column pans instead of moving the divider.
    const QPointF offset = canvas()->offset();
    drag(canvas(), QPointF(at, row), QPointF(at + 40, row));
    QVERIFY2(qAbs(canvas()->offset().x() - (offset.x() + 40)) < 1.0, "the margin drag pans");
    QVERIFY(qAbs(compare()->dividerWidgetPos() - at) < 1.0);
}

void QuickCompareTest::dividerClampsWithRotatedView()
{
    PictureView* view = window_->activeView();
    QVERIFY(canvas_size_apply(*view, QStringLiteral("top-left"), 48, 24, 0xff0000u));
    canvas()->fitOnScreen();
    QVERIFY(enter());
    canvas()->setRotation(90.0);
    QCoreApplication::processEvents();
    const QPointF a = canvas()->imageToWidget(QPointF(0, 0));
    const QPointF b = canvas()->imageToWidget(QPointF(48, 24));
    const double docLeft = qMin(a.x(), b.x());
    const double docRight = qMax(a.x(), b.x());
    QVERIFY(docLeft > 10 && docRight < canvas()->width() - 10);
    const double midY = canvas()->height() / 2.0;
    drag(canvas(), QPointF(compare()->dividerWidgetPos(), midY), QPointF(2, midY));
    QVERIFY2(qAbs(compare()->dividerWidgetPos() - docLeft) <= 1.0,
             "the rotated document's left edge bounds the divider");
    drag(canvas(), QPointF(compare()->dividerWidgetPos(), midY),
         QPointF(canvas()->width() - 2, midY));
    QVERIFY2(qAbs(compare()->dividerWidgetPos() - docRight) <= 1.0,
             "the rotated document's right edge bounds the divider");
}

void QuickCompareTest::dividerStaysWhilePanning()
{
    QVERIFY(enter());
    const double before = compare()->dividerWidgetPos();
    canvas()->setZoom(canvas()->zoom() * 4, QPointF(canvas()->width() / 2.0, canvas()->height() / 2.0));
    canvas()->panBy(QPointF(40, 0));
    QCoreApplication::processEvents();
    QCOMPARE(compare()->dividerWidgetPos(), before);
}

void QuickCompareTest::singleViewFlips()
{
    QVERIFY(fill(qRgba(255, 0, 0, 255)));
    QVERIFY(enter());
    compare()->bar()->modeCombo()->setCurrentIndex(2);
    emit compare()->bar()->modeCombo()->activated(2);
    QCOMPARE(compare()->mode(), QuickCompare::Single);
    QCOMPARE(compare()->singleLabel(), QStringLiteral("Before"));
    QVERIFY(isWhite(sample(shot(), {24, 24})));
    click(canvas()->imageToWidget({24, 24}));
    QVERIFY(compare()->showingAfter());
    QCOMPARE(compare()->singleLabel(), QStringLiteral("After"));
    QVERIFY(isRed(sample(shot(), {24, 24})));
    QCOMPARE(compare()->bar()->showToggle()->text(), QStringLiteral("Show Before"));
    compare()->bar()->showToggle()->trigger();
    QVERIFY(!compare()->showingAfter());
    QVERIFY(isWhite(sample(shot(), {24, 24})));
}

void QuickCompareTest::barsStayInSync()
{
    QVERIFY(enter());
    QComboBox* floating = compare()->bar()->modeCombo();
    floating->setCurrentIndex(1);
    emit floating->activated(1);
    QCOMPARE(page()->modeCombo()->currentIndex(), 1);
    page()->modeCombo()->setCurrentIndex(2);
    emit page()->modeCombo()->activated(2);
    QCOMPARE(floating->currentIndex(), 2);
    QCOMPARE(compare()->mode(), QuickCompare::Single);
}

void QuickCompareTest::windowRemembersMode()
{
    QVERIFY(enter());
    compare()->setMode(QuickCompare::TopBottom);
    button()->click();
    QVERIFY(!compare()->active());
    QVERIFY(enter());
    QCOMPARE(compare()->mode(), QuickCompare::TopBottom);
    QCOMPARE(page()->modeCombo()->currentIndex(), 1);
}

void QuickCompareTest::sizeChangeDrawsOriginalSize()
{
    PictureView* view = window_->activeView();
    QVERIFY(canvas_size_apply(*view, QStringLiteral("top-left"), 48, 48, 0xff0000u));
    QCoreApplication::processEvents();
    QVERIFY(enter());
    compare()->setMode(QuickCompare::Single);
    // At 4x the pixel grid stays hidden and a document pixel is 4 screen
    // pixels; the checkerboard's cells are 8 px, so two samples 8 px apart
    // differ only on the checkerboard.
    canvas()->setZoom(4.0, QPointF(canvas()->width() / 2.0, canvas()->height() / 2.0));
    const QImage image = shot();
    const QColor opened0 = sample(image, {8, 8});
    const QColor opened1 = sample(image, {8, 8}, 8);
    QVERIFY2(isWhite(opened0) && isWhite(opened1), name(opened0) + " " + name(opened1));
    const QColor out0 = sample(image, {40, 40});
    const QColor out1 = sample(image, {40, 40}, 8);
    QVERIFY2(!isRed(out0) && !isRed(out1), "the live canvas does not show through");
    QVERIFY2(isGray(out0) && isGray(out1), name(out0) + " " + name(out1));
    QVERIFY2(out0 != out1, "the uncovered area is the checkerboard");
}

void QuickCompareTest::toolsGetNoCanvasInput()
{
    PictureView* view = window_->activeView();
    window_->setActiveTool(ToolId::Brush);
    const QImage pixels = view->canvas_display_image(0, 0, 0, 32, 32);
    const int states = history_api::count(*view);
    QVERIFY(enter());
    canvas()->setZoom(canvas()->zoom() * 3, QPointF(canvas()->width() / 2.0, canvas()->height() / 2.0));
    const QPointF offset = canvas()->offset();
    const QPointF start(canvas()->width() * 0.7, canvas()->height() * 0.4);
    drag(canvas(), start, start + QPointF(-60, 30));
    QVERIFY2(canvas()->offset() != offset, "the drag pans");
    QCOMPARE(view->canvas_display_image(0, 0, 0, 32, 32), pixels);
    QCOMPARE(history_api::count(*view), states);
}

void QuickCompareTest::zoomAndHandWhileComparing()
{
    QVERIFY(enter());
    page()->zoomButton()->click();
    QVERIFY(compare()->zoomNavigation());
    canvas()->setZoom(4.0, QPointF(canvas()->width() / 2.0, canvas()->height() / 2.0));
    const double fit = canvas()->zoom();
    const QPointF at(canvas()->width() * 0.7, canvas()->height() * 0.4);
    click(at);
    QVERIFY(qAbs(canvas()->zoom() - fit * 2) < 1e-6);
    click(at, Qt::AltModifier);
    QVERIFY(qAbs(canvas()->zoom() - fit) < 1e-6);
    click(at);
    page()->handButton()->click();
    QVERIFY(!compare()->zoomNavigation());
    const QPointF offset = canvas()->offset();
    drag(canvas(), at, at + QPointF(-30, 0));
    QVERIFY(qAbs(canvas()->offset().x() - (offset.x() - 30)) < 1.0);
}

void QuickCompareTest::comparisonPreservesEdits()
{
    PictureView* view = window_->activeView();
    QVERIFY(fill(qRgba(255, 0, 0, 255)));
    QVERIFY(!view->add_layer_in(QString()).isEmpty());
    QVERIFY(fill(qRgba(0, 0, 255, 128)));
    const QImage pixels = view->canvas_display_image(0, 0, 0, 32, 32);
    const int layers = view->layer_count();
    const int states = history_api::count(*view);
    const int index = history_api::index(*view);
    const bool dirty = view->is_dirty();
    const int coverage = view->selection_coverage(4, 4);
    QVERIFY(enter());
    for (int mode : {1, 2, 0}) {
        compare()->setMode(QuickCompare::Mode(mode));
        shot();
    }
    drag(canvas(), QPointF(compare()->dividerWidgetPos(), 30), QPointF(canvas()->width() * 0.3, 30));
    compare()->setMode(QuickCompare::Single);
    click(QPointF(canvas()->width() / 2.0, canvas()->height() / 2.0));
    button()->click();
    QVERIFY(!compare()->active());
    QCOMPARE(view->canvas_display_image(0, 0, 0, 32, 32), pixels);
    QCOMPARE(view->layer_count(), layers);
    QCOMPARE(history_api::count(*view), states);
    QCOMPARE(history_api::index(*view), index);
    QCOMPARE(view->is_dirty(), dirty);
    QCOMPARE(view->selection_coverage(4, 4), coverage);
}

void QuickCompareTest::optionsBarComparePage()
{
    QVERIFY(enter());
    QCOMPARE(optionsBar()->currentPageForTest(), static_cast<QWidget*>(page()));
    QVERIFY(page()->modeCombo() && page()->zoomButton() && page()->handButton());
    QCOMPARE(page()->commitButton()->text(), QStringLiteral("✓"));
    QVERIFY(page()->handButton()->isChecked() != page()->zoomButton()->isChecked());
    button()->click();
    QCOMPARE(optionsBar()->currentPageForTest(), optionsBar()->pageForTest(window_->activeTool()));
}

void QuickCompareTest::floatingBarAnatomyAndGrip()
{
    QVERIFY(enter());
    QuickCompareBar* bar = compare()->bar();
    QVERIFY(bar && bar->isVisible());
    QVERIFY(qAbs(bar->geometry().center().x() - canvas()->width() / 2) <= 1);
    const int gap = canvas()->height() - bar->geometry().bottom();
    QVERIFY(gap > 0 && gap < 40);
    bool label = false;
    for (QLabel* l : bar->findChildren<QLabel*>()) {
        label = label || l->text() == QStringLiteral("Compare");
    }
    QVERIFY(label);
    QVERIFY(bar->findChild<QComboBox*>(QStringLiteral("quickCompareBarMode")));
    QVERIFY(bar->findChild<QToolButton*>(QStringLiteral("quickCompareBarMore")));
    QCOMPARE(bar->doneButton()->text(), QStringLiteral("Done"));
    const QPoint start = bar->pos();
    // The grip moves with the bar, so the pointer's global path is fixed up
    // front and each event's local position derived from it.
    QWidget* grip = bar->grip();
    const QPointF from = grip->mapToGlobal(QPointF(grip->rect().center()));
    const auto send = [grip](QEvent::Type type, QPointF global, Qt::MouseButton button,
                             Qt::MouseButtons buttons) {
        QMouseEvent event(type, grip->mapFromGlobal(global), global, button, buttons,
                          Qt::NoModifier);
        QApplication::sendEvent(grip, &event);
    };
    send(QEvent::MouseButtonPress, from, Qt::LeftButton, Qt::LeftButton);
    for (int i = 1; i <= 4; ++i) {
        send(QEvent::MouseMove, from + QPointF(-3000, -50) * (i / 4.0), Qt::NoButton,
             Qt::LeftButton);
    }
    send(QEvent::MouseButtonRelease, from + QPointF(-3000, -50), Qt::LeftButton, Qt::NoButton);
    QCOMPARE(bar->x(), 0);
    QCOMPARE(bar->y(), start.y() - 50);
    QVERIFY(canvas()->rect().contains(bar->geometry()));
}

void QuickCompareTest::moreMenuFollowsMode()
{
    QVERIFY(enter());
    QVERIFY(!compare()->bar()->showToggle()->isEnabled());
    compare()->setMode(QuickCompare::Single);
    QVERIFY(compare()->bar()->showToggle()->isEnabled());
}

void QuickCompareTest::exitControls()
{
    QVERIFY(enter());
    compare()->bar()->doneButton()->click();
    QVERIFY(!compare()->active());
    QVERIFY(!button()->isChecked());
    QVERIFY(enter());
    page()->commitButton()->click();
    QVERIFY(!compare()->active());
    for (Qt::Key key : {Qt::Key_Return, Qt::Key_Escape}) {
        QVERIFY(enter());
        QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier);
        QApplication::sendEvent(canvas(), &press);
        QCoreApplication::processEvents();
        QVERIFY(!compare()->active());
        QVERIFY(!button()->isChecked());
        QVERIFY(!action()->isChecked());
    }
}

void QuickCompareTest::pickingToolEnds()
{
    QVERIFY(enter());
    window_->setActiveTool(ToolId::Eraser);
    QCoreApplication::processEvents();
    QVERIFY(!compare()->active());
    QVERIFY(!button()->isChecked());
    QCOMPARE(optionsBar()->currentPageForTest(), optionsBar()->pageForTest(ToolId::Eraser));
}

void QuickCompareTest::toolInputResumesAfterExit()
{
    PictureView* view = window_->activeView();
    QVERIFY(enter());
    button()->click();
    QVERIFY(!compare()->active());
    const QImage pixels = view->canvas_display_image(0, 0, 0, 32, 32);
    const int states = history_api::count(*view);
    drag(canvas(), canvas()->imageToWidget({4, 16}), canvas()->imageToWidget({28, 16}));
    QTRY_COMPARE(history_api::count(*view), states + 1);
    QVERIFY(view->canvas_display_image(0, 0, 0, 32, 32) != pixels);
}

void QuickCompareTest::windowsCompareIndependently()
{
    ImageView* first = canvas();
    QVERIFY(enter());
    QVERIFY(window_->newDocument(QStringLiteral("Second"), 32, 32, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    QCoreApplication::processEvents();
    QVERIFY(canvas() != first);
    QVERIFY(!compare()->active());
    QVERIFY(!button()->isChecked());
    QVERIFY(optionsBar()->currentPageForTest() != static_cast<QWidget*>(page()));
    window_->setActiveDocumentIndex(0);
    QCoreApplication::processEvents();
    QCOMPARE(canvas(), first);
    QVERIFY(compare()->active());
    QVERIFY(button()->isChecked());
    QCOMPARE(optionsBar()->currentPageForTest(), static_cast<QWidget*>(page()));
}

PICTURA_QT_TEST_SHARDED_MAIN(QuickCompareTest)
#include "tst_quick_compare.moc"
