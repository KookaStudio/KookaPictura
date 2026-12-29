#include <QtGui/QStandardItemModel>
// The options bars of the tools ported from photorust's healing and paint
// families: Red Eye, Color Replacement, and Mixer Brush. Part of OptionsBar;
// split from options_bar.cpp along the page seam.

#include "options_bar.h"
#include <QtCore/QCoreApplication>

#include "api/document_bridge.h"
#include "api/paint_bridge.h"
#include "canvas_preferences.h"
#include "color_picker_dialog.h"
#include "dialogs.h"
#include "icons.h"
#include "paint_tip.h"
#include "panels/brush_preset_picker.h"
#include "panels/numeric_field.h"

#include <QtCore/QEvent>
#include <QtCore/QSignalBlocker>
#include <QtGui/QAction>
#include <QtGui/QColor>
#include <QtGui/QIcon>
#include <QtGui/QPainter>
#include <QtGui/QPixmap>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QMenu>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QToolButton>

#include <array>

namespace pictura {

namespace {

// photorust's Wet / Load / Mix combinations; the spec leaves CS6's exact
// preset values open (docs/03-tools/mixer-brush.md, Open questions).
struct MixerPreset {
    const char* name;
    int wet;
    int load;
    int mix;
};

constexpr std::array<MixerPreset, 8> kMixerPresets = {{
    {"Dry", 0, 50, 0},
    {"Dry, Light Load", 0, 1, 0},
    {"Moist, Light Mix", 20, 50, 5},
    {"Moist, Heavy Mix", 20, 50, 60},
    {"Wet, Light Mix", 50, 50, 5},
    {"Wet, Heavy Mix", 50, 50, 60},
    {"Very Wet, Light Mix", 80, 80, 5},
    {"Very Wet, Heavy Mix", 80, 80, 60},
}};

// The load swatch: the brush's paint over a checkerboard, so a clean brush
// (transparent) reads differently from one loaded with white.
QIcon reservoirIcon(const QColor& paint)
{
    QPixmap swatch(20, 20);
    QPainter painter(&swatch);
    for (int y = 0; y < 20; y += 5) {
        for (int x = 0; x < 20; x += 5) {
            painter.fillRect(x, y, 5, 5, ((x + y) / 5) % 2 ? Qt::white : QColor(0xcc, 0xcc, 0xcc));
        }
    }
    painter.fillRect(swatch.rect(), paint);
    painter.setPen(QColor(0x1a, 0x1a, 0x1a));
    painter.drawRect(0, 0, 19, 19);
    return QIcon(swatch);
}

QComboBox* addCombo(QHBoxLayout* layout, QWidget* page, const QString& label,
                    const QString& name, std::initializer_list<const char*> items)
{
    layout->addWidget(new QLabel(label, page));
    auto* combo = new QComboBox(page);
    combo->setObjectName(name);
    for (const char* item : items) {
        combo->addItem(QString::fromLatin1(item));
    }
    layout->addWidget(combo);
    return combo;
}

// The engine's CS6 paint-mode list, filtered to what a document of `depthBits`
// offers. The mode index rides in the item data so filtering never renumbers
// the options; an unavailable stored mode falls back to Color, then Normal.
void populateColorReplacementModes(QComboBox* combo, int mode, int depthBits)
{
    const QSignalBlocker blocker(combo);
    combo->clear();
    for (int index = 0; index < color_replacement_mode_count(); ++index) {
        if (color_replacement_mode_allowed(index, depthBits)) {
            combo->addItem(color_replacement_mode_name(index), index);
        }
    }
    int current = combo->findData(mode);
    if (current < 0) {
        current = combo->findData(23);
    }
    if (current < 0 && combo->count() > 0) {
        current = 0;
    }
    combo->setCurrentIndex(current);
}

} // namespace

// The brush Size and Hardness, shared with the paint tools through the same
// controller fields.
// CS6's brush tip button: the tip with its size beside it; a click opens the
// Brush Preset picker (Size, Hardness, and the preset grid).
void OptionsBar::addBrushTipFields(QHBoxLayout* layout, QWidget* page)
{
    auto* button = new QToolButton(page);
    button->setObjectName(QStringLiteral("optionsBrushTip"));
    button->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
    button->setIconSize(QSize(16, 16));
    button->setAutoRaise(true);
    button->setToolTip(QCoreApplication::translate("PicturaUi", "Click to open the Brush Preset picker"));
    layout->addWidget(button);
    if (!controller_) {
        return;
    }
    const auto refresh = [this, button] {
        button->setText(QString::number(paint_->size()));
        button->setIcon(QIcon(BrushPresetPicker::tipIcon(paintTip(*paint_), 16)));
    };
    refresh();
    brushTipRefreshers_.push_back(refresh);
    connect(controller_, &ToolController::brushSizeChanged, button, refresh);
    connect(controller_, &ToolController::brushTipChanged, button, refresh);
    connect(button, &QToolButton::clicked, this,
            [this, button] { brushPicker()->popUpUnder(button); });
}

void OptionsBar::changeEvent(QEvent* event)
{
    QToolBar::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
        for (const auto& refresh : brushTipRefreshers_) {
            refresh();
        }
    }
}

