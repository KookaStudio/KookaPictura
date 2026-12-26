// The Layer Style dialog's control bar (#694): the fx menu's list commands,
// the same-type move guard, the icon buttons, and Make Default / Reset to
// Default. The styled layer is a white square lifted off the white
// Background, so an effect is what changes a pixel.

#include <QtTest/QtTest>

#include "frame.h"
#include "image_view.h"
#include "layer_style_dialog.h"
#include "panels/layers_panel.h"
#include "api/layers_bridge.h"

#include <QtCore/QSettings>
#include <QtGui/QAction>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>

#include "qt_test_support.h"

using pictura::LayerStyleDialog;

class LayerStyleBarTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void cleanup();
    void snapPatternOverlay();
    void snapBevelTexture();
    void showAllEffectsTurnsEverythingOn();
    void deleteHiddenEffectsKeepsOnInstances();
    void resetDefaultListDropsOffExtras();
    void listCommandsDisabledWhenNothingApplies();
    void moveButtonsStayInsideTheType();
    void barButtonsAreIconsWithTooltips();
    void makeDefaultThenResetRestores();
    void resetUsesFactoryDefaults();
    void defaultsPersistAcrossDialogs();
    void defaultButtonsOnlyOnEffectPages();
    void fxMenuShowsAmpersandNames();
    void removedSelectionFallsBackToItsType();
    void newEffectsStartAtTheStoredDefault();
    void resetOnAnAbsentEffectChangesNothing();

private:
    void setupSquare();
    QRgb at(int x, int y) const { return QRgb(view_->sample_argb(x, y)) & 0xffffff; }
    double value(const QString& key) const
    {
        return pictura::layer_style_value(*view_, path_, key);
    }
    void set(const QString& key, double v)
    {
        QVERIFY2(pictura::layer_style_set(*view_, path_, key, v), qPrintable(key));
    }
    // The fx menu, freshly populated as when it opens, and one of its entries.
    QAction* fxAction(LayerStyleDialog& dialog, const QString& name) const;
    QPushButton* button(LayerStyleDialog& dialog, const QString& name) const
    {
        return dialog.findChild<QPushButton*>(name);
    }
    void selectRow(LayerStyleDialog& dialog, const QString& key) const
    {
        dialog.effectList()->setCurrentRow(dialog.rowKeys().indexOf(key));
    }

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
    const QString path_ = QStringLiteral("1");
};

void LayerStyleBarTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

void LayerStyleBarTest::init()
{
    QSettings().remove(QStringLiteral("layerStyle/defaults"));
    setupSquare();
}

void LayerStyleBarTest::cleanup()
{
    while (window_ && window_->activeDocumentIndex() >= 0) {
        window_->closeDocument(window_->activeDocumentIndex(), false);
    }
    view_ = nullptr;
}

