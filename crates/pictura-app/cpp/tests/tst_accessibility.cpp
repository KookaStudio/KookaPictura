#include "accessibility.h"
#include "icons.h"
#include "acr/acr_controls.h"
#include "acr/acr_preview_pane.h"
#include "brush_tip_preview.h"
#include "document_tile_host.h"
#include "document_float_window.h"
#include "blend_if_slider.h"
#include "canvas_size_dialog.h"
#include "panels/curve_widget.h"
#include "gradient_editor_dialog.h"
#include "panels/color_range_bar.h"
#include "panels/navigator_panel.h"
#include "blur_gallery_light_range.h"
#include "color_picker_dialog.h"
#include "gradient_noise_page.h"
#include "panels/angle_dial.h"
#include "panels/color_panel.h"
#include "panels/histogram_view.h"
#include "panels/layer_row_delegate.h"
#include "panels/layers_panel_model.h"
#include "panels/swatches_panel.h"
#include "tab_spinner.h"
#include "api/layers_bridge.h"
#include "api/view_bridge.h"
#include <QtCore/QJsonObject>
#include "frame.h"
#include "toolbox.h"
#include "tools.h"
#include "image_view.h"
#include "preferences_dialog.h"
#include "preferences.h"
#include "qt_test_support.h"
#include "theme.h"
#include "visual_assets.h"

#include <QtCore/QFile>
#include <QtCore/QJsonDocument>
#include <QtCore/QScopeGuard>
#include <QtGui/QAccessible>
#include <QtGui/QPainter>
#include <QtGui/QStandardItemModel>
#include <QtWidgets/QStyleOptionViewItem>
#include <QtSvg/QSvgRenderer>
#include <QtTest/QtTest>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDockWidget>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QToolButton>
#include <cmath>

using namespace pictura;

class AccessibilityTest : public QObject
{
    Q_OBJECT
    pictura::test::ScopedStateHome home_;
private slots:
    void controls();
    void paintedControls();
    void canvas();
    void modes();
    void selectedLayerContrast();
    void lightArtwork();
    void lightIconDetails();
};

void AccessibilityTest::controls()
{
    accessibility::install();
    QDialog dialog;
    dialog.setWindowTitle(QStringLiteral("Settings"));
    auto* layout = new QFormLayout(&dialog);
    auto* field = new QLineEdit;
    field->setPlaceholderText(QStringLiteral("0 to 100"));
    field->setToolTip(QStringLiteral("In pixels"));
    layout->addRow(QStringLiteral("Radius"), field);
    auto* panel = new QDockWidget(QStringLiteral("Tools"));
    layout->addRow(panel);
    auto* tool = new QToolButton;
    tool->setToolTip(QStringLiteral("Brush"));
    tool->setCheckable(true);
    tool->setChecked(true);
    panel->setWidget(tool);
    dialog.show();
    for (QWidget* control : QList<QWidget*>{&dialog, field, panel, tool}) {
        auto* iface = QAccessible::queryAccessibleInterface(control);
        QVERIFY(iface);
        QVERIFY(!iface->text(QAccessible::Name).isEmpty());
    }
    auto* iface = QAccessible::queryAccessibleInterface(tool);
    QCOMPARE(iface->text(QAccessible::Name), QStringLiteral("Brush"));
    QVERIFY(iface->state().checked);
    dialog.setWindowTitle(QStringLiteral("photo.psd *"));
    QCOMPARE(QAccessible::queryAccessibleInterface(&dialog)->text(QAccessible::Name),
             QStringLiteral("photo.psd *"));
    tool->setToolTip(QStringLiteral("Gradient"));
    QCOMPARE(iface->text(QAccessible::Name), QStringLiteral("Gradient"));
    tool->setAccessibleName(QStringLiteral("Preset"));
    tool->setToolTip(QStringLiteral("New gradient"));
    QCOMPARE(iface->text(QAccessible::Name), QStringLiteral("Preset"));
    field->setToolTip(QStringLiteral("In points"));
    QCOMPARE(QAccessible::queryAccessibleInterface(field)->role(), QAccessible::EditableText);
    QCOMPARE(field->accessibleName(), QStringLiteral("Radius"));

    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame->newDocument(QStringLiteral("Controls"), 32, 32, QStringLiteral("rgb"),
                               8, QStringLiteral("white")));
    frame->show();
    QVERIFY(QTest::qWaitForWindowExposed(frame.get()));
    auto* toolbox = frame->findChild<Toolbox*>(QStringLiteral("toolsPanel"));
    QVERIFY(toolbox);
    QVERIFY(!toolbox->slotButtons().isEmpty());
    for (auto* slot : toolbox->slotButtons()) {
        auto* button = QAccessible::queryAccessibleInterface(slot);
        QVERIFY(button);
        QVERIFY2(!button->text(QAccessible::Name).isEmpty(), qPrintable(slot->objectName()));
    }
    int panels = 0;
    for (auto* widget : frame->findChildren<QWidget*>()) {
        const QString type = QString::fromLatin1(widget->metaObject()->className());
        if (!widget->isVisible() || !type.endsWith(QStringLiteral("Panel")))
            continue;
        auto* pane = QAccessible::queryAccessibleInterface(widget);
        QVERIFY(pane);
        QVERIFY2(!pane->text(QAccessible::Name).isEmpty(), qPrintable(type));
        ++panels;
    }
    QVERIFY(panels > 0);
    for (auto id : allToolIds())
        QVERIFY(!QCoreApplication::translate("PicturaTools", toolInfo(id).label).isEmpty());
}