BrushPresetPicker* OptionsBar::brushPicker()
{
    if (!brushPicker_) {
        // Parent to the main window, not the bar: the picker is a non-grabbing
        // overlay that opens over the canvas, far outside the bar's rect.
        brushPicker_ = new BrushPresetPicker(controller_, window());
    }
    return brushPicker_;
}

// CS6's Red Eye bar: Pupil Size and Darken Amount (both 1-100 %, default 50).
QWidget* OptionsBar::buildRedEyePage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));

    auto addField = [&](const QString& label, const QString& name, int value,
                        std::function<void(int)> setter) {
        auto* field = new NumericField(
            label, numericConfig(1, 100, 1, 0, QStringLiteral("%"), true, name), page);
        field->setValue(value);
        layout->addWidget(field);
        if (controller_) {
            connect(field, &NumericField::valueChanged, this,
                    [setter](double v) { setter(qRound(v)); });
        }
    };
    addField(QCoreApplication::translate("PicturaUi", "Pupil Size:"), QStringLiteral("optionsRedEyePupil"),
             controller_ ? redEye_->get().pupil : 50, [this](int v) {
                 RedEyeOptions o = redEye_->get();
                 o.pupil = v;
                 redEye_->set(o);
             });
    addField(QCoreApplication::translate("PicturaUi", "Darken Amount:"), QStringLiteral("optionsRedEyeDarken"),
             controller_ ? redEye_->get().darken : 50, [this](int v) {
                 RedEyeOptions o = redEye_->get();
                 o.darken = v;
                 redEye_->set(o);
             });

    layout->addStretch(1);
    return page;
}

