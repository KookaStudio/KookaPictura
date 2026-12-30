// The Light adjustment layer (#1517): creation from the Layer menu, editing in
// the Properties panel, Image > Adjustments > Light…, and a saved layer that
// reopens editable.
#include <QtTest/QtTest>
#include "adjustment_dialog.h"
#include "api/document_bridge.h"
#include "api/filters_bridge.h"
#include "api/layers_api.h"
#include "api/layers_bridge.h"
#include "commands.h"
#include "frame.h"
#include "layer_new_dialog.h"
#include "panels/layers_panel_test_access.h"
#include "panels/properties_panel.h"
#include "tools.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QElapsedTimer>
#include <QtCore/QEventLoop>
#include <QtCore/QTemporaryDir>
#include <QtGui/QAction>
#include <QtGui/QImage>
#include <QtWidgets/QDialog>
#include <QtWidgets/QSlider>

#include "qt_test_support.h"

namespace {

const QStringList kKeys = {QStringLiteral("exposure"), QStringLiteral("contrast"),
                           QStringLiteral("highlights"), QStringLiteral("shadows"),
                           QStringLiteral("whites"), QStringLiteral("blacks")};

QByteArray lightBlock()
{
    const ::rust::Vec<std::uint8_t> v =
        pictura::image_adjustment_default(QStringLiteral("light"), 0x000000u, 0xffffffu, false);
    return QByteArray(reinterpret_cast<const char*>(v.data()), qsizetype(v.size()));
}

void waitForPreview(pictura::PictureView& view)
{
    QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    QElapsedTimer elapsed;
    elapsed.start();
    while (pictura::image_adjust_preview_busy(view) && elapsed.elapsed() < 5000) {
        QCoreApplication::processEvents(QEventLoop::AllEvents, 10);
    }
    pictura::image_adjust_preview_poll(view);
    QCoreApplication::processEvents();
}

bool near(QRgb a, QRgb b)
{
    return qAbs(qRed(a) - qRed(b)) <= 1 && qAbs(qGreen(a) - qGreen(b)) <= 1
           && qAbs(qBlue(a) - qBlue(b)) <= 1;
}

} // namespace

class LightAdjustmentTest : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void createsLightLayer();
    void propertiesEditsSixControls();
    void imageDialogAppliesDestructively();
    void reopenedLightLayerStaysEditable();
    void clarityDehazeReopensEditable();

private:
    // Open a 16x16 image filled with `color`, saved as `name`, as the active view.
    bool openImage(const QColor& color, const QString& name);
    // Select the topmost adjustment row and show it in the Properties panel.
    bool selectAdjustment(const QString& title = QStringLiteral("Light"));
    QSlider* slider(const QString& key) const;

    pictura::test::ScopedStateHome stateHome_;
    QTemporaryDir dir_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::PropertiesPanel* panel_ = nullptr;
    pictura::LayersPanel* layers_ = nullptr;
};

