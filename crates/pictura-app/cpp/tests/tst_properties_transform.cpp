// The Properties panel's Transform angle controls (the Angle field and the
// circular angle picker) on a real layer, driven the way a user drives them.

#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QToolButton>

#include "frame.h"
#include "image_view.h"
#include "api/layers_api.h"
#include "api/layers_bridge.h"
#include "api/transform_api.h"
#include "panels/angle_dial.h"
#include "panels/layers_panel_test_access.h"
#include "panels/numeric_field.h"
#include "panels/properties_panel.h"
#include "panels/properties_pixel_layer.h"

#include "qt_test_support.h"

#include <memory>

class PropertiesTransformTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void typedAngleTurnsAnOffCentreLayer();
    void dialTurnsTheLayerAndCommitsOnce();
    void sizeAfterRotationsReadsVisiblePixels();
    void angleShowsTheLayersRotation();
    void undoneHalfTurnReadsZero();
    void typedXMovesAMaskedLayerByTheShownBox();

private:
    // A 100x60 white document with a 20x10 layer copied from (60, 20), selected
    // and shown in the panel; returns the layer's path or empty.
    QString setupOffCentreLayer(const QString& name);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::PropertiesPanel* panel_ = nullptr;
};

void PropertiesTransformTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(pictura::test::startWithSnapOff());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->show();
    QCoreApplication::processEvents();
}