void AccessibilityTest::paintedControls()
{
    accessibility::install();
    CurveWidget curve;
    curve.resetCurve();
    curve.selectFirstPoint();
    QTest::keyClick(&curve, Qt::Key_Up);
    QCOMPARE(qRound(curve.points().first().y() * 255), 1);
    curve.setPoints({{0, 0}, {0.5, 0.5}, {1, 1}});
    curve.setGraphOptions(false, false, true);
    curve.selectFirstPoint();
    QTest::keyClick(&curve, Qt::Key_PageDown);
    QTest::keyClick(&curve, Qt::Key_Right);
    QTest::keyClick(&curve, Qt::Key_Up, Qt::ShiftModifier);
    QCOMPARE(qRound(curve.points().at(1).x() * 255), 127);
    QCOMPARE(qRound(curve.points().at(1).y() * 255), 118);
    CanvasRuler ruler(Qt::Horizontal);
    QSignalSpy preferences(&ruler, &CanvasRuler::preferencesRequested);
    QTest::keyClick(&ruler, Qt::Key_Space);
    QCOMPARE(preferences.count(), 1);
    AnchorSelector anchor;
    QTest::keyClick(&anchor, Qt::Key_Up);
    QCOMPARE(anchor.anchorY(), 0);
    ColorRangeBar range;
    range.setBand({359, 10, 20, 30});
    range.setEditable(true);
    QTest::keyClick(&range, Qt::Key_Right);
    QCOMPARE(range.band().first(), 0);
    QTest::keyClick(&range, Qt::Key_Up);
    QTest::keyClick(&range, Qt::Key_Left);
    QCOMPARE(range.band(), QVector<int>({359, 11, 21, 31}));
    QVERIFY(range.accessibleDescription().contains(QStringLiteral("359")));
    GradientSwatch gradient;
    QSignalSpy opened(&gradient, &GradientSwatch::clicked);
    QTest::keyClick(&gradient, Qt::Key_Space);
    QCOMPARE(opened.count(), 1);
    GradientStopBar stops;
    stops.setStops({{0, Qt::black, 50}, {4096, Qt::white, 50}});
    stops.select(0);
    QTest::keyClick(&stops, Qt::Key_Right);
    QCOMPARE(stops.selected(), 1);
    NavigatorThumbnail thumb;
    QCOMPARE(QAccessible::queryAccessibleInterface(&thumb)->role(), QAccessible::Graphic);
    QImage image(100, 100, QImage::Format_RGB32);
    image.fill(Qt::black);
    thumb.setImage(image);
    thumb.setDocumentSize(image.size());
    thumb.setView(1.0, QPointF(), QSize(50, 50));
    QPointF target;
    thumb.setCenterRequested([&](QPointF center) { target = center; });
    QTest::keyClick(&thumb, Qt::Key_Right);
    QCOMPARE(target, QPointF(26, 25));

    QWidget host;
    host.resize(400, 400);
    DocumentTilePane tile(&host);
    bool active = false;
    tile.onActivated = [&] { active = true; };
    QTest::keyClick(tile.header(), Qt::Key_Space);
    QVERIFY(active);
    DocumentFloatWindow floating(&host);
    bool docked = false;
    floating.onDockRequested = [&] { docked = true; };
    QTest::keyClick(floating.header(), Qt::Key_Return);
    QVERIFY(docked);
    auto* grip = floating.findChild<QWidget*>(QStringLiteral("documentFloatSizeGrip"));
    QVERIFY(grip);
    QCOMPARE(QAccessible::queryAccessibleInterface(grip)->role(), QAccessible::Grip);
    const int width = floating.minimumWidth() + 10;
    floating.resize(width, floating.minimumHeight());
    QTest::keyClick(grip, Qt::Key_Left);
    QCOMPARE(floating.width(), width - 1);
    BrushTipPreview tip(&host);
    tip.move(10, 10);
    QTest::keyClick(&tip, Qt::Key_Down);
    QCOMPARE(tip.pos(), QPoint(10, 11));
    AcrPreviewPane pane(nullptr, QString());
    pane.setPreviewImageForTest(image);
    pane.show();
    QVERIFY(QTest::qWaitForWindowExposed(&pane));
    pane.setActiveTool(AcrTool::ColorSampler);
    QTest::keyClick(&pane, Qt::Key_Right);
    QTest::keyClick(&pane, Qt::Key_Space);
    QCOMPARE(pane.colorSampleCountForTest(), 1);
    pane.setActiveTool(AcrTool::Crop);
    QSignalSpy crop(&pane, &AcrPreviewPane::cropPicked);
    QTest::keyClick(&pane, Qt::Key_Space);
    QTest::keyClick(&pane, Qt::Key_Right);
    QTest::keyClick(&pane, Qt::Key_Down);
    QTest::keyClick(&pane, Qt::Key_Space);
    QCOMPARE(crop.count(), 1);
    QVERIFY(crop.first().at(2).toDouble() > 0);
    QVERIFY(crop.first().at(3).toDouble() > 0);

    AngleDial dial;
    auto* angle = QAccessible::queryAccessibleInterface(&dial);
    QVERIFY(angle && angle->actionInterface());
    angle->actionInterface()->doAction(QAccessibleActionInterface::increaseAction());
    QCOMPARE(dial.angle(), 1.0);
    QTest::keyClick(&dial, Qt::Key_Left);
    QCOMPARE(dial.angle(), 0.0);

    HistogramView histogram;
    histogram.setInteractive(true);
    QSignalSpy level(&histogram, &HistogramView::pointerChanged);
    QTest::keyClick(&histogram, Qt::Key_Home);
    QTest::keyClick(&histogram, Qt::Key_Right);
    QCOMPARE(level.count(), 2);
    QCOMPARE(level.last().first().toInt(), 1);

    SwatchGrid swatches;
    QSignalSpy picked(&swatches, &SwatchGrid::foregroundPicked);
    QTest::keyClick(&swatches, Qt::Key_Home);
    QTest::keyClick(&swatches, Qt::Key_Space);
    QCOMPARE(picked.count(), 1);
    QVERIFY(!swatches.accessibleDescription().isEmpty());
    ColorState state;
    ForegroundBackgroundWidget colors(&state);
    for (QWidget* control : QList<QWidget*>{&colors, &swatches, &thumb, &histogram})
        QCOMPARE(control->focusPolicy(), Qt::TabFocus);
    QTest::keyClick(&colors, Qt::Key_Right);
    QVERIFY(!state.foregroundActive());

    ColorCompare compare;
    QSignalSpy restored(&compare, &ColorCompare::originalClicked);
    QTest::keyClick(&compare, Qt::Key_Space);
    QCOMPARE(restored.count(), 1);
    ColorPlane plane;
    ColorRamp ramp;
    QSignalSpy planePicked(&plane, &ColorPlane::picked);
    QSignalSpy rampPicked(&ramp, &ColorRamp::picked);
    QTest::keyClick(&plane, Qt::Key_Left);
    QTest::keyClick(&ramp, Qt::Key_Up);
    QCOMPARE(planePicked.count(), 1);
    QCOMPARE(rampPicked.count(), 1);

    AcrRangeSlider acr(QStringLiteral("Hue"), 0, 100, 10, 90);
    ChannelRangeSlider noise;
    LightRangeSlider light;
    BlendIfSlider blend;
    QTest::keyClick(&acr, Qt::Key_Right, Qt::ShiftModifier);
    QTest::keyClick(&noise, Qt::Key_Right);
    QTest::keyClick(&light, Qt::Key_Right);
    QTest::keyClick(&blend, Qt::Key_Right);
    QCOMPARE(acr.high(), 91.0);
    QCOMPARE(noise.low(), 1);
    QCOMPARE(light.low(), 41);
    QCOMPARE(blend.blackWord(), 1);

    TabSpinner spinner;
    QSignalSpy canceled(&spinner, &TabSpinner::cancelRequested);
    QTest::keyClick(&spinner, Qt::Key_Space);
    QCOMPARE(canceled.count(), 1);
}