// CS6's Color Replacement bar: the brush tip, Mode, Sampling, Limits,
// Tolerance, and Anti-alias.
QWidget* OptionsBar::buildColorReplacementPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));
    addBrushTipFields(layout, page);

    const ColorReplaceOptions initial = controller_ ? colorReplace_->get()
                                                    : ColorReplaceOptions{};
    // Each control edits one field of the controller's options.
    const auto update = [this](auto edit) {
        if (controller_) {
            ColorReplaceOptions o = colorReplace_->get();
            edit(o);
            colorReplace_->set(o);
        }
    };

    auto* mode = addCombo(layout, page, QCoreApplication::translate("PicturaUi", "Mode:"),
                          QStringLiteral("optionsColorReplaceMode"), {});
    colorReplaceMode_ = mode;
    populateColorReplacementModes(mode, initial.mode, 8);
    connect(mode, &QComboBox::currentIndexChanged, this, [update, mode](int) {
        update([mode](ColorReplaceOptions& o) { o.mode = mode->currentData().toInt(); });
    });

    auto* sampling = addCombo(layout, page, QCoreApplication::translate("PicturaUi", "Sampling:"),
                              QStringLiteral("optionsColorReplaceSampling"),
                              {"Continuous", "Once", "Background Swatch"});
    sampling->setCurrentIndex(initial.sampling);
    connect(sampling, &QComboBox::currentIndexChanged, this,
            [update](int i) { update([i](ColorReplaceOptions& o) { o.sampling = i; }); });

    auto* limits = addCombo(layout, page, QCoreApplication::translate("PicturaUi", "Limits:"),
                            QStringLiteral("optionsColorReplaceLimits"),
                            {"Discontiguous", "Contiguous", "Find Edges"});
    limits->setCurrentIndex(initial.limits);
    connect(limits, &QComboBox::currentIndexChanged, this,
            [update](int i) { update([i](ColorReplaceOptions& o) { o.limits = i; }); });

    auto* tolerance = new NumericField(
        QCoreApplication::translate("PicturaUi", "Tolerance:"),
        numericConfig(0, 100, 1, 0, QStringLiteral("%"), true,
                      QStringLiteral("optionsColorReplaceTolerance")),
        page);
    tolerance->setValue(initial.tolerance);
    layout->addWidget(tolerance);
    connect(tolerance, &NumericField::valueChanged, this, [update](double v) {
        update([v](ColorReplaceOptions& o) { o.tolerance = qRound(v); });
    });

    auto* antialias = new QCheckBox(QCoreApplication::translate("PicturaUi", "Anti-alias"), page);
    antialias->setObjectName(QStringLiteral("optionsColorReplaceAntialias"));
    antialias->setChecked(initial.antialias);
    layout->addWidget(antialias);
    connect(antialias, &QCheckBox::toggled, this,
            [update](bool on) { update([on](ColorReplaceOptions& o) { o.antialias = on; }); });

    layout->addStretch(1);
    return page;
}

void OptionsBar::refreshDocumentFacts()
{
    refreshSliceAvailability();
    if (typePixelsPerUnit() != shownTypePixelsPerUnit_ || typeUnitSuffix() != shownTypeUnit_) {
        shownTypePixelsPerUnit_ = typePixelsPerUnit();
        shownTypeUnit_ = typeUnitSuffix();
        emit typeUnitChanged();
    }
    PictureView* view = controller_ ? controller_->view() : nullptr;
    const int depth = view && view->has_document() ? image_depth_bits(*view) : 8;
    if (depth == colorReplaceDepth_) {
        return;
    }
    colorReplaceDepth_ = depth;
    for (const auto& name : {QStringLiteral("optionsBrushMode"), QStringLiteral("optionsGradientMode")}) {
        for (auto* combo : findChildren<QComboBox*>(name)) {
            auto* model = qobject_cast<QStandardItemModel*>(combo->model());
            if (!model) {
                continue;
            }
            for (int i = 0; i < combo->count(); ++i) {
                const QString mode = combo->itemData(i).toString();
                if (auto* item = model->item(i)) {
                    item->setEnabled(depth != 32 || (mode != QStringLiteral("behind") && mode != QStringLiteral("clear")));
                }
            }
        }
    }
    if (!colorReplaceMode_ || !colorReplace_) {
        return;
    }
    ColorReplaceOptions options = colorReplace_->get();
    populateColorReplacementModes(colorReplaceMode_, options.mode, depth);
    const int mode = colorReplaceMode_->currentData().toInt();
    if (mode != options.mode) {
        options.mode = mode;
        colorReplace_->set(options);
    }
}