void LightAdjustmentTest::initTestCase()
{
    QVERIFY(stateHome_.isValid() && dir_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    panel_ = window_->findChild<pictura::PropertiesPanel*>(QStringLiteral("propertiesPanel"));
    layers_ = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(panel_ && layers_);
}

void LightAdjustmentTest::cleanup()
{
    while (window_ && window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    view_ = nullptr;
}

bool LightAdjustmentTest::openImage(const QColor& color, const QString& name)
{
    QImage image(16, 16, QImage::Format_RGB32);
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

bool LightAdjustmentTest::selectAdjustment(const QString& title)
{
    QString path;
    for (int i = 0; i < pictura::layers_api::rowCount(*view_); ++i) {
        const auto row = pictura::layers_api::rowAt(*view_, i);
        if (row.hasAdjustment && row.name.startsWith(title)) {
            path = row.path;
            break;
        }
    }
    panel_->setView(view_);
    layers_->setView(view_);
    if (path.isEmpty() || !layersTest(*layers_).selectRowForTest(path)) {
        return false;
    }
    view_->set_presented_view(0, 0, 0, 16, 16);
    panel_->refresh();
    return panel_->pathForTest() == path;
}

QSlider* LightAdjustmentTest::slider(const QString& key) const
{
    return qobject_cast<QSlider*>(panel_->controlForTest(key));
}

// Layer > New Adjustment Layer > Light… adds a selected "Light" layer whose
// six controls open at 0; Undo removes it.
void LightAdjustmentTest::createsLightLayer()
{
    QVERIFY(window_->newDocument(QStringLiteral("Light"), 16, 16, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    view_ = window_->activeView();
    QVERIFY(view_);
    pictura::CommandRegistry* registry = window_->registry();
    registry->refresh();
    QAction* action = registry->action(pictura::commandIdForPath(
        {QStringLiteral("Layer"), QStringLiteral("New Adjustment Layer"), QStringLiteral("Light")}));
    QVERIFY(action && action->isEnabled());
    QCOMPARE(action->text(), QStringLiteral("Light…"));
    const int before = pictura::layers_api::rowCount(*view_);
    pictura::test::driveNextDialog(pictura::LayerNewDialog::staticMetaObject, [](QDialog* dialog) { dialog->accept(); });
    action->trigger();
    QCoreApplication::processEvents();
    QCOMPARE(pictura::layers_api::rowCount(*view_), before + 1);
    QVERIFY(selectAdjustment());
    QCOMPARE(panel_->messageForTest(), QStringLiteral("Light"));
    for (const QString& key : kKeys) {
        QSlider* control = slider(key);
        QVERIFY2(control, qPrintable(key));
        QCOMPARE(control->value(), 0);
    }
    QVERIFY(view_->undo());
    QCOMPARE(pictura::layers_api::rowCount(*view_), before);
}

// The six sliders carry the documented ranges; an edit is one history state
// that changes the canvas, and Undo restores the values and the pixels.
void LightAdjustmentTest::propertiesEditsSixControls()
{
    QVERIFY(openImage(QColor(90, 120, 150), QStringLiteral("edit.png")));
    QVERIFY(view_->add_adjustment(QStringLiteral("light")));
    QVERIFY(selectAdjustment());
    for (const QString& key : kKeys) {
        QSlider* control = slider(key);
        QVERIFY2(control, qPrintable(key));
        // Exposure shows two decimals, so its slider counts hundredths.
        const int limit = key == QStringLiteral("exposure") ? 500 : 100;
        QCOMPARE(control->minimum(), -limit);
        QCOMPARE(control->maximum(), limit);
    }
    const QRgb before = view_->composite_argb(4, 4);
    const int history = view_->history_count();
    // The panel applies one pending key per preview pass; let it land between
    // the two edits, as it does between a user's two drags.
    slider(QStringLiteral("exposure"))->setValue(100);
    QCoreApplication::processEvents();
    slider(QStringLiteral("blacks"))->setValue(-50);
    panel_->commitForTest();
    QCOMPARE(view_->history_count(), history + 1);
    const QRgb after = view_->composite_argb(4, 4);
    QVERIFY(after != before);
    QVERIFY2(qGreen(after) > qGreen(before), "+1 EV brightens the mid-tone");

    QVERIFY(view_->undo());
    panel_->refresh();
    QCOMPARE(slider(QStringLiteral("exposure"))->value(), 0);
    QCOMPARE(slider(QStringLiteral("blacks"))->value(), 0);
    QCOMPARE(view_->composite_argb(4, 4), before);
}

// The dialog opens at the defaults and applies destructively; the result is the
// one a Light layer with the same values composites.
void LightAdjustmentTest::imageDialogAppliesDestructively()
{
    const QColor source(200, 140, 60);
    QVERIFY(openImage(source, QStringLiteral("dialog.png")));
    const QRgb before = view_->composite_argb(5, 5);
    const int history = view_->history_count();
    {
        const auto dialog = pictura::makeAdjustmentDialog(QStringLiteral("light"), view_,
                                                          lightBlock(), QRect());
        for (const QString& key : kKeys) {
            auto* control = qobject_cast<QSlider*>(dialog->controlForTest(key));
            QVERIFY2(control, qPrintable(key));
            QCOMPARE(control->value(), 0);
        }
        qobject_cast<QSlider*>(dialog->controlForTest(QStringLiteral("highlights")))
            ->setValue(-60);
        waitForPreview(*view_);
        dialog->accept();
    }
    const QRgb applied = view_->composite_argb(5, 5);
    QVERIFY(applied != before);
    QCOMPARE(view_->history_count(), history + 1);
    QCOMPARE(view_->history_label(view_->history_index()), QStringLiteral("Light"));

    // The same Light as a layer over the same pixels composites to the result.
    QVERIFY(openImage(source, QStringLiteral("layered.png")));
    QVERIFY(view_->add_adjustment(QStringLiteral("light")));
    QVERIFY(selectAdjustment());
    slider(QStringLiteral("highlights"))->setValue(-60);
    panel_->commitForTest();
    const QRgb layered = view_->composite_argb(5, 5);
    QVERIFY2(near(layered, applied),
             qPrintable(QStringLiteral("layer %1 vs applied %2")
                            .arg(layered, 0, 16)
                            .arg(applied, 0, 16)));
}

// A saved Light layer reopens as a Light layer with its values and the same
// composite.
void LightAdjustmentTest::reopenedLightLayerStaysEditable()
{
    QVERIFY(openImage(QColor(70, 160, 110), QStringLiteral("reopen.png")));
    QVERIFY(view_->add_adjustment(QStringLiteral("light")));
    QVERIFY(selectAdjustment());
    slider(QStringLiteral("exposure"))->setValue(125);
    QCoreApplication::processEvents();
    slider(QStringLiteral("blacks"))->setValue(-30);
    panel_->commitForTest();
    const QRgb saved = view_->composite_argb(3, 3);

    const QString file = dir_.filePath(QStringLiteral("light-reopen.psd"));
    QVERIFY(view_->save(file));
    QVERIFY(window_->closeActiveDocument(false));
    QVERIFY(window_->openDocumentAtPath(file));
    QCoreApplication::processEvents();
    view_ = window_->activeView();
    QVERIFY(view_);
    QVERIFY(selectAdjustment());
    QCOMPARE(panel_->messageForTest(), QStringLiteral("Light"));
    QCOMPARE(slider(QStringLiteral("exposure"))->value(), 125);
    QCOMPARE(slider(QStringLiteral("blacks"))->value(), -30);
    QCOMPARE(slider(QStringLiteral("contrast"))->value(), 0);
    QCOMPARE(view_->composite_argb(3, 3), saved);
}

void LightAdjustmentTest::clarityDehazeReopensEditable()
{
    const QString title = QStringLiteral("Clarity and Dehaze");
    const QString clarity = QStringLiteral("clarity");
    const QString dehaze = QStringLiteral("dehaze");
    QVERIFY(openImage(QColor(80, 110, 150), QStringLiteral("haze.png")));
    const QRgb original = view_->composite_argb(3, 3);
    auto* registry = window_->registry();
    registry->refresh();
    QAction* action = registry->action(pictura::commandIdForPath(
        {QStringLiteral("Layer"), QStringLiteral("New Adjustment Layer"), title}));
    QVERIFY(action && action->isEnabled());
    QCOMPARE(action->text(), QStringLiteral("Clarity and Dehaze…"));
    pictura::test::driveNextDialog(pictura::LayerNewDialog::staticMetaObject,
                                   [](QDialog* dialog) { dialog->accept(); });
    action->trigger();
    QCoreApplication::processEvents();
    QVERIFY(selectAdjustment(title));
    QCOMPARE(panel_->messageForTest(), title);
    for (const QString& key : {clarity, dehaze}) {
        QVERIFY(slider(key));
        QCOMPARE(slider(key)->minimum(), -100);
        QCOMPARE(slider(key)->maximum(), 100);
        QCOMPARE(slider(key)->value(), 0);
    }
    QCOMPARE(view_->composite_argb(3, 3), original);
    slider(clarity)->setValue(61);
    QCoreApplication::processEvents();
    slider(dehaze)->setValue(-29);
    panel_->commitForTest();
    const QRgb saved = view_->composite_argb(3, 3);
    QVERIFY(saved != original);

    const QString file = dir_.filePath(QStringLiteral("haze.psd"));
    QVERIFY(view_->save(file));
    QVERIFY(window_->closeActiveDocument(false));
    QVERIFY(window_->openDocumentAtPath(file));
    QCoreApplication::processEvents();
    view_ = window_->activeView();
    QVERIFY(view_);
    QVERIFY(selectAdjustment(title));
    QVERIFY(slider(clarity) && slider(dehaze));
    QCOMPARE(slider(clarity)->value(), 61);
    QCOMPARE(slider(dehaze)->value(), -29);
    QCOMPARE(view_->composite_argb(3, 3), saved);
    slider(dehaze)->setValue(75);
    panel_->commitForTest();
    QVERIFY(view_->composite_argb(3, 3) != saved);
    QVERIFY(view_->undo());
    panel_->refresh();
    QCOMPARE(slider(dehaze)->value(), -29);
    QCOMPARE(view_->composite_argb(3, 3), saved);
}

PICTURA_QT_TEST_MAIN(LightAdjustmentTest)
#include "tst_light_adjustment.moc"
