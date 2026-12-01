#include <QtTest/QtTest>
#include <QtGui/QKeyEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QLineEdit>
#include <algorithm>

#include "api/document_api.h"
#include "api/layers_bridge.h"
#include "api/paint_bridge.h"
#include "api/selection_bridge.h"
#include "commands.h"
#include "document_float_window.h"
#include "frame.h"
#include "image_view.h"
#include "panels/color_panel.h"
#include "panels/layers_panel.h"
#include "qt_test_support.h"
#include "tools.h"

using namespace pictura;

class QuickFillTest : public QObject {
    Q_OBJECT
private slots:
    void init();
    void cleanup();
    void coloursAndSelection();
    void wholeLayer();
    void preserveTransparency();
    void refusedTargets();
    void layerMask();
    void quickMask();
    void textOwnership();
    void toolOwnership();
    void workspaceRouting();
    void noAutoRepeat();
    void floatingDocument();
    void floatingOwnership();
    void recordsFill();
private:
    void press(Qt::KeyboardModifiers modifiers);
    test::ScopedStateHome home_;
    std::unique_ptr<PicturaMainWindow> window_;
    PictureView* view_ = nullptr;
    ImageView* canvas_ = nullptr;
    ColorState* colors_ = nullptr;
};

void QuickFillTest::init()
{
    QVERIFY(home_.isValid());
    window_ = test::makeMainWindow();
    QVERIFY(window_);
    QVERIFY(window_->newDocument(QStringLiteral("Quick Fill"), 64, 64, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    view_ = window_->activeView();
    canvas_ = window_->imageView();
    colors_ = window_->findChild<ColorState*>();
    QVERIFY(view_ && canvas_ && colors_);
    view_->set_gpu_compute(false);
    window_->show();
    window_->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(window_.get()));
    canvas_->setFocus();
}

void QuickFillTest::cleanup()
{
    while (window_ && window_->activeDocumentIndex() >= 0)
        window_->closeDocument(window_->activeDocumentIndex(), false);
    window_.reset();
}

void QuickFillTest::press(Qt::KeyboardModifiers modifiers)
{
    QTest::keyClick(canvas_, Qt::Key_Backspace, modifiers);
}

void QuickFillTest::coloursAndSelection()
{
    colors_->setForeground(QColor(220, 30, 40));
    colors_->setBackground(QColor(20, 70, 180));
    QVERIFY(view_->select_rect(5, 5, 20, 20, QStringLiteral("new"), 0));
    for (const auto modifiers : {Qt::AltModifier, Qt::ControlModifier}) {
        const QRgb before = view_->composite_argb(10, 10);
        const QRgb outside = view_->composite_argb(40, 40);
        const int history = view_->history_index();
        press(modifiers);
        QCOMPARE(view_->composite_argb(10, 10), modifiers == Qt::AltModifier
            ? qRgb(220, 30, 40) : qRgb(20, 70, 180));
        QCOMPARE(view_->composite_argb(40, 40), outside);
        QCOMPARE(view_->history_index(), history + 1);
        QCOMPARE(view_->history_label(view_->history_index()), QStringLiteral("Fill"));
        view_->undo();
        QCOMPARE(view_->composite_argb(10, 10), before);
    }
}

void QuickFillTest::wholeLayer()
{
    colors_->setForeground(Qt::red);
    const int history = view_->history_count();
    press(Qt::AltModifier);
    QCOMPARE(view_->composite_argb(0, 0), qRgb(255, 0, 0));
    QCOMPARE(view_->composite_argb(63, 63), qRgb(255, 0, 0));
    QCOMPARE(view_->history_count(), history + 1);
}

void QuickFillTest::preserveTransparency()
{
    const int layer = view_->add_layer(0);
    QVERIFY(layer > 0);
    window_->selectLayerPath(QString::number(layer));
    QVERIFY(view_->select_rect(0, 0, 20, 20, QStringLiteral("new"), 0));
    QVERIFY(edit_fill(*view_, qRgba(0, 0, 0, 255), -1, QStringLiteral("normal"), 50, false));
    QVERIFY(view_->select_rect(20, 0, 20, 20, QStringLiteral("new"), 0));
    QVERIFY(edit_fill(*view_, qRgba(0, 0, 0, 255), -1, QStringLiteral("normal"), 100, false));
    view_->deselect();
    const QRgb partial = view_->composite_argb(10, 10);
    const QRgb empty = view_->composite_argb(40, 40);
    colors_->setForeground(Qt::red);
    colors_->setBackground(Qt::blue);
    for (const auto modifiers : {Qt::AltModifier, Qt::ControlModifier}) {
        press(modifiers | Qt::ShiftModifier);
        const QColor result = QColor::fromRgb(view_->composite_argb(10, 10));
        QVERIFY(result != QColor::fromRgb(partial));
        QCOMPARE(view_->composite_argb(40, 40), empty);
        QCOMPARE(view_->composite_argb(30, 10), modifiers == Qt::AltModifier
            ? qRgb(255, 0, 0) : qRgb(0, 0, 255));
        QVERIFY(qAbs(result.green() - QColor::fromRgb(partial).green()) <= 1);
        view_->undo();
        QCOMPARE(view_->composite_argb(10, 10), partial);
    }
}

void QuickFillTest::refusedTargets()
{
    colors_->setForeground(Qt::white);
    const int history = view_->history_count();
    press(Qt::AltModifier);
    QCOMPARE(view_->history_count(), history);
    const int layer = view_->add_layer(0);
    QVERIFY(layer > 0);
    window_->selectLayerPath(QString::number(layer));
    QVERIFY(view_->set_layer_lock(layer, QStringLiteral("pixels"), true));
    const int lockedHistory = view_->history_count();
    colors_->setForeground(Qt::red);
    press(Qt::AltModifier);
    QCOMPARE(view_->history_count(), lockedHistory);
    set_layer_target(*view_, QStringList(), QString());
    const int invalidHistory = view_->history_count();
    press(Qt::AltModifier);
    QCOMPARE(view_->history_count(), invalidHistory);
    window_->closeDocument(window_->activeDocumentIndex(), false);
    canvas_ = nullptr;
    view_ = nullptr;
    QTest::keyClick(window_.get(), Qt::Key_Backspace, Qt::AltModifier);
    QVERIFY(!window_->activeView() || !window_->activeView()->has_document());
}

void QuickFillTest::layerMask()
{
    const int layer = view_->add_layer(0);
    QVERIFY(layer > 0);
    const QString path = QString::number(layer);
    window_->selectLayerPath(path);
    QVERIFY(layer_mask_add(*view_, QStringLiteral("reveal-all")));
    QVERIFY(mask_edit_target_set(*view_, path));
    window_->refresh();
    const QImage original = view_->image();
    colors_->setForeground(QColor(64, 64, 64));
    colors_->setBackground(QColor(192, 192, 192));
    for (const auto modifiers : {Qt::AltModifier, Qt::ControlModifier}) {
        const int history = view_->history_index();
        press(modifiers);
        QCOMPARE(view_->history_index(), history + 1);
        int w = 0, h = 0;
        const auto bytes = channels_active_mask_thumbnail(*view_, 64, w, h);
        QVERIFY(!bytes.empty());
        QCOMPARE(int(bytes[0]), modifiers == Qt::AltModifier ? 64 : 192);
        QCOMPARE(view_->image(), original);
        view_->undo();
        const auto restored = channels_active_mask_thumbnail(*view_, 64, w, h);
        QCOMPARE(int(restored[0]), 255);
    }
}

void QuickFillTest::quickMask()
{
    const int layer = view_->add_layer(0);
    QVERIFY(layer > 0);
    const QString path = QString::number(layer);
    window_->selectLayerPath(path);
    QVERIFY(layer_mask_add(*view_, QStringLiteral("reveal-all")));
    QVERIFY(mask_edit_target_set(*view_, path));
    const QImage original = view_->image();
    int w = 0, h = 0;
    const auto mask = channels_active_mask_thumbnail(*view_, 64, w, h);
    QVERIFY(quick_mask_set(*view_, true));
    colors_->setForeground(QColor(64, 64, 64));
    colors_->setBackground(QColor(192, 192, 192));
    for (const auto modifiers : {Qt::AltModifier, Qt::ControlModifier}) {
        const int before = quick_mask_coverage(*view_, 10, 10);
        press(modifiers);
        QCOMPARE(quick_mask_coverage(*view_, 10, 10), modifiers == Qt::AltModifier ? 64 : 192);
        QCOMPARE(view_->image(), original);
        view_->undo();
        QCOMPARE(quick_mask_coverage(*view_, 10, 10), before);
    }
    QVERIFY(quick_mask_set(*view_, false));
    const auto restored = channels_active_mask_thumbnail(*view_, 64, w, h);
    QCOMPARE(restored.size(), mask.size());
    QVERIFY(std::equal(mask.begin(), mask.end(), restored.begin()));
}

void QuickFillTest::textOwnership()
{
    const int history = view_->history_count();
    QLineEdit edit(window_.get());
    edit.setText(QStringLiteral("one two"));
    edit.show();
    edit.setFocus();
    QTRY_COMPARE(QApplication::focusWidget(), static_cast<QWidget*>(&edit));
    QTest::keyClick(&edit, Qt::Key_Backspace, Qt::ControlModifier);
    QVERIFY(edit.text() != QStringLiteral("one two"));
    QCOMPARE(view_->history_count(), history);
    canvas_->setFocus();
    window_->setActiveTool(ToolId::HorizontalType);
    QTest::mouseClick(canvas_, Qt::LeftButton, Qt::NoModifier,
                      canvas_->imageToWidget(QPointF(10, 30)).toPoint());
    QTest::keyClicks(canvas_, QStringLiteral("x"));
    QVERIFY(canvas_->typeOverlayHasTextForTest());
    press(Qt::AltModifier);
    QVERIFY(!canvas_->typeOverlayHasTextForTest());
    QCOMPARE(view_->history_count(), history);
    QTest::keyClick(canvas_, Qt::Key_Escape);
}

void QuickFillTest::toolOwnership()
{
    const int layer = view_->add_layer(0);
    QVERIFY(layer > 0);
    window_->selectLayerPath(QString::number(layer));
    QVERIFY(edit_fill(*view_, qRgb(30, 80, 220), -1, QStringLiteral("normal"), 100, false));
    const int history = view_->history_count();
    QVERIFY(window_->registry()->dispatch(QStringLiteral("edit.puppet.warp")));
    QTest::mouseClick(canvas_, Qt::LeftButton, Qt::NoModifier,
                      canvas_->imageToWidget(QPointF(30, 30)).toPoint());
    QCOMPARE(canvas_->puppetWarpPinCountForTest(), qsizetype(1));
    press(Qt::AltModifier);
    QCOMPARE(canvas_->puppetWarpPinCountForTest(), qsizetype(0));
    QCOMPARE(view_->history_count(), history);
    QTest::keyClick(canvas_, Qt::Key_Escape);
}

void QuickFillTest::workspaceRouting()
{
    auto* panel = window_->findChild<LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel);
    colors_->setForeground(Qt::red);
    panel->setFocus();
    const int history = view_->history_count();
    QTest::keyClick(panel, Qt::Key_Backspace, Qt::AltModifier);
    QCOMPARE(view_->history_count(), history + 1);
    QVERIFY(view_->select_rect(5, 5, 10, 10, QStringLiteral("new"), 0));
    const int selected = view_->history_count();
    QTest::keyClick(panel, Qt::Key_Backspace);
    QCOMPARE(view_->history_count(), selected + 1);
    QCOMPARE(view_->history_label(view_->history_index()), QStringLiteral("Clear"));
}