void AccessibilityTest::canvas()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame->newDocument(QStringLiteral("Example"), 64, 32, QStringLiteral("rgb"),
                               8, QStringLiteral("white")));
    frame->show();
    frame->setActiveTool(ToolId::Brush);
    QVERIFY(frame->activeView()->select_rect(1, 2, 3, 4, QStringLiteral("new"), 0.0));
    auto* view = frame->imageView();
    QVERIFY(view);
    view->setFocus();
    auto* iface = QAccessible::queryAccessibleInterface(view);
    QVERIFY(iface);
    QCOMPARE(iface->role(), QAccessible::Document);
    view->setZoom(2.0, QPointF());
    const QString text = iface->text(QAccessible::Description);
    QVERIFY(text.contains(QStringLiteral("200%")));
    QVERIFY2(text.contains(QStringLiteral("Brush")), qPrintable(text));
    const auto& document = *frame->activeView();
    const auto layer = layer_name_for_path(document, layer_selection_anchor(document));
    QVERIFY(!layer.isEmpty());
    QVERIFY2(text.contains(QStringLiteral("layer ") + layer), qPrintable(text));
    QVERIFY2(text.contains(QStringLiteral("selection x 1, y 2, width 3, height 4")), qPrintable(text));
}

void AccessibilityTest::modes()
{
    const auto before = loadPreferences();
    const auto restore = qScopeGuard([&] {
        savePreferences(loadPreferences(), before);
        accessibility::apply(before);
    });
    QToolButton button;
    button.setAccessibleName(QStringLiteral("Named action"));
    button.setFocusPolicy(Qt::NoFocus);
    button.show();
    if (!QAccessible::isActive())
        QCOMPARE(button.focusPolicy(), Qt::NoFocus);
    PreferencesDialog dialog;
    for (const auto* key : {"highContrast", "colourBlindSafe", "reduceMotion", "tabNavigation"}) {
        auto* box = dialog.findChild<QCheckBox*>(QStringLiteral("preferences_") + QString::fromLatin1(key));
        QVERIFY(box);
        box->setChecked(true);
    }
    const auto saved = loadPreferences();
    QVERIFY(saved.highContrast && saved.colourBlindSafe && saved.reduceMotion && saved.tabNavigation);
    QCOMPARE(button.focusPolicy(), Qt::TabFocus);
    QVERIFY(accessibility::colourBlindSafe());
    QVERIFY(accessibility::reduceMotion());
    TabSpinner busy;
    busy.show();
    const int angle = busy.angleForTest();
    // The angle must remain unchanged across several normal animation ticks.
    QTest::qWait(180);
    QCOMPARE(busy.angleForTest(), angle);
    QKeyEvent tab(QEvent::ShortcutOverride, Qt::Key_Tab, Qt::NoModifier);
    tab.ignore();
    QApplication::sendEvent(&dialog, &tab);
    QVERIFY(tab.isAccepted());
    auto plain = saved;
    plain.tabNavigation = plain.highContrast = false;
    accessibility::apply(plain);
    if (!QAccessible::isActive())
        QCOMPARE(button.focusPolicy(), Qt::NoFocus);
    accessibility::apply(saved);
    QKeyEvent right(QEvent::KeyPress, Qt::Key_Right, Qt::ShiftModifier);
    QCOMPARE(accessibility::arrowDelta(&right), QPointF(0.1, 0));
    QCOMPARE(Theme::tokenColor(QStringLiteral("content")), QColor(Qt::white));
    QCOMPARE(Theme::panelColor(), QColor(Qt::black));
    QVERIFY(qApp->styleSheet().contains(QStringLiteral("2px solid #ffff00")));
    QImage clipped(8, 8, QImage::Format_RGB32);
    clipped.fill(Qt::black);
    const auto shadows = AcrPreviewPane::applyClipping(clipped, true, true);
    QVERIFY(shadows.pixel(0, 0) != shadows.pixel(4, 0));
    clipped.fill(Qt::white);
    const auto highlights = AcrPreviewPane::applyClipping(clipped, true, true);
    QVERIFY(highlights.pixel(0, 0) != highlights.pixel(4, 0));
    QImage mask(16, 16, QImage::Format_ARGB32_Premultiplied);
    mask.fill(QColor(255, 0, 0, 128));
    mask.setPixel(0, 0, 0);
    const auto channel = accessibility::patternedOverlay(mask, true);
    const auto warp = accessibility::patternedOverlay(mask, false);
    QVERIFY(channel != warp);
    for (const auto color : {Qt::black, Qt::white}) {
        QImage solid(mask.size(), mask.format());
        solid.fill(color);
        QVERIFY(accessibility::patternedOverlay(solid, true) != solid);
    }
    QVERIFY(channel != mask && warp != mask);
    for (int y = 0; y < mask.height(); ++y) {
        for (int x = 0; x < mask.width(); ++x) {
            QCOMPARE(qAlpha(channel.pixel(x, y)), qAlpha(mask.pixel(x, y)));
            QCOMPARE(qAlpha(warp.pixel(x, y)), qAlpha(mask.pixel(x, y)));
        }
    }
}