QWidget* OptionsBar::buildMixerBrushPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));
    addBrushTipFields(layout, page);

    auto* brushSettings = new QToolButton(page);
    brushSettings->setObjectName(QStringLiteral("optionsMixerBrushSettings"));
    brushSettings->setIcon(icon(QStringLiteral("options.brushSettings")));
    brushSettings->setIconSize(QSize(20, 20));
    brushSettings->setToolTip(QCoreApplication::translate("PicturaUi", "Brush settings"));
    brushSettings->setAccessibleName(brushSettings->toolTip());
    brushSettings->setAutoRaise(true);
    layout->addWidget(brushSettings);
    connect(brushSettings, &QToolButton::clicked, this,
            [this] { emit panelPresentationToggleRequested(QStringLiteral("brushPanel")); });

    auto* loadControls = new QWidget(page);
    loadControls->setObjectName(QStringLiteral("optionsMixerLoadControls"));
    auto* loadLayout = new QHBoxLayout(loadControls);
    loadLayout->setContentsMargins(0, 0, 0, 0);
    loadLayout->setSpacing(0);
    auto* load = new QToolButton(loadControls);
    load->setObjectName(QStringLiteral("optionsMixerLoad"));
    load->setAutoRaise(true);
    load->setIconSize(QSize(20, 20));
    load->setToolTip(QCoreApplication::translate("PicturaUi", "Current brush load"));
    load->setAccessibleName(load->toolTip());
    auto* loadDrop = new QToolButton(loadControls);
    loadDrop->setObjectName(QStringLiteral("optionsMixerLoadMenuButton"));
    loadDrop->setIcon(icon(QStringLiteral("chevron.down")));
    loadDrop->setIconSize(QSize(10, 10));
    loadDrop->setAutoRaise(true);
    loadDrop->setToolTip(QCoreApplication::translate("PicturaUi", "Brush load commands"));
    loadDrop->setAccessibleName(loadDrop->toolTip());
    auto* loadMenu = new QMenu(loadDrop);
    loadMenu->setObjectName(QStringLiteral("optionsMixerLoadMenu"));
    QAction* loadBrush = loadMenu->addAction(QCoreApplication::translate("PicturaUi", "Load Brush"));
    loadBrush->setObjectName(QStringLiteral("optionsMixerLoadBrush"));
    QAction* cleanBrush = loadMenu->addAction(QCoreApplication::translate("PicturaUi", "Clean Brush"));
    cleanBrush->setObjectName(QStringLiteral("optionsMixerCleanBrush"));
    QAction* solidLoad = loadMenu->addAction(QCoreApplication::translate("PicturaUi", "Load Solid Colors Only"));
    solidLoad->setObjectName(QStringLiteral("optionsMixerSolidLoad"));
    solidLoad->setCheckable(true);
    connect(loadDrop, &QToolButton::clicked, loadMenu, [loadDrop, loadMenu] {
        loadMenu->popup(loadDrop->mapToGlobal(QPoint(0, loadDrop->height())));
    });
    loadLayout->addWidget(load);
    loadLayout->addWidget(loadDrop);
    layout->addWidget(loadControls);

    const MixerOptions initial = controller_ ? mixer_->get() : MixerOptions{};
    solidLoad->setChecked(initial.solidLoad);
    const auto update = [this](auto edit) {
        if (controller_) {
            MixerOptions o = mixer_->get();
            edit(o);
            mixer_->set(o);
        }
    };
    connect(solidLoad, &QAction::toggled, this,
            [update](bool on) { update([on](MixerOptions& o) { o.solidLoad = on; }); });
    const auto setReservoir = [this](const QColor& color) {
        MixerOptions o = mixer_->get();
        o.reservoir = color;
        o.sampledLoad = QImage();
        mixer_->set(o);
    };

    auto addToggle = [&](const QString& iconId, const QString& name, const QString& tip, bool on) {
        auto* button = new QToolButton(page);
        button->setObjectName(name);
        button->setIcon(icon(iconId));
        button->setIconSize(QSize(20, 20));
        button->setToolTip(tip);
        button->setAccessibleName(tip);
        button->setCheckable(true);
        button->setAutoRaise(true);
        button->setChecked(on);
        layout->addWidget(button);
        return button;
    };
    auto* autoLoad = addToggle(QStringLiteral("options.mixerLoad"), QStringLiteral("optionsMixerAutoLoad"),
                               QCoreApplication::translate("PicturaUi", "Load the brush after each stroke"),
                               initial.loadAfterStroke);
    auto* autoClean = addToggle(QStringLiteral("options.mixerClean"), QStringLiteral("optionsMixerAutoClean"),
                                QCoreApplication::translate("PicturaUi", "Clean the brush after each stroke"),
                                initial.cleanAfterStroke);
    connect(autoLoad, &QToolButton::toggled, this,
            [update](bool on) { update([on](MixerOptions& o) { o.loadAfterStroke = on; }); });
    connect(autoClean, &QToolButton::toggled, this,
            [update](bool on) { update([on](MixerOptions& o) { o.cleanAfterStroke = on; }); });

    auto* preset = new QComboBox(page);
    preset->setObjectName(QStringLiteral("optionsMixerPreset"));
    preset->setToolTip(QCoreApplication::translate("PicturaUi", "Useful mixing brush combinations"));
    preset->addItem(QCoreApplication::translate("PicturaUi", "Custom"));
    for (const MixerPreset& p : kMixerPresets) {
        preset->addItem(QString::fromLatin1(p.name));
    }
    layout->addWidget(preset);

    struct Field {
        const char* label;
        const char* name;
        int MixerOptions::*member;
    };
    const Field fields[] = {
        {"Wet:", "optionsMixerWet", &MixerOptions::wet},
        {"Load:", "optionsMixerLoadAmount", &MixerOptions::load},
        {"Mix:", "optionsMixerMix", &MixerOptions::mix},
        {"Flow:", "optionsMixerFlow", &MixerOptions::flow},
    };
    std::array<NumericField*, 4> spins{};
    for (size_t i = 0; i < spins.size(); ++i) {
        const Field& f = fields[i];
        spins[i] = new NumericField(QString::fromLatin1(f.label),
                                    numericConfig(0, 100, 1, 0, QStringLiteral("%"), true,
                                                  QString::fromLatin1(f.name)),
                                    page);
        spins[i]->setValue(initial.*(f.member));
        layout->addWidget(spins[i]);
    }

    auto* airbrush = addAirbrushToggle(layout, page, QStringLiteral("optionsMixerAirbrush"),
                                      controller_ && paint_->airbrush(), [this](bool on) {
        if (controller_) {
            paint_->setAirbrush(on);
        }
    });
    airbrush->setAccessibleName(airbrush->toolTip());

    auto* angleField = new NumericField(
        QCoreApplication::translate("PicturaUi", "Angle:"),
        numericConfig(-180, 180, 1, 0, QStringLiteral("°"), true,
                      QStringLiteral("optionsMixerAngle")),
        page);
    angleField->setValue(controller_ ? paint_->tipAngle() : 0);
    layout->addWidget(angleField);
    auto* roundnessField = new NumericField(
        QCoreApplication::translate("PicturaUi", "Roundness:"),
        numericConfig(0, 100, 1, 0, QStringLiteral("%"), true,
                      QStringLiteral("optionsMixerRoundness")),
        page);
    roundnessField->setValue(controller_ ? paint_->roundness() : 100);
    layout->addWidget(roundnessField);
    if (controller_) {
        connect(angleField, &NumericField::valueChanged, this,
                [this](double v) { paint_->setTipAngle(qRound(v)); });
        connect(roundnessField, &NumericField::valueChanged, this,
                [this](double v) { paint_->setRoundness(qRound(v)); });
        const auto syncTip = [this, angleField, roundnessField] {
            const QSignalBlocker blockAngle(angleField);
            const QSignalBlocker blockRoundness(roundnessField);
            angleField->setValue(paint_->tipAngle());
            roundnessField->setValue(paint_->roundness());
        };
        connect(controller_, &ToolController::brushTipChanged, page, syncTip);
    }

    auto* sampleAll = new QCheckBox(QCoreApplication::translate("PicturaUi", "Sample All Layers"), page);
    sampleAll->setObjectName(QStringLiteral("optionsMixerSampleAll"));
    sampleAll->setToolTip(QCoreApplication::translate("PicturaUi", "Pick up colour from all visible layers"));
    sampleAll->setChecked(initial.sampleAllLayers);
    layout->addWidget(sampleAll);

    auto* pressureSize = addToggle(
        QStringLiteral("options.pressureSize"), QStringLiteral("optionsMixerPressureSize"),
        QCoreApplication::translate("PicturaUi", "Always use Pressure for Size. When off, Brush Preset controls "
                       "pressure"),
        controller_ && paint_->pressureSize());
    connect(pressureSize, &QToolButton::toggled, this, [this](bool on) {
        if (controller_) {
            paint_->setPressureSize(on);
        }
    });
    connect(sampleAll, &QCheckBox::toggled, this,
            [update](bool on) { update([on](MixerOptions& o) { o.sampleAllLayers = on; }); });

    // Load and Mix do nothing on a dry canvas: a dry brush neither runs out nor
    // mixes, so they grey out rather than look effective.
    const auto followWet = [spins](int wet) {
        spins[1]->setEnabled(wet > 0);
        spins[2]->setEnabled(wet > 0);
    };
    // The preset menu shows the preset matching Wet/Load/Mix, else Custom.
    const auto syncPreset = [preset](const MixerOptions& o) {
        int match = 0;
        for (size_t i = 0; i < kMixerPresets.size(); ++i) {
            const MixerPreset& p = kMixerPresets[i];
            if (p.wet == o.wet && p.load == o.load && p.mix == o.mix) {
                match = int(i) + 1;
                break;
            }
        }
        const QSignalBlocker block(preset);
        preset->setCurrentIndex(match);
    };
    followWet(initial.wet);
    syncPreset(initial);

    for (size_t i = 0; i < spins.size(); ++i) {
        int MixerOptions::*member = fields[i].member;
        connect(spins[i], &NumericField::valueChanged, this,
                [this, update, member, followWet, syncPreset](double v) {
                    update([member, v](MixerOptions& o) { o.*member = qRound(v); });
                    if (controller_) {
                        followWet(mixer_->get().wet);
                        syncPreset(mixer_->get());
                    }
                });
    }
    connect(preset, &QComboBox::activated, this, [this, update, spins, followWet](int index) {
        if (index < 1 || !controller_) {
            return;
        }
        const MixerPreset& p = kMixerPresets[size_t(index - 1)];
        update([&p](MixerOptions& o) {
            o.wet = p.wet;
            o.load = p.load;
            o.mix = p.mix;
        });
        spins[0]->setValue(p.wet);
        spins[1]->setValue(p.load);
        spins[2]->setValue(p.mix);
        followWet(p.wet);
    });

    if (controller_) {
        connect(controller_, &ToolController::paintSettingsChanged, page,
                [this, airbrush, pressureSize] {
            const QSignalBlocker blockAirbrush(airbrush);
            const QSignalBlocker blockPressure(pressureSize);
            airbrush->setChecked(paint_->airbrush());
            pressureSize->setChecked(paint_->pressureSize());
        });
        connect(controller_, &ToolController::mixerReservoirChanged, page,
                [this, spins, followWet, syncPreset, autoLoad, autoClean, sampleAll, solidLoad](const QColor&) {
            const MixerOptions o = mixer_->get();
            const std::array<int, 4> values = {o.wet, o.load, o.mix, o.flow};
            for (size_t i = 0; i < spins.size(); ++i) {
                const QSignalBlocker blocker(spins[i]);
                spins[i]->setValue(values[i]);
            }
            followWet(o.wet);
            syncPreset(o);
            const QSignalBlocker blockLoad(autoLoad);
            const QSignalBlocker blockClean(autoClean);
            const QSignalBlocker blockSample(sampleAll);
            const QSignalBlocker blockSolid(solidLoad);
            autoLoad->setChecked(o.loadAfterStroke);
            autoClean->setChecked(o.cleanAfterStroke);
            sampleAll->setChecked(o.sampleAllLayers);
            solidLoad->setChecked(o.solidLoad);
        });
        load->setIcon(reservoirIcon(mixer_->get().reservoir));
        connect(controller_, &ToolController::mixerReservoirChanged, load,
                [load](const QColor& paint) { load->setIcon(reservoirIcon(paint)); });
        connect(load, &QToolButton::clicked, this, [this, setReservoir] {
            QWidget* owner = window();
            ColorPickerDialog picker(mixer_->get().reservoir, owner,
                QCoreApplication::translate("PicturaUi", "Mixer Brush Color"),
                ColorPickerDialog::defaultSwatchGrid());
            const QPointer<ToolController> tools(controller_);
            picker.sampleCanvas(tools, [tools](const QPoint& pos) -> QColor {
                PictureView* view = tools ? tools->view() : nullptr;
                const quint32 argb = view ? view->sample_argb(pos.x(), pos.y()) : 0;
                return argb ? QColor::fromRgb(argb) : QColor();
            }, true);
            if (runDialog(picker, owner) == QDialog::Accepted) {
                setReservoir(picker.selectedColor());
            }
        });
        connect(loadBrush, &QAction::triggered, this,
                [this, setReservoir] { setReservoir(controller_->foreground()); });
        connect(cleanBrush, &QAction::triggered, this,
                [this, setReservoir] { setReservoir(QColor(Qt::transparent)); });
    }

    layout->addStretch(1);
    return page;
}

