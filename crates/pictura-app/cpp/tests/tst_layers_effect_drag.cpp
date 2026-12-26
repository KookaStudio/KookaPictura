// Dragging layer effects between layers (#692): an effect row or the Effects
// bar dropped on another layer's row moves its effects, `Alt` copies them, and
// a drop on the canvas targets the topmost layer with pixels under it.

#include <QtTest/QtTest>

#include "frame.h"
#include "image_view.h"
#include "panels/layers_panel_test_access.h"
#include "panels/layer_drag_mime.h"
#include "api/layers_bridge.h"

#include <QtCore/QCoreApplication>
#include <QtCore/QMimeData>
#include <QtGui/QColor>
#include <QtGui/QDragMoveEvent>
#include <QtGui/QDropEvent>
#include <QtWidgets/QApplication>

#include <memory>

#include "qt_test_support.h"

class LayersEffectDragTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void dragEffectRowMovesEffect();
    void altDragEffectRowCopiesEffect();
    void dragEffectsBarMovesStyle();
    void effectDragRefusesIneligibleRows();
    void effectDragUndoRestoresBoth();
    void effectDropOnCanvasTargetsTopmostPixels();
    void effectDropOnCanvasMissChangesNothing();
    void effectRowsHighlightOnHover();
    void mouseDragEffectsRowShowsBanner();
    void mouseDragEffectRowShowsBanner();
    void altSwapsTheBannerText();
    void dragCursorStaysHardwareSized();
    void dropOutlineFramesTheOwningLayer();
    void copyThatChangesNothingIsRefused();
    void copyingAnEffectAgainNumbersTheInstances();

private:
    // A white Background "0", layer A "1" and layer B "2" stacked over the
    // same 10x10 square at (10, 10); A carries a Drop Shadow and a Stroke.
    void setupLayers();
    void setEffect(const QString& path, const QString& key, double value);
    bool has(const QString& path, const QString& effect) const;
    double value(const QString& path, const QString& key) const;
    // Drag `dragged` onto document point (x, y) of the canvas.
    bool dropOnCanvas(const QString& dragged, int x, int y, bool alt);

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    pictura::LayersPanel* panel_ = nullptr;
};

void LayersEffectDragTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void LayersEffectDragTest::cleanup()
{
    while (window_ && window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    view_ = nullptr;
    panel_ = nullptr;
}

void LayersEffectDragTest::setupLayers()
{
    QVERIFY(window_->newDocument(QStringLiteral("EffectDrag"), 40, 40, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    view_ = window_->activeView();
    panel_ = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view_ && panel_);
    view_->select_rect(10, 10, 10, 10, QStringLiteral("new"), 0.0);
    QCOMPARE(view_->layer_via_copy(QStringLiteral("0")), QStringLiteral("1"));
    view_->select_rect(10, 10, 10, 10, QStringLiteral("new"), 0.0);
    QCOMPARE(view_->layer_via_copy(QStringLiteral("1")), QStringLiteral("2"));
    view_->deselect();
    // A new document starts with an ordinary "Layer 0"; make it the Background.
    QVERIFY(view_->background_from_layer(QStringLiteral("0")));
    setEffect(QStringLiteral("1"), QStringLiteral("dropShadow.on"), 1.0);
    setEffect(QStringLiteral("1"), QStringLiteral("dropShadow.distance"), 7.0);
    setEffect(QStringLiteral("1"), QStringLiteral("stroke.on"), 1.0);
    pictura::layer_style_commit(*view_, QStringLiteral("Layer Style"));
    panel_->refresh();
    QCoreApplication::processEvents();
    QVERIFY(layersTest(*panel_).rowExistsForTest(QStringLiteral("1/@fx/dropShadow")));
}

void LayersEffectDragTest::setEffect(const QString& path, const QString& key, double value)
{
    QVERIFY(pictura::layer_style_set(*view_, path, key, value));
}

bool LayersEffectDragTest::has(const QString& path, const QString& effect) const
{
    return pictura::layer_style_value(*view_, path, effect + QStringLiteral(".exists")) == 1.0;
}

double LayersEffectDragTest::value(const QString& path, const QString& key) const
{
    return pictura::layer_style_value(*view_, path, key);
}

bool LayersEffectDragTest::dropOnCanvas(const QString& dragged, int x, int y, bool alt)
{
    pictura::ImageView* canvas = window_->imageView();
    if (!canvas) {
        return false;
    }
    const QPointF pos = canvas->imageToWidget(QPointF(x + 0.5, y + 0.5));
    const Qt::KeyboardModifiers modifiers = alt ? Qt::AltModifier : Qt::NoModifier;
    const Qt::DropActions actions = Qt::MoveAction | Qt::CopyAction;
    std::unique_ptr<QMimeData> mime(pictura::makeEffectDragMime(view_, dragged));
    QDragEnterEvent enter(pos.toPoint(), actions, mime.get(), Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(canvas, &enter);
    QDragMoveEvent move(pos.toPoint(), actions, mime.get(), Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(canvas, &move);
    QDropEvent drop(pos, actions, mime.get(), Qt::LeftButton, modifiers);
    QCoreApplication::sendEvent(canvas, &drop);
    QCoreApplication::processEvents();
    return enter.isAccepted() && move.isAccepted() && drop.isAccepted();
}

void LayersEffectDragTest::dragEffectRowMovesEffect()
{
    setupLayers();
    const int states = view_->history_count();
    QVERIFY(layersTest(*panel_).dropEffectForTest(QStringLiteral("1/@fx/dropShadow"), QStringLiteral("2"),
                                      false));
    QCoreApplication::processEvents();
    QVERIFY(has(QStringLiteral("2"), QStringLiteral("dropShadow")));
    QCOMPARE(value(QStringLiteral("2"), QStringLiteral("dropShadow.distance")), 7.0);
    QVERIFY(!has(QStringLiteral("2"), QStringLiteral("stroke")));
    QVERIFY(!has(QStringLiteral("1"), QStringLiteral("dropShadow")));
    QVERIFY(has(QStringLiteral("1"), QStringLiteral("stroke")));
    QCOMPARE(view_->history_count(), states + 1);
    QVERIFY(layersTest(*panel_).rowExistsForTest(QStringLiteral("2/@fx/dropShadow")));
    QVERIFY(!layersTest(*panel_).rowExistsForTest(QStringLiteral("1/@fx/dropShadow")));
}

void LayersEffectDragTest::altDragEffectRowCopiesEffect()
{
    setupLayers();
    QVERIFY(layersTest(*panel_).dropEffectForTest(QStringLiteral("1/@fx/dropShadow"), QStringLiteral("2"),
                                      true));
    QCoreApplication::processEvents();
    QVERIFY(has(QStringLiteral("2"), QStringLiteral("dropShadow")));
    QVERIFY(has(QStringLiteral("1"), QStringLiteral("dropShadow")));
    QVERIFY(has(QStringLiteral("1"), QStringLiteral("stroke")));
}

void LayersEffectDragTest::dragEffectsBarMovesStyle()
{
    setupLayers();
    setEffect(QStringLiteral("2"), QStringLiteral("outerGlow.on"), 1.0);
    setEffect(QStringLiteral("2"), QStringLiteral("blending.fillOpacity"), 50.0);
    pictura::layer_style_commit(*view_, QStringLiteral("Layer Style"));
    panel_->refresh();
    QCoreApplication::processEvents();
    QVERIFY(layersTest(*panel_).dropEffectForTest(QStringLiteral("1/@fx"), QStringLiteral("2"), false));
    QCoreApplication::processEvents();
    QVERIFY(has(QStringLiteral("2"), QStringLiteral("dropShadow")));
    QVERIFY(has(QStringLiteral("2"), QStringLiteral("stroke")));
    QVERIFY(!has(QStringLiteral("2"), QStringLiteral("outerGlow")));
    QCOMPARE(value(QStringLiteral("2"), QStringLiteral("blending.fillOpacity")), 50.0);
    QVERIFY(!pictura::layer_style_has(*view_, QStringLiteral("1")));
    QVERIFY(!layersTest(*panel_).rowExistsForTest(QStringLiteral("1/@fx")));
}

void LayersEffectDragTest::effectDragRefusesIneligibleRows()
{
    setupLayers();
    QVERIFY(view_->set_layer_lock(2, QStringLiteral("all"), true));
    panel_->refresh();
    QCoreApplication::processEvents();
    const int states = view_->history_count();
    for (const QString& hover :
         {QStringLiteral("0"), QStringLiteral("2"), QStringLiteral("1"),
          QStringLiteral("1/@fx/stroke")}) {
        QVERIFY2(!layersTest(*panel_).dropEffectForTest(QStringLiteral("1/@fx/dropShadow"), hover, false),
                 qPrintable(hover));
        QVERIFY2(!layersTest(*panel_).dropEffectForTest(QStringLiteral("1/@fx"), hover, true),
                 qPrintable(hover));
    }
    QCOMPARE(view_->history_count(), states);
    QVERIFY(has(QStringLiteral("1"), QStringLiteral("dropShadow")));
    QVERIFY(!pictura::layer_style_has(*view_, QStringLiteral("2")));
}

void LayersEffectDragTest::effectDragUndoRestoresBoth()
{
    setupLayers();
    QVERIFY(layersTest(*panel_).dropEffectForTest(QStringLiteral("1/@fx/dropShadow"), QStringLiteral("2"),
                                      false));
    QCoreApplication::processEvents();
    QVERIFY(view_->undo());
    QCoreApplication::processEvents();
    QVERIFY(has(QStringLiteral("1"), QStringLiteral("dropShadow")));
    QCOMPARE(value(QStringLiteral("1"), QStringLiteral("dropShadow.distance")), 7.0);
    QVERIFY(!pictura::layer_style_has(*view_, QStringLiteral("2")));
}

void LayersEffectDragTest::effectDropOnCanvasTargetsTopmostPixels()
{
    setupLayers();
    const int states = view_->history_count();
    QVERIFY(dropOnCanvas(QStringLiteral("1/@fx/dropShadow"), 15, 15, false));
    QVERIFY(has(QStringLiteral("2"), QStringLiteral("dropShadow")));
    QVERIFY(!has(QStringLiteral("1"), QStringLiteral("dropShadow")));
    QCOMPARE(view_->history_count(), states + 1);
}

void LayersEffectDragTest::effectDropOnCanvasMissChangesNothing()
{
    setupLayers();
    QVERIFY(layersTest(*panel_).dropEffectForTest(QStringLiteral("1/@fx"), QStringLiteral("2"), true));
    QCoreApplication::processEvents();
    const int states = view_->history_count();
    QVERIFY2(!dropOnCanvas(QStringLiteral("1/@fx/stroke"), 2, 2, false),
             "only the Background has pixels there");
    QVERIFY2(!dropOnCanvas(QStringLiteral("2/@fx/stroke"), 15, 15, false),
             "the source is the topmost layer there");
    QCOMPARE(view_->history_count(), states);
    QVERIFY(has(QStringLiteral("1"), QStringLiteral("stroke")));
    QVERIFY(has(QStringLiteral("2"), QStringLiteral("stroke")));
}

void LayersEffectDragTest::effectRowsHighlightOnHover()
{
    setupLayers();
    for (const QString& path : {QStringLiteral("1/@fx"), QStringLiteral("1/@fx/dropShadow")}) {
        const QColor plain = layersTest(*panel_).rowHoverColorForTest(path, false);
        QVERIFY2(plain.isValid(), qPrintable(path));
        QVERIFY2(layersTest(*panel_).rowHoverColorForTest(path, true) != plain, qPrintable(path));
    }
    QCOMPARE(layersTest(*panel_).rowHoverColorForTest(QStringLiteral("2"), true),
             layersTest(*panel_).rowHoverColorForTest(QStringLiteral("2"), false));
}

void LayersEffectDragTest::mouseDragEffectsRowShowsBanner()
{
    setupLayers();
    const int states = view_->history_count();
    bool dropped = false;
    QCOMPARE(layersTest(*panel_).mouseDragEffectForTest(QStringLiteral("1/@fx"), QStringLiteral("2"), false,
                                            &dropped),
             QStringLiteral("Move Effects"));
    QVERIFY(dropped);
    QCoreApplication::processEvents();
    QVERIFY(has(QStringLiteral("2"), QStringLiteral("dropShadow")));
    QVERIFY(has(QStringLiteral("2"), QStringLiteral("stroke")));
    QVERIFY(!pictura::layer_style_has(*view_, QStringLiteral("1")));
    QCOMPARE(view_->history_count(), states + 1);
}

void LayersEffectDragTest::mouseDragEffectRowShowsBanner()
{
    setupLayers();
    bool dropped = false;
    QCOMPARE(layersTest(*panel_).mouseDragEffectForTest(QStringLiteral("1/@fx/dropShadow"),
                                            QStringLiteral("2"), false, &dropped),
             QStringLiteral("Move Drop Shadow"));
    QVERIFY(dropped);
    QCoreApplication::processEvents();
    QVERIFY(has(QStringLiteral("2"), QStringLiteral("dropShadow")));
    QVERIFY(!has(QStringLiteral("1"), QStringLiteral("dropShadow")));
    QVERIFY(has(QStringLiteral("1"), QStringLiteral("stroke")));
}

void LayersEffectDragTest::altSwapsTheBannerText()
{
    setupLayers();
    QSize cursor(0, 0);
    QCOMPARE(layersTest(*panel_).effectDragBannerTextsForTest(QStringLiteral("1/@fx/dropShadow"), &cursor),
             (QStringList{QStringLiteral("Move Drop Shadow"), QStringLiteral("Copy Drop Shadow"),
                          QStringLiteral("Move Drop Shadow")}));
    QCOMPARE(layersTest(*panel_).effectDragBannerTextsForTest(QStringLiteral("1/@fx"), &cursor),
             (QStringList{QStringLiteral("Move Effects"), QStringLiteral("Copy Effects"),
                          QStringLiteral("Move Effects")}));
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        QVERIFY(widget->objectName() != QLatin1String("effectDragBanner"));
    }
}

// Fails when the banner goes back into a drag cursor or the drag pixmap.
void LayersEffectDragTest::dragCursorStaysHardwareSized()
{
    setupLayers();
    QSize image(0, 0);
    QVERIFY(!layersTest(*panel_).effectDragBannerTextsForTest(QStringLiteral("1/@fx/dropShadow"), &image)
                 .isEmpty());
    QVERIFY2(image.width() <= 64 && image.height() <= 64,
             qPrintable(QStringLiteral("%1x%2").arg(image.width()).arg(image.height())));
}

void LayersEffectDragTest::dropOutlineFramesTheOwningLayer()
{
    setupLayers();
    setEffect(QStringLiteral("2"), QStringLiteral("outerGlow.on"), 1.0);
    pictura::layer_style_commit(*view_, QStringLiteral("Layer Style"));
    panel_->refresh();
    QCoreApplication::processEvents();
    const QString dragged = QStringLiteral("1/@fx/dropShadow");
    for (const QString& hover : {QStringLiteral("2"), QStringLiteral("2/@fx"),
                                 QStringLiteral("2/@fx/outerGlow")}) {
        QVERIFY2(layersTest(*panel_).rowExistsForTest(hover), qPrintable(hover));
        QCOMPARE(layersTest(*panel_).effectDropOutlineForTest(dragged, hover, false), QStringLiteral("2"));
    }
    QCOMPARE(layersTest(*panel_).effectDropOutlineForTest(dragged, QStringLiteral("1/@fx"), false), QString());
}

void LayersEffectDragTest::copyThatChangesNothingIsRefused()
{
    setupLayers();
    const QString bar = QStringLiteral("1/@fx");
    QVERIFY(layersTest(*panel_).dropEffectForTest(bar, QStringLiteral("2"), true));
    QCoreApplication::processEvents();
    const int states = view_->history_count();
    QCOMPARE(layersTest(*panel_).effectDropOutlineForTest(bar, QStringLiteral("2"), true), QString());
    QVERIFY(!layersTest(*panel_).dropEffectForTest(bar, QStringLiteral("2"), true));
    QCOMPARE(view_->history_count(), states);
}

void LayersEffectDragTest::copyingAnEffectAgainNumbersTheInstances()
{
    setupLayers();
    const int states = view_->history_count();
    for (int i = 0; i < 3; ++i) {
        QVERIFY(layersTest(*panel_).dropEffectForTest(QStringLiteral("1/@fx/stroke"), QStringLiteral("2"),
                                          true));
        QCoreApplication::processEvents();
    }
    QCOMPARE(view_->history_count(), states + 3);
    QCOMPARE(pictura::layer_style_instance_count(*view_, QStringLiteral("2"),
                                                 QStringLiteral("stroke")),
             3);
    QCOMPARE(layersTest(*panel_).rowNameForTest(QStringLiteral("2/@fx/stroke")), QStringLiteral("Stroke 1"));
    QCOMPARE(layersTest(*panel_).rowNameForTest(QStringLiteral("2/@fx/stroke#1")), QStringLiteral("Stroke 2"));
    QCOMPARE(layersTest(*panel_).rowNameForTest(QStringLiteral("2/@fx/stroke#2")), QStringLiteral("Stroke 3"));
    QVERIFY(has(QStringLiteral("1"), QStringLiteral("stroke")));
}

PICTURA_QT_TEST_MAIN(LayersEffectDragTest)
#include "tst_layers_effect_drag.moc"
