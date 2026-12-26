// The Layer Style dialog's pages, one per list row. Each control binds to a
// `"<effect>.<field>"` key (see `layer_style.rs`); the option order of every
// combo is the engine's choice order.

#include "layer_style_dialog.h"
#include "blend_if_slider.h"

#include "api/document_bridge.h"
#include "api/layers_bridge.h"
#include "panels/angle_dial.h"
#include "gradient_editor_dialog.h"
#include "layer_style_contour.h"
#include "preset_store.h"

#include <QtCore/QSignalBlocker>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QVBoxLayout>

#include <cmath>
#include <cstdint>
#include <utility>

namespace pictura {

namespace {

// A page of group boxes stacked from the top.
struct Page {
    QWidget* widget = new QWidget;
    QVBoxLayout* layout = new QVBoxLayout(widget);

    QFormLayout* group(const QString& title)
    {
        auto* box = new QGroupBox(title);
        layout->addWidget(box);
        return new QFormLayout(box);
    }

    QWidget* done()
    {
        layout->addStretch();
        return widget;
    }
};

QHBoxLayout* pair(QWidget* first, QWidget* second)
{
    auto* row = new QHBoxLayout;
    row->addWidget(first, 1);
    row->addWidget(second);
    return row;
}

QComboBox* combo(const QString& name, const QStringList& items = {})
{
    auto* box = new QComboBox;
    box->setObjectName(name);
    box->addItems(items);
    return box;
}

QCheckBox* check(const QString& name, const QString& label)
{
    auto* box = new QCheckBox(label);
    box->setObjectName(name);
    return box;
}

} // namespace

void LayerStyleDialog::bindGlobalLight(QWidget* root, QCheckBox* box,
                                       const QString& angleKey, const QString& altitudeKey)
{
    const auto sync = [this, root, box, angleKey, altitudeKey]() {
        const bool global = box->isChecked();
        const double angleValue = layer_style_global_angle(*view_);
        const double altitudeValue = layer_style_global_altitude(*view_);
        const int globalAngle =
            std::isfinite(angleValue) ? int(std::lround(angleValue)) : 30;
        const int globalAltitude =
            std::isfinite(altitudeValue) ? int(std::lround(altitudeValue)) : 30;
        for (const QString& key : {angleKey, altitudeKey}) {
            if (key.isEmpty()) {
                continue;
            }
            const bool angleField = key == angleKey;
            int shown = int(std::lround(value(key)));
            if (global) {
                shown = angleField ? (globalAngle > 180 ? globalAngle - 360 : globalAngle)
                                   : globalAltitude;
            } else if (angleField) {
                shown = ((shown % 360) + 360) % 360;
                if (shown > 180) {
                    shown -= 360;
                }
            }
            if (auto* spin = root->findChild<QSpinBox*>(key)) {
                const QSignalBlocker block(spin);
                spin->setValue(shown);
                spin->setEnabled(!global);
            }
            if (auto* dial = root->findChild<AngleDial*>(key + QStringLiteral(".dial"))) {
                const QSignalBlocker block(dial);
                dial->setAngle(shown);
                dial->setEnabled(!global);
            }
            if (auto* slider = root->findChild<QSlider*>(key + QStringLiteral(".slider"))) {
                const QSignalBlocker block(slider);
                slider->setValue(shown);
                slider->setEnabled(!global);
            }
        }
    };
    connect(box, &QCheckBox::toggled, this, [sync](bool) { sync(); });
    sync();
}

QWidget* LayerStyleDialog::buildBlendingOptionsPage()
{
    Page page;
    QFormLayout* general = page.group(tr("General Blending"));
    QComboBox* mode = combo(QStringLiteral("blending.mode"));
    bindBlendMode(mode, QStringLiteral("blending.mode"));
    general->addRow(tr("Blend Mode:"), mode);
    general->addRow(tr("Opacity:"),
                    sliderRow(QStringLiteral("blending.opacity"), 0, 100, QStringLiteral("%")));

    QFormLayout* advanced = page.group(tr("Advanced Blending"));
    advanced->addRow(tr("Fill Opacity:"), sliderRow(QStringLiteral("blending.fillOpacity"), 0,
                                                    100, QStringLiteral("%")));
    QComboBox* knockout =
        combo(QStringLiteral("blending.knockout"), {tr("None"), tr("Shallow"), tr("Deep")});
    bindChoice(knockout, QStringLiteral("blending.knockout"));
    advanced->addRow(tr("Knockout:"), knockout);
    const QStringList channels = layer_style_channel_names(*view_, path_);
    auto* channelRow = new QWidget;
    auto* channelLayout = new QHBoxLayout(channelRow);
    channelLayout->setContentsMargins(0, 0, 0, 0);
    for (int i = 0; i < channels.size(); ++i) {
        const QString key = QStringLiteral("blending.include%1").arg(i);
        auto* box = check(key, channels.at(i));
        bindCheck(box, key);
        channelLayout->addWidget(box);
    }
    channelLayout->addStretch();
    advanced->addRow(tr("Channels:"), channelRow);
    QCheckBox* interior =
        check(QStringLiteral("blending.blendInterior"), tr("Blend Interior Effects as Group"));
    bindCheck(interior, QStringLiteral("blending.blendInterior"));
    advanced->addRow(QString(), interior);
    QCheckBox* clipped =
        check(QStringLiteral("blending.blendClipped"), tr("Blend Clipped Layers as Group"));
    bindCheck(clipped, QStringLiteral("blending.blendClipped"));
    advanced->addRow(QString(), clipped);
    auto* transparency = check(QStringLiteral("blending.transparencyShapes"),
                               tr("Transparency Shapes Layer"));
    bindCheck(transparency, QStringLiteral("blending.transparencyShapes"));
    advanced->addRow(QString(), transparency);
    auto* layerMask = check(QStringLiteral("blending.layerMaskHidesEffects"),
                            tr("Layer Mask Hides Effects"));
    bindCheck(layerMask, QStringLiteral("blending.layerMaskHidesEffects"));
    advanced->addRow(QString(), layerMask);
    auto* vectorMask = check(QStringLiteral("blending.vectorMaskHidesEffects"),
                             tr("Vector Mask Hides Effects"));
    bindCheck(vectorMask, QStringLiteral("blending.vectorMaskHidesEffects"));
    advanced->addRow(QString(), vectorMask);
    QFormLayout* blendIf = page.group(tr("Blend If"));
    auto* channel = combo(QStringLiteral("blendIf.channel"), {tr("Gray")});
    if (image_mode(*view_) == QStringLiteral("rgb")) {
        channel->addItems(channels);
    }
    auto* source = new BlendIfSlider;
    source->setObjectName(QStringLiteral("blendIf.source"));
    auto* destination = new BlendIfSlider;
    destination->setObjectName(QStringLiteral("blendIf.destination"));
    auto* notice = new QLabel;
    notice->setObjectName(QStringLiteral("blendIf.notice"));
    notice->setWordWrap(true);
    auto* replace = new QPushButton(tr("Replace…"));
    replace->setObjectName(QStringLiteral("blendIf.replace"));
    blendIf->addRow(tr("Channel:"), channel);
    blendIf->addRow(tr("This Layer:"), source);
    blendIf->addRow(tr("Underlying Layer:"), destination);
    blendIf->addRow(notice);
    blendIf->addRow(replace);
    const auto refresh = [this, channel, source, destination, notice, replace] {
        const int status = layer_style_blend_if_status(*view_, path_);
        const bool editable = status == 0;
        channel->setEnabled(editable);
        source->setEnabled(editable);
        destination->setEnabled(editable);
        replace->setVisible(status == 1);
        replace->setEnabled(status == 1);
        notice->setText(status == -2 ? tr("Blend If is unavailable for pass-through groups.")
                        : status < 0 ? tr("Blend If is unavailable for this document mode.")
                        : status == 1 ? tr("The existing blending ranges cannot be interpreted.")
                                      : QString());
        if (editable) {
            const int index = channel->currentIndex();
            for (auto* slider : {source, destination}) {
                const bool dest = slider == destination;
                slider->setRange(layer_style_blend_if_word(*view_, path_, index, dest, false),
                                 layer_style_blend_if_word(*view_, path_, index, dest, true));
            }
        }
    };
    connect(channel, &QComboBox::currentIndexChanged, this, [refresh](int) { refresh(); });
    for (auto* slider : {source, destination}) {
        connect(slider, &BlendIfSlider::rangeChanged, this,
                [this, channel, slider, destination](int black, int white) {
            if (layer_style_blend_if_range(*view_, path_, channel->currentIndex(),
                                           slider == destination, black, white)) dirty_ = true;
        });
    }
    connect(replace, &QPushButton::clicked, this, [this, refresh] {
        if (QMessageBox::question(this, tr("Replace Blending Ranges"),
                                  tr("Replace discards the existing opaque blending ranges and starts with defaults. Continue?"))
                == QMessageBox::Yes && layer_style_replace_blend_if(*view_, path_)) {
            dirty_ = true;
            refresh();
        }
    });
    refresh();
    return page.done();
}

QWidget* LayerStyleDialog::buildBevelPage()
{
    Page page;
    QFormLayout* structure = page.group(tr("Structure"));
    QComboBox* style = combo(QStringLiteral("bevel.style"),
                             {tr("Outer Bevel"), tr("Inner Bevel"), tr("Emboss"),
                              tr("Pillow Emboss"), tr("Stroke Emboss")});
    bindChoice(style, QStringLiteral("bevel.style"));
    structure->addRow(tr("Style:"), style);
    QComboBox* technique = combo(QStringLiteral("bevel.technique"),
                                 {tr("Smooth"), tr("Chisel Hard"), tr("Chisel Soft")});
    bindChoice(technique, QStringLiteral("bevel.technique"));
    structure->addRow(tr("Technique:"), technique);
    structure->addRow(tr("Depth:"),
                      sliderRow(QStringLiteral("bevel.depth"), 1, 1000, QStringLiteral("%")));

    // Direction is a radio pair in CS6, the control people flip back and forth.
    auto* direction = new QWidget;
    auto* directionRow = new QHBoxLayout(direction);
    directionRow->setContentsMargins(0, 0, 0, 0);
    auto* up = new QRadioButton(tr("Up"));
    up->setObjectName(QStringLiteral("bevel.direction.up"));
    auto* down = new QRadioButton(tr("Down"));
    (value(QStringLiteral("bevel.direction")) < 0.5 ? up : down)->setChecked(true);
    directionRow->addWidget(up);
    directionRow->addWidget(down);
    directionRow->addStretch();
    connect(up, &QRadioButton::toggled, this,
            [this](bool on) { setValue(QStringLiteral("bevel.direction"), on ? 0.0 : 1.0); });
    structure->addRow(tr("Direction:"), direction);
    structure->addRow(tr("Size:"), sliderRow(QStringLiteral("bevel.size"), 0, 250, tr(" px")));
    structure->addRow(tr("Soften:"), sliderRow(QStringLiteral("bevel.soften"), 0, 16, tr(" px")));

    QFormLayout* shading = page.group(tr("Shading"));
    shading->addRow(tr("Angle:"), angleRow(QStringLiteral("bevel.angle")));
    QCheckBox* global = check(QStringLiteral("bevel.useGlobalLight"), tr("Use Global Light"));
    bindCheck(global, QStringLiteral("bevel.useGlobalLight"));
    shading->addRow(QString(), global);
    shading->addRow(tr("Altitude:"),
                    sliderRow(QStringLiteral("bevel.altitude"), 0, 90, QStringLiteral("°")));
    bindGlobalLight(page.widget, global, QStringLiteral("bevel.angle"),
                    QStringLiteral("bevel.altitude"));
    auto* glossContour = new ContourSwatch;
    auto* glossAA = check(QStringLiteral("bevel.antiAlias"), tr("Anti-aliased"));
    bindCheck(glossAA, QStringLiteral("bevel.antiAlias"));
    bindContour(glossContour, QStringLiteral("bevel.glossContour"));
    shading->addRow(tr("Gloss Contour:"), pair(glossContour, glossAA));
    for (const auto& [label, prefix] :
         {std::pair{tr("Highlight Mode:"), QStringLiteral("bevel.highlight")},
          std::pair{tr("Shadow Mode:"), QStringLiteral("bevel.shadow")}}) {
        QComboBox* mode = combo(prefix + QStringLiteral("Mode"));
        bindBlendMode(mode, prefix + QStringLiteral("Mode"));
        shading->addRow(label, pair(mode, colorButton(prefix + QStringLiteral("Color"))));
        shading->addRow(tr("Opacity:"),
                        sliderRow(prefix + QStringLiteral("Opacity"), 0, 100, QStringLiteral("%")));
    }
    return page.done();
}

QWidget* LayerStyleDialog::buildContourPage()
{
    Page page;
    QFormLayout* contour = page.group(tr("Edge Contour"));
    auto* edgeOn = check(QStringLiteral("bevel.edgeContourOn"), tr("Contour"));
    bindCheck(edgeOn, QStringLiteral("bevel.edgeContourOn"));
    contour->addRow(QString(), edgeOn);
    auto* edgeContour = new ContourSwatch;
    bindContour(edgeContour, QStringLiteral("bevel.edgeContour"));
    contour->addRow(tr("Contour:"), edgeContour);
    QWidget* edgeRange = sliderRow(QStringLiteral("bevel.edgeRange"), 1, 100, QStringLiteral("%"));
    contour->addRow(tr("Range:"), edgeRange);
    auto* edgeAA = check(QStringLiteral("bevel.edgeAntiAlias"), tr("Anti-aliased"));
    bindCheck(edgeAA, QStringLiteral("bevel.edgeAntiAlias"));
    contour->addRow(QString(), edgeAA);
    const auto gate = [edgeContour, edgeRange, edgeAA](bool on) {
        edgeContour->setEnabled(on);
        edgeRange->setEnabled(on);
        edgeAA->setEnabled(on);
    };
    gate(edgeOn->isChecked());
    connect(edgeOn, &QCheckBox::toggled, this, gate);
    return page.done();
}

QPushButton* LayerStyleDialog::snapPatternButton(const QString& key)
{
    auto* button = new QPushButton(tr("Snap To Origin"));
    button->setObjectName(key + QStringLiteral(".snapToOrigin"));
    connect(button, &QPushButton::clicked, this, [this, key] { setPatternOffset(key, {}); });
    return button;
}

QWidget* LayerStyleDialog::buildTexturePage()
{
    Page page;
    QFormLayout* texture = page.group(tr("Relief Pattern"));
    auto* enabled = check(QStringLiteral("bevel.textureOn"), tr("Apply texture"));
    bindCheck(enabled, QStringLiteral("bevel.textureOn"));
    texture->addRow(enabled);
    auto* patterns = combo(QStringLiteral("bevel.texturePattern"), layer_style_pattern_names());
    bindChoice(patterns, QStringLiteral("bevel.texturePattern"));
    auto* scale = sliderRow(QStringLiteral("bevel.textureScale"), 1, 1000, QStringLiteral("%"));
    auto* depth = sliderRow(QStringLiteral("bevel.textureDepth"), -1000, 1000, QStringLiteral("%"));
    auto* invert = check(QStringLiteral("bevel.textureInvert"), tr("Invert"));
    bindCheck(invert, QStringLiteral("bevel.textureInvert"));
    auto* linked = check(QStringLiteral("bevel.textureLink"), tr("Link with Layer"));
    bindCheck(linked, QStringLiteral("bevel.textureLink"));
    texture->addRow(tr("Pattern:"), patterns);
    texture->addRow(tr("Scale:"), scale);
    texture->addRow(tr("Depth:"), depth);
    texture->addRow(invert);
    texture->addRow(linked);
    auto* snap = snapPatternButton(QStringLiteral("bevel"));
    texture->addRow(snap);
    const auto gate = [patterns, scale, depth, invert, linked, snap](bool on) {
        snap->setEnabled(on);
        patterns->setEnabled(on);
        scale->setEnabled(on);
        depth->setEnabled(on);
        invert->setEnabled(on);
        linked->setEnabled(on);
    };
    gate(enabled->isChecked());
    connect(enabled, &QCheckBox::toggled, this, gate);
    return page.done();
}

QWidget* LayerStyleDialog::buildStrokePage(const QString& key)
{
    const auto k = [&key](const char* field) { return key + QLatin1Char('.') + QLatin1String(field); };
    Page page;
    QFormLayout* structure = page.group(tr("Structure"));
    structure->addRow(tr("Size:"), sliderRow(k("size"), 1, 250, tr(" px")));
    QComboBox* position = combo(k("position"),
                                {tr("Outside"), tr("Inside"), tr("Center")});
    bindChoice(position, k("position"));
    structure->addRow(tr("Position:"), position);
    QComboBox* mode = combo(k("mode"));
    bindBlendMode(mode, k("mode"));
    structure->addRow(tr("Blend Mode:"), mode);
    structure->addRow(tr("Opacity:"),
                      sliderRow(k("opacity"), 0, 100, QStringLiteral("%")));
    QFormLayout* fill = page.group(tr("Fill Type: Color"));
    fill->addRow(tr("Color:"), colorButton(k("color")));
    return page.done();
}

QWidget* LayerStyleDialog::buildShadowPage(const QString& key, bool inner)
{
    const auto k = [&key](const char* field) { return key + QLatin1Char('.') + QLatin1String(field); };
    Page page;
    QFormLayout* structure = page.group(tr("Structure"));
    QComboBox* mode = combo(k("mode"));
    bindBlendMode(mode, k("mode"));
    structure->addRow(tr("Blend Mode:"), pair(mode, colorButton(k("color"))));
    structure->addRow(tr("Opacity:"), sliderRow(k("opacity"), 0, 100, QStringLiteral("%")));
    structure->addRow(tr("Angle:"), angleRow(k("angle")));
    QCheckBox* global = check(k("useGlobalLight"), tr("Use Global Light"));
    bindCheck(global, k("useGlobalLight"));
    bindGlobalLight(page.widget, global, k("angle"));
    structure->addRow(QString(), global);
    structure->addRow(tr("Distance:"), distanceRow(k("distance")));
    // CS6 calls the same slider Choke on an inner shadow: it eats into the
    // shape rather than growing out of it.
    structure->addRow(inner ? tr("Choke:") : tr("Spread:"),
                      sliderRow(k(inner ? "choke" : "spread"), 0, 100, QStringLiteral("%")));
    structure->addRow(tr("Size:"), sliderRow(k("size"), 0, 250, tr(" px")));

    QFormLayout* quality = page.group(tr("Quality"));
    QCheckBox* antiAlias = check(k("antiAlias"), tr("Anti-aliased"));
    bindCheck(antiAlias, k("antiAlias"));
    quality->addRow(QString(), antiAlias);
    quality->addRow(tr("Noise:"), sliderRow(k("noise"), 0, 100, QStringLiteral("%")));
    if (!inner) {
        QCheckBox* knocks = check(k("knocksOut"), tr("Layer Knocks Out Drop Shadow"));
        bindCheck(knocks, k("knocksOut"));
        quality->addRow(QString(), knocks);
    }
    return page.done();
}

QWidget* LayerStyleDialog::buildGlowPage(const QString& key, bool inner)
{
    const auto k = [&key](const char* field) { return key + QLatin1Char('.') + QLatin1String(field); };
    Page page;
    QFormLayout* structure = page.group(tr("Structure"));
    QComboBox* mode = combo(k("mode"));
    bindBlendMode(mode, k("mode"));
    structure->addRow(tr("Blend Mode:"), mode);
    structure->addRow(tr("Opacity:"), sliderRow(k("opacity"), 0, 100, QStringLiteral("%")));
    structure->addRow(tr("Noise:"), sliderRow(k("noise"), 0, 100, QStringLiteral("%")));
    structure->addRow(tr("Color:"), colorButton(k("color")));

    QFormLayout* elements = page.group(tr("Elements"));
    QComboBox* technique = combo(k("technique"), {tr("Softer"), tr("Precise")});
    bindChoice(technique, k("technique"));
    elements->addRow(tr("Technique:"), technique);
    if (inner) {
        QComboBox* source = combo(k("source"), {tr("Center"), tr("Edge")});
        bindChoice(source, k("source"));
        elements->addRow(tr("Source:"), source);
    }
    elements->addRow(inner ? tr("Choke:") : tr("Spread:"),
                     sliderRow(k(inner ? "choke" : "spread"), 0, 100, QStringLiteral("%")));
    elements->addRow(tr("Size:"), sliderRow(k("size"), 0, 250, tr(" px")));

    QFormLayout* quality = page.group(tr("Quality"));
    quality->addRow(tr("Range:"), sliderRow(k("range"), 1, 100, QStringLiteral("%")));
    quality->addRow(tr("Jitter:"), sliderRow(k("jitter"), 0, 100, QStringLiteral("%")));
    return page.done();
}

QWidget* LayerStyleDialog::buildSatinPage()
{
    Page page;
    QFormLayout* structure = page.group(tr("Structure"));
    QComboBox* mode = combo(QStringLiteral("satin.mode"));
    bindBlendMode(mode, QStringLiteral("satin.mode"));
    structure->addRow(tr("Blend Mode:"), pair(mode, colorButton(QStringLiteral("satin.color"))));
    structure->addRow(tr("Opacity:"),
                      sliderRow(QStringLiteral("satin.opacity"), 0, 100, QStringLiteral("%")));
    structure->addRow(tr("Angle:"), angleRow(QStringLiteral("satin.angle")));
    structure->addRow(tr("Distance:"),
                      sliderRow(QStringLiteral("satin.distance"), 1, 250, tr(" px")));
    structure->addRow(tr("Size:"), sliderRow(QStringLiteral("satin.size"), 0, 250, tr(" px")));
    QCheckBox* invert = check(QStringLiteral("satin.invert"), tr("Invert"));
    bindCheck(invert, QStringLiteral("satin.invert"));
    structure->addRow(QString(), invert);
    return page.done();
}

QWidget* LayerStyleDialog::buildColorOverlayPage(const QString& key)
{
    const auto k = [&key](const char* field) { return key + QLatin1Char('.') + QLatin1String(field); };
    Page page;
    QFormLayout* color = page.group(tr("Color"));
    QComboBox* mode = combo(k("mode"));
    bindBlendMode(mode, k("mode"));
    color->addRow(tr("Blend Mode:"), pair(mode, colorButton(k("color"))));
    color->addRow(tr("Opacity:"),
                  sliderRow(k("opacity"), 0, 100, QStringLiteral("%")));
    return page.done();
}

QWidget* LayerStyleDialog::buildGradientOverlayPage(const QString& key)
{
    const auto k = [&key](const char* field) { return key + QLatin1Char('.') + QLatin1String(field); };
    Page page;
    QFormLayout* gradient = page.group(tr("Gradient"));
    QComboBox* mode = combo(k("mode"));
    bindBlendMode(mode, k("mode"));
    gradient->addRow(tr("Blend Mode:"), mode);
    gradient->addRow(tr("Opacity:"), sliderRow(k("opacity"), 0, 100,
                                               QStringLiteral("%")));
    auto* gradientSwatch = new GradientSwatch;
    gradientSwatch->setObjectName(k("gradient"));
    gradientSwatch->setStops(
        parseGradientStops(gradientText(k("gradient"))));
    QCheckBox* reverse = check(k("reverse"), tr("Reverse"));
    bindCheck(reverse, k("reverse"));
    auto* stops = new QHBoxLayout;
    stops->addWidget(gradientSwatch, 1);
    stops->addWidget(reverse);
    gradient->addRow(tr("Gradient:"), stops);
    connect(gradientSwatch, &GradientSwatch::clicked, this, [this, gradientSwatch, key = k("gradient")] {
        GradientSpec spec;
        spec.name = tr("Custom");
        spec.type = GradientSpec::Solid;
        spec.stops = parseGradientStops(gradientText(key));
        GradientEditorDialog dialog(spec, Qt::white, Qt::black, this);
        dialog.setSolidOnly(true);
        dialog.bar()->setStrictLocations(true);
        if (dialog.exec() == QDialog::Accepted) {
            GradientStops next = bakedSolidStops(dialog.spec());
            for (GradientColorStop& stop : next) {
                stop.color.setAlpha(255);
            }
            bool rising = next.size() >= 2;
            for (int i = 1; rising && i < next.size(); ++i) {
                rising = next.at(i).location > next.at(i - 1).location;
            }
            if (rising && setGradientText(key, formatGradientStops(next))) {
                gradientSwatch->setStops(next);
            }
        }
    });
    QComboBox* style = combo(k("style"),
                             {tr("Linear"), tr("Radial"), tr("Angle"), tr("Reflected"),
                              tr("Diamond")});
    bindChoice(style, k("style"));
    QCheckBox* align = check(k("align"), tr("Align with Layer"));
    bindCheck(align, k("align"));
    gradient->addRow(tr("Style:"), pair(style, align));
    gradient->addRow(tr("Angle:"), angleRow(k("angle")));
    gradient->addRow(tr("Scale:"), sliderRow(k("scale"), 10, 150,
                                             QStringLiteral("%")));
    QCheckBox* dither = check(k("dither"), tr("Dither"));
    bindCheck(dither, k("dither"));
    gradient->addRow(QString(), dither);
    return page.done();
}

QWidget* LayerStyleDialog::buildPatternOverlayPage()
{
    Page page;
    QFormLayout* pattern = page.group(tr("Pattern"));
    QComboBox* mode = combo(QStringLiteral("patternOverlay.mode"));
    bindBlendMode(mode, QStringLiteral("patternOverlay.mode"));
    pattern->addRow(tr("Blend Mode:"), mode);
    pattern->addRow(tr("Opacity:"), sliderRow(QStringLiteral("patternOverlay.opacity"), 0, 100,
                                              QStringLiteral("%")));
    const QString key = QStringLiteral("patternOverlay.pattern");
    QComboBox* picker = combo(key);
    auto& store = PresetStore::current();
    const auto refresh = [this, picker, key, &store] {
        const QSignalBlocker blocker(picker);
        picker->clear();
        int selected = -1;
        const double current = value(key);
        for (const auto& row : store.rows(PresetType::Patterns)) {
            const int index = row.values.value(QStringLiteral("index")).toInt(-1);
            if (index >= 0 && current == index) selected = picker->count();
            picker->addItem(row.name, row.native);
            picker->setItemData(picker->count() - 1, index, Qt::UserRole + 1);
        }
        picker->setCurrentIndex(selected);
    };
    refresh();
    connect(&store, &PresetStore::changed, picker, [refresh](int type) {
        if (type == int(PresetType::Patterns)) refresh();
    });
    connect(picker, &QComboBox::currentIndexChanged, this, [this, picker, key](int row) {
        if (row < 0) return;
        const int builtin = picker->itemData(row, Qt::UserRole + 1).toInt();
        if (builtin >= 0) {
            setValue(key, builtin);
            return;
        }
        const auto data = picker->itemData(row).toByteArray();
        if (view_ && layer_style_apply_pattern(*view_, path_,
                {reinterpret_cast<const std::uint8_t*>(data.constData()), size_t(data.size())})) {
            dirty_ = true;
        }
    });
    pattern->addRow(tr("Pattern:"), picker);
    pattern->addRow(tr("Scale:"), sliderRow(QStringLiteral("patternOverlay.scale"), 1, 1000,
                                            QStringLiteral("%")));
    QCheckBox* link = check(QStringLiteral("patternOverlay.link"), tr("Link with Layer"));
    bindCheck(link, QStringLiteral("patternOverlay.link"));
    pattern->addRow(QString(), link);
    pattern->addRow(QString(), snapPatternButton(QStringLiteral("patternOverlay")));
    return page.done();
}

} // namespace pictura