// CS6's Brush and Pencil bar: the tip, Opacity, Flow, Mode, and the Brush's
// Airbrush toggle; the Pencil adds Auto Erase. The tip, Opacity, Flow, Mode,
// and Airbrush live in the shared PaintOptions, so a preset and `Shift+Alt+P`
// are mirrored back into the bar.
QWidget* OptionsBar::buildPaintPage(ToolId id)
{
    auto* page = new QWidget(stack_);
    auto* layout = new QHBoxLayout(page);
    layout->setContentsMargins(4, 2, 4, 2);
    layout->addWidget(toolButton(id, page));

    addBrushTipFields(layout, page);
    auto addField = [&](const QString& label, const QString& name, const QString& suffix, int lo,
                        int hi, int value, std::function<void(int)> setter) {
        auto* field =
            new NumericField(label, numericConfig(lo, hi, 1, 0, suffix, true, name), page);
        field->setValue(value);
        layout->addWidget(field);
        if (controller_) {
            connect(field, &NumericField::valueChanged, this,
                    [setter](double v) { setter(qRound(v)); });
        }
        return field;
    };
    auto addPressure = [&](const QString& name, const QString& iconId, const QString& tip,
                           bool on, std::function<void(bool)> setter) {
        auto* button = new QToolButton(page);
        button->setObjectName(name);
        button->setIcon(pictura::icon(iconId));
        button->setIconSize(QSize(20, 20));
        button->setToolTip(tip);
        button->setCheckable(true);
        button->setChecked(on);
        button->setAutoRaise(true);
        layout->addWidget(button);
        connect(button, &QToolButton::toggled, this, std::move(setter));
        return button;
    };

    NumericField* opacityField =
        addField(QCoreApplication::translate("PicturaUi", "Opacity"), QStringLiteral("optionsBrushOpacity"),
                 QStringLiteral("%"), 0, 100, controller_ ? paint_->opacity() : 100,
                 [this](int v) { paint_->setOpacity(v); });
    // CS6 puts Always use Pressure for Opacity right after the Opacity field.
    QToolButton* pressureOpacity = addPressure(
        QStringLiteral("optionsBrushPressureOpacity"), QStringLiteral("options.pressureOpacity"),
        QCoreApplication::translate("PicturaUi", "Always use Pressure for Opacity. When off, Brush Preset controls "
                       "pressure"),
        controller_ ? paint_->pressureOpacity() : false, [this](bool on) {
            if (controller_) {
                paint_->setPressureOpacity(on);
            }
        });
    NumericField* flowField =
        addField(QCoreApplication::translate("PicturaUi", "Flow"), QStringLiteral("optionsBrushFlow"), QStringLiteral("%"), 0,
                 100, controller_ ? paint_->flow() : 100, [this](int v) { paint_->setFlow(v); });

    layout->addWidget(new QLabel(QCoreApplication::translate("PicturaUi", "Mode"), page));
    auto* combo = new QComboBox(page);
    combo->setObjectName(QStringLiteral("optionsBrushMode"));
    combo->addItem(QCoreApplication::translate("PicturaUi", "Normal"), QStringLiteral("normal"));
    combo->addItem(QCoreApplication::translate("PicturaUi", "Dissolve"), QStringLiteral("dissolve"));
    combo->addItem(QCoreApplication::translate("PicturaUi", "Behind"), QStringLiteral("behind"));
    combo->addItem(QCoreApplication::translate("PicturaUi", "Clear"), QStringLiteral("clear"));
    combo->addItem(QCoreApplication::translate("PicturaUi", "Multiply"), QStringLiteral("multiply"));
    if (controller_) {
        const int modeIndex = combo->findData(paint_->mode());
        if (modeIndex >= 0) {
            combo->setCurrentIndex(modeIndex);
        }
        connect(combo, &QComboBox::currentIndexChanged, this, [this, combo](int) {
            paint_->setMode(combo->currentData().toString());
        });
    }
    layout->addWidget(combo);

    // The Brush's Airbrush option (the Brush panel's Build-up row is the same
    // flag); the Pencil has no Airbrush option.
    QToolButton* airbrush = nullptr;
    QToolButton* pressureSize = nullptr;
    if (id == ToolId::Brush) {
        airbrush = addAirbrushToggle(layout, page, QStringLiteral("optionsBrushAirbrush"),
                                     controller_ ? paint_->airbrush() : false, [this](bool on) {
                                         if (controller_) {
                                             paint_->setAirbrush(on);
                                         }
                                     });
        // CS6 puts Always use Pressure for Size at the far right, after Airbrush.
        pressureSize = addPressure(
            QStringLiteral("optionsBrushPressureSize"), QStringLiteral("options.pressureSize"),
            QCoreApplication::translate("PicturaUi", "Always use Pressure for Size. When off, Brush Preset controls "
                           "pressure"),
            controller_ ? paint_->pressureSize() : false, [this](bool on) {
                if (controller_) {
                    paint_->setPressureSize(on);
                }
            });
    }

    if (controller_) {
        // A preset writes Opacity, Flow, and Mode straight into the shared
        // options, and `Shift+Alt+P` writes Airbrush; mirror them back into the
        // bar so it never shows stale values (the issue #731 airbrush must read
        // Flow 50).
        auto syncSettings = [this, opacityField, flowField, combo, airbrush, pressureSize,
                             pressureOpacity]() {
            opacityField->setValue(paint_->opacity());
            flowField->setValue(paint_->flow());
            const int index = combo->findData(paint_->mode());
            if (index >= 0) {
                const QSignalBlocker blocker(combo);
                combo->setCurrentIndex(index);
            }
            if (airbrush) {
                const QSignalBlocker blocker(airbrush);
                airbrush->setChecked(paint_->airbrush());
            }
            if (pressureSize) {
                const QSignalBlocker blocker(pressureSize);
                pressureSize->setChecked(paint_->pressureSize());
            }
            if (pressureOpacity) {
                const QSignalBlocker blocker(pressureOpacity);
                pressureOpacity->setChecked(paint_->pressureOpacity());
            }
        };
        connect(controller_, &ToolController::paintSettingsChanged, this, syncSettings);
    }

    if (id == ToolId::Pencil) {
        auto* check = new QCheckBox(QCoreApplication::translate("PicturaUi", "Auto Erase"), page);
        if (controller_) {
            check->setChecked(paint_->autoErase());
            connect(check, &QCheckBox::toggled, this,
                    [this](bool on) { paint_->setAutoErase(on); });
        }
        layout->addWidget(check);
    }

    layout->addStretch(1);
    return page;
}

} // namespace pictura