void PropertiesTransformTest::cleanup()
{
    while (window_ && window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    view_ = nullptr;
    panel_ = nullptr;
}

QString PropertiesTransformTest::setupOffCentreLayer(const QString& name)
{
    if (!window_->newDocument(name, 100, 60, QStringLiteral("rgb"), 8,
                              QStringLiteral("white"))) {
        return {};
    }
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::PropertiesPanel*>(QStringLiteral("propertiesPanel"));
    auto* layers = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    if (!view_ || !panel_ || !layers) {
        return {};
    }
    view_->select_rect(60, 20, 20, 10, QStringLiteral("new"), 0.0);
    const QString path = view_->layer_via_copy(QStringLiteral("0"));
    view_->deselect();
    QCoreApplication::processEvents();
    layers->setView(view_);
    if (path.isEmpty() || !layersTest(*layers).selectRowForTest(path)) {
        return {};
    }
    panel_->setView(view_);
    panel_->refresh();
    QCoreApplication::processEvents();
    return path;
}

// Typing into the Angle box and pressing Enter turns the layer about its own
// centre and leaves one Transform step (#1945).
void PropertiesTransformTest::typedAngleTurnsAnOffCentreLayer()
{
    const QString layer = setupOffCentreLayer(QStringLiteral("TypedAngle"));
    QVERIFY(!layer.isEmpty());
    auto* pixel = panel_->pixelLayerForTest();
    QVERIFY(pixel && pixel->angleFieldForTest()->isEnabled());
    const auto before = pictura::transform_api::contentRect(*view_, layer);
    QVERIFY(before.valid);
    QCOMPARE(before.left, 60);
    QCOMPARE(before.top, 20);
    const int history = view_->history_count();

    auto* edit = pixel->findChild<QLineEdit*>(QStringLiteral("propertiesTransformAngleEdit"));
    QVERIFY(edit);
    edit->setFocus();
    edit->selectAll();
    QTest::keyClicks(edit, QStringLiteral("90"));
    QTest::keyClick(edit, Qt::Key_Return);
    QCoreApplication::processEvents();

    const auto after = pictura::transform_api::contentRect(*view_, layer);
    QVERIFY(after.valid);
    QCOMPARE(after.width(), 10);
    QCOMPARE(after.height(), 20);
    QCOMPARE(after.left + after.right, 140);
    QCOMPARE(after.top + after.bottom, 50);
    QCOMPARE(view_->history_count(), history + 1);
    QCOMPARE(view_->history_label(view_->history_index()), QStringLiteral("Transform"));
}

// The circular angle picker rotates through the same session as the Angle
// field: the hand shows where the layer's top points, release commits once.
void PropertiesTransformTest::dialTurnsTheLayerAndCommitsOnce()
{
    const QString layer = setupOffCentreLayer(QStringLiteral("DialAngle"));
    QVERIFY(!layer.isEmpty());
    auto* pixel = panel_->pixelLayerForTest();
    QVERIFY(pixel);
    auto* dial = pixel->angleDialForTest();
    QVERIFY(dial);
    QCOMPARE(dial->angle(), 90.0);
    const int history = view_->history_count();
    emit dial->angleChanged(0.0);
    QCOMPARE(pixel->angleFieldForTest()->value(), 90.0);
    emit dial->released();
    const auto rect = pictura::transform_api::contentRect(*view_, layer);
    QVERIFY(rect.valid);
    QCOMPARE(rect.width(), 10);
    QCOMPARE(rect.height(), 20);
    QCOMPARE(rect.left + rect.right, 140);
    QCOMPARE(rect.top + rect.bottom, 50);
    QCOMPARE(view_->history_count(), history + 1);
}

// Two rotations leave the stored buffer padded with transparency; W/H read the
// visible pixels, and a typed width scales those pixels to that width.
void PropertiesTransformTest::sizeAfterRotationsReadsVisiblePixels()
{
    const QString layer = setupOffCentreLayer(QStringLiteral("RotatedSize"));
    QVERIFY(!layer.isEmpty());
    auto* pixel = panel_->pixelLayerForTest();
    QVERIFY(pixel);
    const auto type = [pixel](const char* field, const char* text) {
        auto* edit = pixel->findChild<QLineEdit*>(QString::fromLatin1(field));
        QVERIFY(edit);
        edit->setFocus();
        edit->selectAll();
        QTest::keyClicks(edit, QString::fromLatin1(text));
        QTest::keyClick(edit, Qt::Key_Return);
        QCoreApplication::processEvents();
    };
    type("propertiesTransformAngleEdit", "30");
    type("propertiesTransformAngleEdit", "45");
    const auto stored = pictura::transform_api::layerRect(*view_, layer);
    const auto visible = pictura::transform_api::contentRect(*view_, layer);
    QVERIFY(stored.valid && visible.valid);
    QVERIFY2(stored.width() > visible.width() + 2, "fixture leaves transparent padding");
    QCOMPARE(pixel->widthFieldForTest()->value(), double(visible.width()));
    QCOMPARE(pixel->xFieldForTest()->value(), double(visible.left));

    pixel->lockForTest()->setChecked(false);
    type("propertiesTransformWidthEdit", "40");
    const auto scaled = pictura::transform_api::contentRect(*view_, layer);
    QVERIFY(scaled.valid);
    QVERIFY2(qAbs(scaled.width() - 40) <= 1, qPrintable(scaled.toString()));
    QCOMPARE(scaled.height(), visible.height());
}

// A committed rotation is baked into the pixels; the field and the dial still
// show the layer's angle, a typed angle is absolute, and undo restores the
// earlier reading (#1945).
void PropertiesTransformTest::angleShowsTheLayersRotation()
{
    const QString layer = setupOffCentreLayer(QStringLiteral("AngleReadout"));
    QVERIFY(!layer.isEmpty());
    auto* pixel = panel_->pixelLayerForTest();
    QVERIFY(pixel);
    auto* edit = pixel->findChild<QLineEdit*>(QStringLiteral("propertiesTransformAngleEdit"));
    QVERIFY(edit);
    const auto type = [edit](const char* text) {
        edit->setFocus();
        edit->selectAll();
        QTest::keyClicks(edit, QString::fromLatin1(text));
        QTest::keyClick(edit, Qt::Key_Return);
        QCoreApplication::processEvents();
    };

    type("30");
    QCOMPARE(pixel->angleFieldForTest()->value(), 30.0);
    QCOMPARE(pixel->angleDialForTest()->angle(), 60.0);

    type("45");
    QCOMPARE(pixel->angleFieldForTest()->value(), 45.0);
    QCOMPARE(pixel->angleDialForTest()->angle(), 45.0);
    // 45 in all, not 30 + 45: a 20x10 box at 45 degrees spans about 21x21.
    const auto turned = pictura::transform_api::contentRect(*view_, layer);
    QVERIFY2(qAbs(turned.width() - 21) <= 2 && qAbs(turned.height() - 21) <= 2,
             qPrintable(turned.toString()));

    QVERIFY(view_->undo());
    panel_->refresh();
    QCOMPARE(pixel->angleFieldForTest()->value(), 30.0);
    QVERIFY(view_->undo());
    panel_->refresh();
    QCOMPARE(pixel->angleFieldForTest()->value(), 0.0);
    QCOMPARE(pixel->angleDialForTest()->angle(), 90.0);
}

// A half turn keeps the box's size, so undoing it must still read 0: the
// reading belongs to the history step that made it (#1945 review).
void PropertiesTransformTest::undoneHalfTurnReadsZero()
{
    const QString layer = setupOffCentreLayer(QStringLiteral("HalfTurn"));
    QVERIFY(!layer.isEmpty());
    auto* pixel = panel_->pixelLayerForTest();
    QVERIFY(pixel);
    auto* edit = pixel->findChild<QLineEdit*>(QStringLiteral("propertiesTransformAngleEdit"));
    QVERIFY(edit);
    edit->setFocus();
    edit->selectAll();
    QTest::keyClicks(edit, QStringLiteral("180"));
    QTest::keyClick(edit, Qt::Key_Return);
    QCoreApplication::processEvents();
    QCOMPARE(pixel->angleFieldForTest()->value(), 180.0);
    QVERIFY(view_->undo());
    panel_->refresh();
    QCOMPARE(pixel->angleFieldForTest()->value(), 0.0);
    QVERIFY(view_->redo());
    panel_->refresh();
    QCOMPARE(pixel->angleFieldForTest()->value(), 180.0);
}

// X shows the box the session moves; a typed X moves a masked layer, whose
// session keeps the full buffer, by its difference from that box (#1945 review).
void PropertiesTransformTest::typedXMovesAMaskedLayerByTheShownBox()
{
    const QString layer = setupOffCentreLayer(QStringLiteral("MaskedX"));
    QVERIFY(!layer.isEmpty());
    QVERIFY(layer_mask_add(*view_, QStringLiteral("reveal-all")));
    panel_->refresh();
    QCoreApplication::processEvents();
    auto* pixel = panel_->pixelLayerForTest();
    QVERIFY(pixel && pixel->xFieldForTest()->isEnabled());
    const double shownX = pixel->xFieldForTest()->value();
    const auto before = pictura::transform_api::contentRect(*view_, layer);
    QVERIFY(before.valid);

    auto* edit = pixel->findChild<QLineEdit*>(QStringLiteral("propertiesTransformXEdit"));
    QVERIFY(edit);
    edit->setFocus();
    edit->selectAll();
    QTest::keyClicks(edit, QString::number(int(shownX) + 7));
    QTest::keyClick(edit, Qt::Key_Return);
    QCoreApplication::processEvents();

    const auto after = pictura::transform_api::contentRect(*view_, layer);
    QVERIFY(after.valid);
    QCOMPARE(after.left, before.left + 7);
    QCOMPARE(after.top, before.top);
    QCOMPARE(pixel->xFieldForTest()->value(), shownX + 7);
}

PICTURA_QT_TEST_MAIN(PropertiesTransformTest)
#include "tst_properties_transform.moc"