static double luminance(const QColor& color)
{
    const auto linear = [](double x) {
        return x <= 0.04045 ? x / 12.92 : std::pow((x + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * linear(color.redF()) + 0.7152 * linear(color.greenF())
        + 0.0722 * linear(color.blueF());
}

void AccessibilityTest::selectedLayerContrast()
{
    using Family = Theme::ThemeFamily;
    const auto original = loadPreferences();
    const auto familyBefore = Theme::currentFamily();
    const int levelBefore = Theme::currentLevel();
    const auto restore = qScopeGuard([&] {
        accessibility::configure(original);
        Theme::apply(familyBefore, levelBefore);
    });
    QObject owner;
    LayerRowDelegate delegate(&owner);
    delegate.setThumbnailSize(0);
    QStandardItemModel model(1, 1);
    const auto index = model.index(0, 0);
    model.setData(index, QStringLiteral("Smart Object"), Qt::DisplayRole);
    model.setData(index, QStringLiteral("0"), PathRole);
    QStyleOptionViewItem option;
    option.rect = QRect(0, 0, 280, 36);
    option.font.setPixelSize(18);
    const auto label = delegate.nameRect(option.rect, index, option.font);

    for (bool highContrast : {false, true}) {
        auto settings = original;
        settings.highContrast = highContrast;
        accessibility::configure(settings);
        for (auto family : {Family::Light, Family::Sand, Family::Flamingo, Family::Dark}) {
            for (int level = 0; level < Theme::kLevelCount; ++level) {
                Theme::apply(family, level);
                for (auto group : {QPalette::Active, QPalette::Inactive}) {
                    option.state = QStyle::State_Enabled | QStyle::State_Selected;
                    if (group == QPalette::Active)
                        option.state |= QStyle::State_Active | QStyle::State_HasFocus;
                    option.palette = qApp->palette();
                    option.palette.setCurrentColorGroup(group);
                    for (bool quickMask : {false, true}) {
                        owner.setProperty("quickMaskActivePath", quickMask ? QStringLiteral("0") : QString());
                        QImage row(option.rect.size(), QImage::Format_RGB32);
                        QPainter painter(&row);
                        delegate.paint(&painter, option, index);
                        painter.end();
                        const QColor surface = row.pixelColor(260, 18);
                        if (quickMask)
                            QCOMPARE(surface, Theme::tokenColor(QStringLiteral("quick-mask-active")));
                        else if (highContrast)
                            QCOMPARE(surface, option.palette.highlight().color());
                        const bool lightInk = quickMask || highContrast || family == Family::Dark;
                        const QColor ink = lightInk ? option.palette.highlightedText().color()
                            : Theme::tokenColor(QStringLiteral("content-layer-selected"));
                        const double fg = luminance(ink), bg = luminance(surface);
                        if (Theme::isLightFamily(family) || highContrast)
                            QVERIFY((qMax(fg, bg) + 0.05) / (qMin(fg, bg) + 0.05) >= 4.5);
                        int painted = 0;
                        for (int y = label.top(); y <= label.bottom(); ++y)
                            for (int x = label.left(); x <= label.right(); ++x)
                                if (qAbs(row.pixelColor(x, y).lightness() - ink.lightness()) < 12)
                                    ++painted;
                        QVERIFY(painted > 5);
                    }
                }
            }
        }
    }
}

void AccessibilityTest::lightIconDetails()
{
    using Family = Theme::ThemeFamily;
    const auto previous = Theme::currentFamily();
    const int level = Theme::currentLevel();
    const auto restore = qScopeGuard([&] { Theme::apply(previous, level); });
    const QSize tool = Toolbox::iconSizeForDpi(96);
    struct Sample {
        const char* id;
        QSize size;
        int paperPixels;
    };
    const Sample samples[] = {
        {"tool.hand", tool, 40},
        {"tool.rotateview", tool, 15},
        {"tool.blur", tool, 40},
        {"tool.pen", tool, 20},
        {"tool.eraser", tool, 12},
        {"adjustments.vibrance", {24, 24}, 4},
        {"adjustments.selective-color", {24, 24}, 60},
        {"adjustments.photo-filter", {24, 24}, 8},
        {"adjustments.channel-mixer", {24, 24}, 8},
        {"layers.kindShape", {16, 16}, 20},
        {"layers.lockAlpha", {16, 16}, 20},
    };
    for (Family family : {Family::Light, Family::Sand, Family::Flamingo}) {
        Theme::apply(family, Theme::kDefaultLevel);
        for (const auto& sample : samples) {
            const auto glyph = icon(QString::fromLatin1(sample.id));
            for (int scale : {1, 2}) {
                const auto image = glyph.pixmap(sample.size, qreal(scale)).toImage();
                QCOMPARE(image.size(), sample.size * scale);
                int paper = 0;
                int ink = 0;
                for (int y = 0; y < image.height(); ++y) {
                    for (int x = 0; x < image.width(); ++x) {
                        const QColor pixel = image.pixelColor(x, y);
                        if (pixel.alpha() < 200) continue;
                        paper += pixel.lightness() > 235;
                        ink += pixel.lightness() < 100;
                    }
                }
                QVERIFY2(paper >= sample.paperPixels * scale * scale, sample.id);
                QVERIFY2(ink >= 8 * scale * scale, sample.id);
            }
        }
    }
}

void AccessibilityTest::lightArtwork()
{
    using Family = Theme::ThemeFamily;
    QFile file(visual_assets::assetPath(QStringLiteral("icons/app-map.json")));
    QVERIFY(file.open(QIODevice::ReadOnly));
    const auto map = QJsonDocument::fromJson(file.readAll()).object();
    QStringList paths;
    for (const auto& group : {QStringLiteral("glyphs"), QStringLiteral("bindings")}) {
        const auto entries = map.value(group).toObject();
        QVERIFY(!entries.isEmpty());
        for (const auto& entry : entries) {
            const auto key = group == QStringLiteral("glyphs") ? QStringLiteral("path") : QStringLiteral("asset");
            const QString base = entry.toObject().value(key).toString();
            const auto path = visual_assets::assetPath(QStringLiteral("light/") + base);
            QVERIFY2(!path.isEmpty() && QSvgRenderer(path).isValid(), qPrintable(base));
            if (!paths.contains(path))
                paths.append(path);
        }
    }
    Theme::apply(Family::Dark, 1);
    const auto brush = icon(QStringLiteral("tool.brush"));
    const auto direct = icon(QStringLiteral("tool.directselection"));
    const auto darkArrow = direct.pixmap(48, 40).toImage();
    const auto dark = brush.pixmap(32).toImage();
    for (Family family : {Family::Light, Family::Sand, Family::Flamingo}) {
        Theme::apply(family, Theme::kDefaultLevel);
        for (const auto* key : {"ui.checkbox-check", "ui.select-chevron-light", "ui.select-chevron-disabled"}) {
            const QString path = visual_assets::iconPath(QString::fromLatin1(key), true);
            QVERIFY(!path.isEmpty() && qApp->styleSheet().contains(path));
        }
        const auto ink = Theme::tokenColor(QStringLiteral("icon")).name().toUtf8();
        QList<QImage> masters;
        for (const auto& path : paths) {
            QByteArray svg = visual_assets::svgSource(path).bytes;
            svg.replace("currentColor", ink);
            QImage master(32, 32, QImage::Format_ARGB32_Premultiplied);
            master.fill(Qt::transparent);
            QPainter painter(&master);
            QSvgRenderer(svg).render(&painter);
            painter.end();
            masters.append(master);
        }
        for (int level = 0; level < Theme::kLevelCount; ++level) {
            Theme::apply(family, level);
            const auto rendered = brush.pixmap(32).toImage();
            QVERIFY(rendered != dark);
            const auto lightArrow = direct.pixmap(48, 40).toImage();
            bool paper = false;
            bool outline = false;
            for (int y = 0; y < lightArrow.height(); ++y) {
                for (int x = 0; x < lightArrow.width(); ++x) {
                    const auto pixel = lightArrow.pixelColor(x, y);
                    if (pixel.alpha() < 200) continue;
                    paper |= pixel.lightness() > 240;
                    outline |= pixel.lightness() < 100;
                }
            }
            QVERIFY(paper && outline);
            for (const auto* surface : {"surface-panel", "surface-control", "surface-control-hover"}) {
                const QColor background = Theme::tokenColor(QString::fromLatin1(surface));
                QVERIFY(background.isValid());
                const double base = luminance(background);
                for (qsizetype i = 0; i < masters.size(); ++i) {
                    const bool tick = paths[i].endsWith(QStringLiteral("checkbox-check.svg"));
                    const QColor backing = tick ? qApp->palette().color(QPalette::Highlight) : background;
                    const double lightness = tick ? luminance(backing) : base;
                    QImage sample(masters[i].size(), QImage::Format_RGB32);
                    sample.fill(backing);
                    QPainter paint(&sample);
                    paint.drawImage(0, 0, masters[i]);
                    paint.end();
                    int strokes = 0;
                    int coverage = 0;
                    for (int y = 0; y < sample.height(); ++y) {
                        for (int x = 0; x < sample.width(); ++x) {
                            const int alpha = qAlpha(masters[i].pixel(x, y));
                            if (alpha == 0) continue;
                            coverage += alpha;
                            const double pixel = luminance(sample.pixelColor(x, y));
                            const double ratio = (qMax(pixel, lightness) + 0.05)
                                / (qMin(pixel, lightness) + 0.05);
                            if (ratio >= 3.0) ++strokes;
                        }
                    }
                    // Require a visible share of the painted area even for large filled glyphs.
                    QVERIFY2(strokes >= 4 && strokes * 255 * 5 >= coverage,
                        qPrintable(QStringLiteral("%1 on %2, %3 contrasting pixels of %4")
                            .arg(paths[i], backing.name()).arg(strokes).arg(coverage / 255.0)));
                }
                QImage composite(rendered.size(), QImage::Format_RGB32);
                composite.fill(background);
                QPainter painter(&composite);
                painter.drawImage(composite.rect(), rendered);
                painter.end();
                int contrasting = 0;
                for (int y = 0; y < composite.height(); ++y)
                    for (int x = 0; x < composite.width(); ++x)
                        contrasting += (luminance(background) + 0.05)
                            / (luminance(composite.pixelColor(x, y)) + 0.05) >= 3;
                QVERIFY2(contrasting > 20, surface);
            }
        }
    }
    const auto normal = loadPreferences();
    const auto restore = qScopeGuard([&] { accessibility::apply(normal); });
    const auto light = brush.pixmap(32).toImage();
    auto contrast = normal;
    contrast.highContrast = true;
    accessibility::apply(contrast);
    const auto bright = brush.pixmap(32).toImage();
    QVERIFY(!bright.isNull() && bright != light);
    QVERIFY(qApp->styleSheet().contains(visual_assets::iconPath(QStringLiteral("ui.select-chevron"))));
    accessibility::apply(normal);
    QCOMPARE(brush.pixmap(32).toImage(), light);
    Theme::apply(Family::Dark, 1);
    QCOMPARE(brush.pixmap(32).toImage(), dark);
    QCOMPARE(direct.pixmap(48, 40).toImage(), darkArrow);
}

PICTURA_QT_TEST_MAIN(AccessibilityTest)
#include "tst_accessibility.moc"