void QuickFillTest::noAutoRepeat()
{
    colors_->setForeground(Qt::red);
    colors_->setBackground(Qt::blue);
    const Qt::KeyboardModifiers chords[] = {Qt::AltModifier, Qt::ControlModifier,
                                             Qt::AltModifier | Qt::ShiftModifier,
                                             Qt::ControlModifier | Qt::ShiftModifier};
    for (const auto modifiers : chords) {
        const QRgb before = view_->composite_argb(10, 10);
        const int history = view_->history_index();
        colors_->setForeground(Qt::red);
        colors_->setBackground(Qt::blue);
        QTest::keyPress(canvas_, Qt::Key_Backspace, modifiers);
        const QRgb filled = view_->composite_argb(10, 10);
        QVERIFY(filled != before);
        colors_->setForeground(Qt::green);
        colors_->setBackground(Qt::green);
        QKeyEvent repeat(QEvent::KeyPress, Qt::Key_Backspace, modifiers, QString(), true, 1);
        QApplication::sendEvent(canvas_, &repeat);
        QApplication::sendEvent(canvas_, &repeat);
        QTest::keyRelease(canvas_, Qt::Key_Backspace, modifiers);
        QCOMPARE(view_->composite_argb(10, 10), filled);
        QCOMPARE(view_->history_index(), history + 1);
        view_->undo();
        QCOMPARE(view_->composite_argb(10, 10), before);
    }
}