void LayerStyleBarTest::setupSquare()
{
    QVERIFY(window_->newDocument(QStringLiteral("Bar"), 40, 40, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    view_ = window_->activeView();
    auto* panel = window_->findChild<pictura::LayersPanel*>(QStringLiteral("layersPanel"));
    QVERIFY(view_ && panel);
    view_->select_rect(10, 10, 10, 10, QStringLiteral("new"), 0.0);
    QVERIFY(!view_->layer_via_copy(QStringLiteral("0")).isEmpty());
    view_->deselect();
    QCoreApplication::processEvents();
    panel->selectPaths({path_}, path_);
}

QAction* LayerStyleBarTest::fxAction(LayerStyleDialog& dialog, const QString& name) const
{
    auto* fx = dialog.findChild<QToolButton*>(QStringLiteral("layerStyleEffects"));
    if (!fx || !fx->menu() || !QMetaObject::invokeMethod(fx->menu(), "aboutToShow")) {
        return nullptr;
    }
    return fx->menu()->findChild<QAction*>(name);
}

void LayerStyleBarTest::snapPatternOverlay()
{
    set(QStringLiteral("patternOverlay.on"), 1.0);
    set(QStringLiteral("patternOverlay.link"), 0.0);
    set(QStringLiteral("patternOverlay.scale"), 80.0);
    set(QStringLiteral("patternOverlay.phaseX"), -2.0);
    set(QStringLiteral("patternOverlay.phaseY"), 1.0);
    pictura::layer_style_commit(*view_, QStringLiteral("Setup"));
    const auto history = view_->history_index();
    LayerStyleDialog dialog(view_, path_, QStringLiteral("patternOverlay"));
    auto* snap = button(dialog, QStringLiteral("patternOverlay.snapToOrigin"));
    auto* canvas = window_->findChild<pictura::ImageView*>();
    QVERIFY(snap && canvas);
    dialog.show();
    const QPoint start = canvas->rect().center();
    canvas->setZoom(2.0, start);
    const QPoint end = start + QPoint(12, -8);
    QTest::mousePress(canvas, Qt::LeftButton, {}, start);
    QTest::mouseMove(canvas, end);
    QTest::mouseRelease(canvas, Qt::LeftButton, {}, end);
    QCOMPARE(value(QStringLiteral("patternOverlay.phaseX")), 4.0);
    QCOMPARE(value(QStringLiteral("patternOverlay.phaseY")), -3.0);
    snap->click();
    QCOMPARE(value(QStringLiteral("patternOverlay.phaseX")), 0.0);
    QCOMPARE(value(QStringLiteral("patternOverlay.phaseY")), 0.0);
    QCOMPARE(value(QStringLiteral("patternOverlay.link")), 0.0);
    QCOMPARE(value(QStringLiteral("patternOverlay.scale")), 80.0);
    dialog.accept();
    QCOMPARE(view_->history_index(), history + 1);
    QVERIFY(view_->undo());
    QCOMPARE(value(QStringLiteral("patternOverlay.phaseX")), -2.0);
    QCOMPARE(value(QStringLiteral("patternOverlay.phaseY")), 1.0);
}

void LayerStyleBarTest::snapBevelTexture()
{
    set(QStringLiteral("bevel.on"), 1.0);
    set(QStringLiteral("bevel.textureDepth"), 60.0);
    set(QStringLiteral("bevel.phaseX"), 4.0);
    set(QStringLiteral("bevel.phaseY"), -3.0);
    LayerStyleDialog dialog(view_, path_, QString());
    selectRow(dialog, QStringLiteral("@texture"));
    auto* snap = button(dialog, QStringLiteral("bevel.snapToOrigin"));
    auto* enabled = dialog.findChild<QCheckBox*>(QStringLiteral("bevel.textureOn"));
    QVERIFY(snap && enabled && !snap->isEnabled());
    enabled->setChecked(true);
    QVERIFY(snap->isEnabled());
    auto* canvas = window_->findChild<pictura::ImageView*>();
    QVERIFY(canvas);
    dialog.show();
    const QPoint start = canvas->rect().center();
    canvas->setZoom(2.0, start);
    canvas->setRotation(90.0);
    QTest::mousePress(canvas, Qt::LeftButton, {}, start);
    QTest::mouseMove(canvas, start + QPoint(8, 12));
    QCOMPARE(value(QStringLiteral("bevel.phaseX")), 10.0);
    QCOMPARE(value(QStringLiteral("bevel.phaseY")), -7.0);
    QTest::mouseRelease(canvas, Qt::LeftButton, {}, start + QPoint(10, 14));
    QCOMPARE(value(QStringLiteral("bevel.phaseX")), 11.0);
    QCOMPARE(value(QStringLiteral("bevel.phaseY")), -8.0);
    snap->click();
    QCOMPARE(value(QStringLiteral("bevel.phaseX")), 0.0);
    QCOMPARE(value(QStringLiteral("bevel.phaseY")), 0.0);
    QCOMPARE(value(QStringLiteral("bevel.textureLink")), 1.0);
    QCOMPARE(value(QStringLiteral("bevel.textureDepth")), 60.0);
    dialog.reject();
    QCOMPARE(value(QStringLiteral("bevel.phaseX")), 4.0);
    QCOMPARE(value(QStringLiteral("bevel.phaseY")), -3.0);
    QCOMPARE(value(QStringLiteral("bevel.textureOn")), 0.0);
}

void LayerStyleBarTest::showAllEffectsTurnsEverythingOn()
{
    for (const auto* key : {"colorOverlay.on", "dropShadow.on"}) {
        set(QLatin1String(key), 1.0);
        set(QLatin1String(key), 0.0);
    }
    set(QStringLiteral("fx.visible"), 0.0);
    LayerStyleDialog dialog(view_, path_, QString());
    auto* showAll = fxAction(dialog, QStringLiteral("layerStyleShowAll"));
    QVERIFY(showAll && showAll->isEnabled());
    showAll->trigger();
    QCOMPARE(value(QStringLiteral("fx.visible")), 1.0);
    QCOMPARE(value(QStringLiteral("colorOverlay.on")), 1.0);
    QCOMPARE(value(QStringLiteral("dropShadow.on")), 1.0);
    QCOMPARE(value(QStringLiteral("satin.exists")), 0.0);
    QCOMPARE(at(15, 15), QRgb(0xff0000));
    const int row = dialog.rowKeys().indexOf(QStringLiteral("dropShadow"));
    QCOMPARE(dialog.effectList()->item(row)->checkState(), Qt::Checked);
    dialog.reject();
    QCOMPARE(value(QStringLiteral("colorOverlay.on")), 0.0);
    QCOMPARE(at(15, 15), QRgb(0xffffff));
}

void LayerStyleBarTest::deleteHiddenEffectsKeepsOnInstances()
{
    const int states = view_->history_count();
    LayerStyleDialog dialog(view_, path_, QStringLiteral("colorOverlay"));
    button(dialog, QStringLiteral("layerStyleAddEffect"))->click();
    set(QStringLiteral("colorOverlay#1.color"), 0x0000ff);
    set(QStringLiteral("colorOverlay.on"), 0.0);
    set(QStringLiteral("dropShadow.on"), 1.0);
    set(QStringLiteral("dropShadow.on"), 0.0);
    auto* deleteHidden = fxAction(dialog, QStringLiteral("layerStyleDeleteHidden"));
    QVERIFY(deleteHidden && deleteHidden->isEnabled());
    deleteHidden->trigger();
    QCOMPARE(pictura::layer_style_instance_count(*view_, path_, QStringLiteral("colorOverlay")), 1);
    QCOMPARE(value(QStringLiteral("colorOverlay.color")), double(0x0000ff));
    QCOMPARE(value(QStringLiteral("dropShadow.exists")), 0.0);
    QVERIFY(!dialog.rowKeys().contains(QStringLiteral("colorOverlay#1")));
    QCOMPARE(at(15, 15), QRgb(0x0000ff));
    QVERIFY(!fxAction(dialog, QStringLiteral("layerStyleDeleteHidden"))->isEnabled());
    dialog.accept();
    QCOMPARE(view_->history_count(), states + 1);
}

void LayerStyleBarTest::resetDefaultListDropsOffExtras()
{
    LayerStyleDialog dialog(view_, path_, QStringLiteral("stroke"));
    auto* add = button(dialog, QStringLiteral("layerStyleAddEffect"));
    add->click();
    add->click();
    QCOMPARE(pictura::layer_style_instance_count(*view_, path_, QStringLiteral("stroke")), 3);
    set(QStringLiteral("stroke#1.on"), 0.0);
    set(QStringLiteral("stroke#2.size"), 9.0);
    auto* resetList = fxAction(dialog, QStringLiteral("layerStyleResetList"));
    QVERIFY(resetList && resetList->isEnabled());
    resetList->trigger();
    QCOMPARE(pictura::layer_style_instance_count(*view_, path_, QStringLiteral("stroke")), 2);
    QCOMPARE(value(QStringLiteral("stroke#1.size")), 9.0);
    QCOMPARE(value(QStringLiteral("stroke#1.on")), 1.0);
    QVERIFY(!fxAction(dialog, QStringLiteral("layerStyleResetList"))->isEnabled());
    dialog.reject();
}

void LayerStyleBarTest::listCommandsDisabledWhenNothingApplies()
{
    LayerStyleDialog dialog(view_, path_, QStringLiteral("colorOverlay"));
    for (const auto* name : {"layerStyleShowAll", "layerStyleDeleteHidden", "layerStyleResetList"}) {
        auto* action = fxAction(dialog, QLatin1String(name));
        QVERIFY2(action, name);
        QVERIFY2(!action->isEnabled(), name);
    }
    dialog.reject();
}

void LayerStyleBarTest::moveButtonsStayInsideTheType()
{
    LayerStyleDialog dialog(view_, path_, QStringLiteral("colorOverlay"));
    auto* up = button(dialog, QStringLiteral("layerStyleMoveUp"));
    auto* down = button(dialog, QStringLiteral("layerStyleMoveDown"));
    QVERIFY(up && down);
    button(dialog, QStringLiteral("layerStyleAddEffect"))->click();
    QCOMPARE(dialog.rowKeys().at(dialog.currentPage()), QStringLiteral("colorOverlay#1"));
    QVERIFY(up->isEnabled());
    QVERIFY(!down->isEnabled());
    selectRow(dialog, QStringLiteral("colorOverlay"));
    QVERIFY(!up->isEnabled());
    QVERIFY(down->isEnabled());
    selectRow(dialog, QStringLiteral("satin"));
    QVERIFY(!up->isEnabled());
    QVERIFY(!down->isEnabled());
    selectRow(dialog, QStringLiteral("colorOverlay#1"));
    up->click();
    QCOMPARE(dialog.rowKeys().at(dialog.currentPage()), QStringLiteral("colorOverlay"));
    QVERIFY(!up->isEnabled());
    dialog.reject();
}

void LayerStyleBarTest::barButtonsAreIconsWithTooltips()
{
    LayerStyleDialog dialog(view_, path_, QString());
    for (const auto* name : {"layerStyleEffects", "layerStyleAddEffect", "layerStyleMoveUp",
                             "layerStyleMoveDown", "layerStyleRemoveEffect"}) {
        auto* b = dialog.findChild<QAbstractButton*>(QLatin1String(name));
        QVERIFY2(b, name);
        QVERIFY2(!b->icon().isNull(), name);
        QVERIFY2(!b->toolTip().isEmpty(), name);
        QVERIFY2(b->text().isEmpty(), name);
    }
    dialog.reject();
}

void LayerStyleBarTest::makeDefaultThenResetRestores()
{
    LayerStyleDialog dialog(view_, path_, QStringLiteral("dropShadow"));
    set(QStringLiteral("dropShadow.size"), 40.0);
    button(dialog, QStringLiteral("layerStyleMakeDefault"))->click();
    set(QStringLiteral("dropShadow.size"), 2.0);
    button(dialog, QStringLiteral("layerStyleResetDefault"))->click();
    QCOMPARE(value(QStringLiteral("dropShadow.size")), 40.0);
    auto* spin = dialog.findChild<QSpinBox*>(QStringLiteral("dropShadow.size"));
    QVERIFY(spin);
    QCOMPARE(spin->value(), 40);
    QCOMPARE(dialog.rowKeys().at(dialog.currentPage()), QStringLiteral("dropShadow"));
    dialog.reject();
}

void LayerStyleBarTest::resetUsesFactoryDefaults()
{
    LayerStyleDialog dialog(view_, path_, QStringLiteral("colorOverlay"));
    set(QStringLiteral("colorOverlay.opacity"), 30.0);
    set(QStringLiteral("colorOverlay.color"), 0x00ff00);
    button(dialog, QStringLiteral("layerStyleResetDefault"))->click();
    QCOMPARE(value(QStringLiteral("colorOverlay.opacity")), 100.0);
    QCOMPARE(value(QStringLiteral("colorOverlay.color")), double(0xff0000));
    QCOMPARE(at(15, 15), QRgb(0xff0000));
    dialog.reject();
}

void LayerStyleBarTest::defaultsPersistAcrossDialogs()
{
    {
        LayerStyleDialog dialog(view_, path_, QStringLiteral("innerShadow"));
        set(QStringLiteral("innerShadow.distance"), 17.0);
        button(dialog, QStringLiteral("layerStyleMakeDefault"))->click();
        dialog.accept();
    }
    QCOMPARE(QSettings().value(QStringLiteral("layerStyle/defaults/innerShadow/distance")).toDouble(),
             17.0);
    LayerStyleDialog dialog(view_, path_, QStringLiteral("innerShadow"));
    set(QStringLiteral("innerShadow.distance"), 3.0);
    button(dialog, QStringLiteral("layerStyleResetDefault"))->click();
    QCOMPARE(value(QStringLiteral("innerShadow.distance")), 17.0);
    dialog.reject();
}

void LayerStyleBarTest::defaultButtonsOnlyOnEffectPages()
{
    LayerStyleDialog dialog(view_, path_, QString());
    auto* make = button(dialog, QStringLiteral("layerStyleMakeDefault"));
    auto* reset = button(dialog, QStringLiteral("layerStyleResetDefault"));
    QVERIFY(make && reset);
    for (const auto* key : {"", "@styles", "@contour"}) {
        selectRow(dialog, QLatin1String(key));
        QVERIFY2(make->isHidden() && reset->isHidden(), key);
    }
    selectRow(dialog, QStringLiteral("dropShadow"));
    QVERIFY(!make->isHidden() && !reset->isHidden());
    dialog.reject();
}

void LayerStyleBarTest::fxMenuShowsAmpersandNames()
{
    LayerStyleDialog dialog(view_, path_, QString());
    QVERIFY(fxAction(dialog, QStringLiteral("layerStyleShowAll")));
    auto* fx = dialog.findChild<QToolButton*>(QStringLiteral("layerStyleEffects"));
    bool found = false;
    for (auto* action : fx->menu()->actions()) {
        found |= action->iconText() == QStringLiteral("Bevel & Emboss");
    }
    QVERIFY(found);
    dialog.reject();
}

void LayerStyleBarTest::removedSelectionFallsBackToItsType()
{
    LayerStyleDialog dialog(view_, path_, QStringLiteral("stroke"));
    auto* add = button(dialog, QStringLiteral("layerStyleAddEffect"));
    add->click();
    add->click();
    QCOMPARE(dialog.rowKeys().at(dialog.currentPage()), QStringLiteral("stroke#2"));
    set(QStringLiteral("stroke#2.on"), 0.0);
    fxAction(dialog, QStringLiteral("layerStyleResetList"))->trigger();
    QCOMPARE(dialog.rowKeys().at(dialog.currentPage()), QStringLiteral("stroke"));
    QCOMPARE(dialog.effectList()->currentRow(), dialog.currentPage());
    dialog.reject();
}

void LayerStyleBarTest::newEffectsStartAtTheStoredDefault()
{
    QSettings settings;
    settings.setValue(QStringLiteral("layerStyle/defaults/dropShadow/size"), 40.0);
    settings.setValue(QStringLiteral("layerStyle/defaults/colorOverlay/opacity"), 30.0);
    settings.setValue(QStringLiteral("layerStyle/defaults/stroke/size"), 9.0);
    {
        // The menu entry's path: the dialog opens on the effect and switches it on.
        LayerStyleDialog dialog(view_, path_, QStringLiteral("dropShadow"));
        QCOMPARE(value(QStringLiteral("dropShadow.on")), 1.0);
        QCOMPARE(value(QStringLiteral("dropShadow.size")), 40.0);
        QCoreApplication::processEvents();
        auto* spin = dialog.findChild<QSpinBox*>(QStringLiteral("dropShadow.size"));
        QVERIFY(spin);
        QCOMPARE(spin->value(), 40);
        dialog.reject();
    }
    LayerStyleDialog dialog(view_, path_, QString());
    const int overlay = dialog.rowKeys().indexOf(QStringLiteral("colorOverlay"));
    dialog.effectList()->item(overlay)->setCheckState(Qt::Checked);
    QCOMPARE(value(QStringLiteral("colorOverlay.opacity")), 30.0);
    QCOMPARE(value(QStringLiteral("colorOverlay.color")), double(0xff0000));
    // Switching an existing effect off and on keeps its own values.
    set(QStringLiteral("colorOverlay.opacity"), 60.0);
    QCoreApplication::processEvents();
    const int again = dialog.rowKeys().indexOf(QStringLiteral("colorOverlay"));
    dialog.effectList()->item(again)->setCheckState(Qt::Unchecked);
    dialog.effectList()->item(again)->setCheckState(Qt::Checked);
    QCOMPARE(value(QStringLiteral("colorOverlay.opacity")), 60.0);
    selectRow(dialog, QStringLiteral("stroke"));
    auto* add = button(dialog, QStringLiteral("layerStyleAddEffect"));
    add->click();
    QCOMPARE(pictura::layer_style_instance_count(*view_, path_, QStringLiteral("stroke")), 1);
    QCOMPARE(value(QStringLiteral("stroke.size")), 9.0);
    QCOMPARE(value(QStringLiteral("stroke.on")), 1.0);
    set(QStringLiteral("stroke.size"), 2.0);
    add->click();
    QCOMPARE(value(QStringLiteral("stroke#1.size")), 2.0);
    dialog.reject();
}

void LayerStyleBarTest::resetOnAnAbsentEffectChangesNothing()
{
    QSettings().setValue(QStringLiteral("layerStyle/defaults/dropShadow/size"), 40.0);
    LayerStyleDialog dialog(view_, path_, QString());
    selectRow(dialog, QStringLiteral("dropShadow"));
    auto* reset = button(dialog, QStringLiteral("layerStyleResetDefault"));
    QVERIFY(reset && !reset->isHidden());
    reset->click();
    QCOMPARE(value(QStringLiteral("dropShadow.exists")), 0.0);
    QVERIFY(!pictura::layer_style_has(*view_, path_));
    dialog.reject();
}

PICTURA_QT_TEST_MAIN(LayerStyleBarTest)
#include "tst_layer_style_bar.moc"