void QuickFillTest::floatingDocument()
{
    QVERIFY(window_->floatDocumentForTest(0));
    auto* floating = window_->floatWindowForTest(0);
    QVERIFY(floating);
    floating->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(floating));
    canvas_ = window_->canvasAt(0);
    QVERIFY(canvas_);
    canvas_->setFocus();
    colors_->setForeground(Qt::red);
    const int history = view_->history_index();
    press(Qt::AltModifier);
    QCOMPARE(view_->composite_argb(10, 10), qRgb(255, 0, 0));
    QCOMPARE(view_->history_index(), history + 1);
}

void QuickFillTest::floatingOwnership()
{
    const int layer = view_->add_layer(0);
    QVERIFY(layer > 0);
    window_->selectLayerPath(QString::number(layer));
    QVERIFY(edit_fill(*view_, qRgb(30, 80, 220), -1, QStringLiteral("normal"), 100, false));
    QVERIFY(window_->floatDocumentForTest(0));
    auto* floating = window_->floatWindowForTest(0);
    QVERIFY(floating);
    floating->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(floating));
    canvas_ = window_->canvasAt(0);
    QVERIFY(canvas_);
    canvas_->setFocus();
    const int history = view_->history_index();
    window_->setActiveTool(ToolId::HorizontalType);
    QTest::mouseClick(canvas_, Qt::LeftButton, Qt::NoModifier,
                      canvas_->imageToWidget(QPointF(10, 30)).toPoint());
    QTest::keyClicks(canvas_, QStringLiteral("x"));
    QVERIFY(canvas_->typeOverlayHasTextForTest());
    press(Qt::AltModifier);
    QVERIFY(!canvas_->typeOverlayHasTextForTest());
    QCOMPARE(view_->history_index(), history);
    QTest::keyClick(canvas_, Qt::Key_Escape);
    QVERIFY(window_->registry()->dispatch(QStringLiteral("edit.puppet.warp")));
    QTest::mouseClick(canvas_, Qt::LeftButton, Qt::NoModifier,
                      canvas_->imageToWidget(QPointF(30, 30)).toPoint());
    QCOMPARE(canvas_->puppetWarpPinCountForTest(), qsizetype(1));
    press(Qt::AltModifier);
    QCOMPARE(canvas_->puppetWarpPinCountForTest(), qsizetype(0));
    QCOMPARE(view_->history_index(), history);
    QTest::keyClick(canvas_, Qt::Key_Escape);
}

void QuickFillTest::recordsFill()
{
    QString id;
    CommandParams recorded;
    window_->registry()->setRecordingSink([&](const QString& name, const CommandParams& params) {
        id = name;
        recorded = params;
    });
    colors_->setForeground(Qt::red);
    press(Qt::AltModifier | Qt::ShiftModifier);
    window_->registry()->setRecordingSink({});
    QCOMPARE(id, QString::fromLatin1(command_ids::EditFill));
    QCOMPARE(uint32_t(recorded.values.value(QStringLiteral("color")).toDouble()), uint32_t(qRgb(255, 0, 0)));
    QCOMPARE(recorded.values.value(QStringLiteral("mode")).toString(), QStringLiteral("normal"));
    QCOMPARE(recorded.values.value(QStringLiteral("opacity")).toInt(), 100);
    QVERIFY(recorded.values.value(QStringLiteral("preserveTransparency")).toBool());
}

PICTURA_QT_TEST_MAIN(QuickFillTest)
#include "tst_quick_fill.moc"
