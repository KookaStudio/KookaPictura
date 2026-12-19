#include "brush_preset_picker.h"
#include "preset_store.h"

#include "../icons.h"
#include "../paint_tip.h"
#include "../theme.h"
#include "../tools.h"
#include "jump_slider.h"

#include "api/paint_bridge.h"

#include <QtCore/QEvent>
#include <QtCore/QString>
#include <QtGui/QHideEvent>
#include <QtGui/QImage>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QShowEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iterator>

namespace pictura {

namespace brush_size_scale {

namespace {
constexpr int kHalf = kSteps / 2;
constexpr double kKnee = 100.0;
constexpr double kMax = 5000.0;
} // namespace

int sizeAt(int position)
{
    const int p = std::clamp(position, 0, kSteps);
    if (p <= kHalf) {
        return 1 + qRound((kKnee - 1.0) * p / kHalf);
    }
    const double u = double(p - kHalf) / kHalf;
    return qRound(kKnee * std::pow(kMax / kKnee, u));
}

int positionOf(int size)
{
    const double s = std::clamp(size, 1, int(kMax));
    if (s <= kKnee) {
        return qRound((s - 1.0) * kHalf / (kKnee - 1.0));
    }
    return kHalf + qRound(kHalf * std::log(s / kKnee) / std::log(kMax / kKnee));
}

} // namespace brush_size_scale

namespace {

constexpr int kCell = 32;

// One entry of the default set: size, hardness, roundness %, angle°, scatter %,
// count, size / angle° / roundness jitter, spacing %, whether the tip preview
// model is a pen nib, the grain %, whether the edge is aliased, and optional
// paint settings (foreground colour, Mode, Opacity, Flow), and Wet Edges. A
// null colour / negative setting is left as the user has it, which keeps the
// CS6 presets tip-only.
struct Preset {
    const char* name;
    int size;
    int hardness;
    int roundness;
    int angle;
    int scatter;
    int count;
    int sizeJitter;
    int angleJitter;
    int roundnessJitter;
    int spacing;
    bool penTip = false;
    int grain = 0;
    bool aliased = false;
    const char* color = nullptr;
    const char* mode = nullptr;
    int opacity = -1;
    int flow = -1;
    bool wetEdges = false;
    bool bristle = false;
    int bristleShape = 0;
    int bristleDensity = 50;
    int bristleLength = 50;
    int bristleThickness = 50;
    int bristleStiffness = 50;
};

// CS6's default brush set in its order, one family per run. The numbers under
// CS6's thumbnails are the diameters; the sampled tips are approximated.
// Ported from photorust's shell/src/panels/BrushPresetPicker.cpp.
const Preset kPresets[] = {
    {"Soft Round 5", 5, 0, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Soft Round 9", 9, 0, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Soft Round 13", 13, 0, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Soft Round 17", 17, 0, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Soft Round 21", 21, 0, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Soft Round 27", 27, 0, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Hard Round 1", 1, 100, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Hard Round 3", 3, 100, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Hard Round 5", 5, 100, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Hard Round 9", 9, 100, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Hard Round 13", 13, 100, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Hard Round 19", 19, 100, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Flat 14", 14, 90, 20, 0, 0, 1, 0, 0, 0, 15},
    {"Flat Angled 25", 25, 90, 22, 45, 0, 1, 0, 0, 0, 15},
    {"Flat Angled 50", 50, 90, 20, 135, 0, 1, 0, 0, 0, 15},
    {"Chisel 25", 25, 85, 30, -45, 0, 1, 0, 0, 0, 15},
    {"Chisel 36", 36, 85, 25, 20, 0, 1, 0, 0, 0, 15},
    {"Chisel Hard 30", 30, 100, 18, -60, 0, 1, 0, 0, 0, 12},
    {"Charcoal 9", 9, 70, 60, 40, 25, 2, 40, 25, 25, 20},
    {"Chalk 23", 23, 60, 55, 20, 30, 2, 45, 30, 30, 22},
    {"Chalk 36", 36, 55, 50, -30, 35, 3, 50, 35, 30, 25},
    {"Charcoal 46", 46, 50, 45, 15, 40, 3, 55, 40, 35, 25},
    {"Chalk 59", 59, 45, 50, -160, 40, 3, 55, 45, 35, 28},
    {"Charcoal 60", 60, 40, 40, 100, 45, 4, 60, 50, 40, 30},
    {"Spatter 14", 14, 85, 100, 0, 140, 6, 60, 0, 0, 40},
    {"Spatter 24", 24, 80, 100, 0, 150, 7, 65, 0, 0, 45},
    {"Spatter 27", 27, 80, 85, 0, 160, 8, 70, 90, 20, 45},
    {"Spatter 39", 39, 75, 100, 0, 170, 9, 70, 0, 0, 50},
    {"Spatter 45", 45, 70, 90, 0, 180, 10, 75, 90, 25, 55},
    {"Spatter 59", 59, 70, 100, 0, 190, 11, 75, 0, 0, 60},
    {"Star 33", 33, 90, 22, 0, 60, 8, 45, 180, 30, 40},
    {"Star 74", 74, 85, 20, 0, 70, 10, 50, 180, 35, 45},
    {"Rough Round 42", 42, 60, 70, 0, 70, 5, 60, 90, 40, 35},
    {"Rough Round 55", 55, 55, 65, 0, 80, 6, 65, 90, 45, 38},
    {"Grass 63", 63, 85, 25, 90, 100, 8, 70, 45, 30, 45},
    {"Dune Grass 112", 112, 80, 22, 90, 120, 10, 75, 50, 35, 50},
    {"Dune Grass 134", 134, 80, 20, 90, 130, 11, 80, 55, 35, 55},
    {"Scattered Leaves 95", 95, 70, 55, 0, 110, 9, 70, 180, 40, 50},
    {"Soft Round 48", 48, 10, 100, 0, 0, 1, 0, 0, 0, 20},
    {"Soft Round 66", 66, 5, 100, 0, 0, 1, 0, 0, 0, 20},
    {"Soft Round 90", 90, 0, 100, 0, 0, 1, 0, 0, 0, 20},
    {"Hard Round 100", 100, 100, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Soft Round 200", 200, 0, 100, 0, 0, 1, 0, 0, 0, 25},
    {"Soft Round 300", 300, 0, 100, 0, 0, 1, 0, 0, 0, 25},
    // Bristle tips: no Photoshop preset data is available, so these are
    // approximations of the round and flat families (non-parity).
    {"Bristle Round 30", 30, 100, 100, 0, 0, 1, 0, 0, 0, 20, false, 0, false, nullptr,
     nullptr, -1, -1, false, true, 0, 55, 60, 40, 35},
    {"Bristle Flat 40", 40, 100, 100, 0, 0, 1, 0, 0, 0, 20, false, 0, false, nullptr,
     nullptr, -1, -1, false, true, 3, 60, 50, 45, 55},
    // Issue #731's four brushes. There is no Photoshop tip data to port, so
    // these are approximated from the owner's strokes (non-parity). Unlike the
    // CS6 set, each carries the default foreground, Mode, Opacity, and Flow
    // seen in the owner's screenshots. The airbrush's 25% spacing keeps its
    // 50% flow from building a solid core, matching the airy reference stroke.
    // Both pencils are fitted to the owner's pixel-grid screenshots. The 2B's
    // 8 px, 25% hardness tip at 25% spacing gives its ~7 px soft-shouldered
    // stroke, and the blue pencil's 4 px soft tip at 20% spacing its ~3.5 px
    // line (the 100% flow saturates overlapping dabs, so a larger or denser
    // tip turns flat-topped). The grain strengths (50% and 55%) leave roughly
    // 75% and 72% mean core coverage.
    // The oval is measured from the owner's pixel-grid screenshot: a hard
    // ellipse at half roundness tilted up-right (-50 in this engine's angle
    // sign), Wet Edges for the light core and darker rim, and 5% spacing so
    // the 50% flow builds a flat interior.
    {"2B Pencil", 8, 25, 100, 0, 0, 1, 20, 0, 0, 25, true, 50, false, "#47484a",
     "normal", 100, 100},
    {"Airbrush Soft Round 50% flow", 45, 0, 100, 0, 0, 1, 0, 0, 0, 25, false, 0, false,
     "#47484a", "normal", 100, 50},
    {"Non-Photo Blue Pencil", 4, 0, 100, 0, 0, 1, 0, 0, 0, 20, true, 55, false, "#73d6ff",
     "normal", 100, 100},
    {"Paintbrush Oval 45 pixels Multiply", 45, 100, 50, -50, 0, 1, 0, 0, 0, 5, false, 0,
     false, "#47484a", "multiply", 35, 50, true},
};

constexpr int kPresetCount = int(std::size(kPresets));
constexpr int kAdditionalCount = 4;

PaintTip tipOf(const Preset& p)
{
    return PaintTip{p.size,    p.hardness, p.roundness,  p.angle,       p.spacing,
                    p.scatter, p.count,    p.sizeJitter, p.angleJitter, p.roundnessJitter,
                    p.grain,   p.wetEdges, paintDynamics(BrushDynamics{}), p.bristle,
                    p.bristleShape, p.bristleDensity, p.bristleLength, p.bristleThickness,
                    p.bristleStiffness};
}

} // namespace

QPixmap BrushPresetPicker::tipIcon(const PaintTip& tip, int edge)
{
    const ::rust::Vec<std::uint8_t> rgba = brush_dab_preview(tip, edge);
    if (rgba.size() != static_cast<size_t>(edge) * edge * 4) {
        return QPixmap();
    }
    const QImage image(rgba.data(), edge, edge, edge * 4, QImage::Format_RGBA8888);
    QColor ink = Theme::tokenColor(QStringLiteral("icon"));
    if (!ink.isValid()) {
        ink = QApplication::palette().color(QPalette::WindowText);
    }
    return QPixmap::fromImage(brushPreviewInk(image.copy(), ink));
}

BrushPresetPicker::BrushPresetPicker(ToolController* controller, QWidget* parent)
    : QWidget(parent)
    , controller_(controller)
    , paint_(controller ? controller->optionsFor<PaintOptions>(ToolId::Brush) : nullptr)
{
    setObjectName(QStringLiteral("brushPresetPicker"));
    // An in-window overlay, not a Qt::Popup: a popup grabs the pointer, which
    // freezes the canvas brush ring and swallows the first press. The frame
    // styles this widget (QWidget#brushPresetPicker) as a floating panel.
    setAttribute(Qt::WA_StyledBackground, true);
    // Dismiss on an outside press or Escape while visible; installed for the
    // widget's lifetime, so `eventFilter` early-returns when hidden.
    qApp->installEventFilter(this);
    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(8, 8, 8, 8);
    outer->setSpacing(8);

    auto* top = new QGridLayout;
    top->setHorizontalSpacing(10);
    top->setVerticalSpacing(4);
    preview_ = new QLabel(this);
    preview_->setObjectName(QStringLiteral("brushPickerPreview"));
    preview_->setFixedSize(64, 64);
    preview_->setAlignment(Qt::AlignCenter);
    top->addWidget(preview_, 0, 0, 4, 1);

    const auto addRow = [&](int row, const QString& label, const QString& name, int max,
                            const QString& suffix, QSpinBox** value, QSlider** slider) {
        top->addWidget(new QLabel(label, this), row, 1);
        *value = new QSpinBox(this);
        (*value)->setObjectName(name);
        (*value)->setRange(name == QStringLiteral("brushPickerSize") ? 1 : 0, max);
        (*value)->setSuffix(suffix);
        (*value)->setFixedWidth(80);
        top->addWidget(*value, row, 2);
        *slider = new JumpSlider(Qt::Horizontal, this);
        (*slider)->setObjectName(name + QStringLiteral("Slider"));
        top->addWidget(*slider, row + 1, 1, 1, 2);
    };
    addRow(0, tr("Size:"), QStringLiteral("brushPickerSize"), 5000, QStringLiteral(" px"), &size_,
           &sizeSlider_);
    addRow(2, tr("Hardness:"), QStringLiteral("brushPickerHardness"), 100, QStringLiteral("%"),
           &hardness_, &hardnessSlider_);
    sizeSlider_->setRange(0, brush_size_scale::kSteps);
    hardnessSlider_->setRange(0, 100);
    top->setColumnStretch(1, 1);
    outer->addLayout(top);

    tipControls_ = new QWidget(this);
    auto* controls = new QGridLayout(tipControls_);
    controls->setContentsMargins(0, 0, 0, 0);
    const auto tipField = [&](int row, const QString& text, const QString& name, int min,
                              int max, const QString& suffix, void (PaintOptions::*setter)(int)) {
        auto* label = new QLabel(text, tipControls_);
        auto* field = new QSpinBox(tipControls_);
        field->setObjectName(name);
        field->setRange(min, max);
        field->setSuffix(suffix);
        label->setBuddy(field);
        controls->addWidget(label, row, 0);
        controls->addWidget(field, row, 1);
        connect(field, &QSpinBox::valueChanged, this, [this, setter](int value) {
            if (!updating_ && paint_) {
                (paint_->*setter)(value);
            }
        });
        return field;
    };
    spacing_ = tipField(0, tr("Spacing:"), QStringLiteral("brushPickerEraserSpacing"),
                        1, 1000, QStringLiteral("%"), &PaintOptions::setSpacing);
    angle_ = tipField(1, tr("Angle:"), QStringLiteral("brushPickerEraserAngle"),
                      -180, 180, QStringLiteral("°"), &PaintOptions::setTipAngle);
    roundness_ = tipField(2, tr("Roundness:"), QStringLiteral("brushPickerEraserRoundness"),
                          0, 100, QStringLiteral("%"), &PaintOptions::setRoundness);

    const QStringList choices{tr("Off"), tr("Pen Pressure"), tr("Stylus Wheel")};
    sizeControl_ = new QComboBox(tipControls_);
    sizeControl_->setObjectName(QStringLiteral("optionsBackgroundEraseSizeControl"));
    sizeControl_->addItems(choices);
    toleranceControl_ = new QComboBox(tipControls_);
    toleranceControl_->setObjectName(QStringLiteral("optionsBackgroundEraseToleranceControl"));
    toleranceControl_->addItems(choices);
    auto* sizeControlLabel = new QLabel(tr("Size Control:"), tipControls_);
    toleranceLabel_ = new QLabel(tr("Tolerance Control:"), tipControls_);
    sizeControlLabel->setBuddy(sizeControl_);
    toleranceLabel_->setBuddy(toleranceControl_);
    controls->addWidget(sizeControlLabel, 3, 0);
    controls->addWidget(sizeControl_, 3, 1);
    sizePressureWarning_ = new QLabel(tipControls_);
    sizePressureWarning_->setObjectName(QStringLiteral("brushPickerSizePressureWarning"));
    sizePressureWarning_->setToolTip(tr("Pen pressure is not available on this device"));
    sizePressureWarning_->setAccessibleName(sizePressureWarning_->toolTip());
    sizePressureWarning_->setAlignment(Qt::AlignCenter);
    sizePressureWarning_->hide();
    controls->addWidget(sizePressureWarning_, 3, 2);
    controls->addWidget(toleranceLabel_, 4, 0);
    controls->addWidget(toleranceControl_, 4, 1);
    outer->addWidget(tipControls_);
    connect(sizeControl_, &QComboBox::currentIndexChanged, this, [this](int value) {
        if (updating_) {
            return;
        }
        updateSizePressureWarning();
        if (!controller_) {
            return;
        }
        if (controller_->activeTool() == ToolId::MixerBrush && paint_) {
            BrushDynamics d = paint_->dynamics();
            d.sizeControl = value == 1 ? 2 : value == 2 ? 4 : 0;
            if (d.sizeControl != 0) {
                d.shapeEnabled = true;
            }
            paint_->setDynamics(d);
        } else {
            auto* group = controller_->optionsFor<BackgroundEraseGroup>(ToolId::BackgroundEraser);
            auto options = group->get();
            options.sizeControl = value;
            group->set(options);
        }
    });
    connect(toleranceControl_, &QComboBox::currentIndexChanged, this, [this](int value) {
        if (!updating_ && controller_) {
            auto* group = controller_->optionsFor<BackgroundEraseGroup>(ToolId::BackgroundEraser);
            auto options = group->get();
            options.toleranceControl = value;
            group->set(options);
        }
    });

    current_ = new QLabel(this);
    current_->setObjectName(QStringLiteral("brushPickerCurrent"));
    outer->addWidget(current_);

    grid_ = new QListWidget(this);
    grid_->setObjectName(QStringLiteral("brushPickerGrid"));
    grid_->setViewMode(QListView::IconMode);
    grid_->setMovement(QListView::Static);
    grid_->setResizeMode(QListView::Adjust);
    grid_->setUniformItemSizes(true);
    grid_->setIconSize(QSize(kCell, kCell));
    grid_->setGridSize(QSize(kCell + 6, kCell + 6));
    grid_->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    grid_->setFixedHeight(8 * (kCell + 6) + 8);
    grid_->setMinimumWidth(7 * (kCell + 6) + 24);
    buildGrid();
    outer->addWidget(grid_);

    const auto setSize = [this](int size) {
        if (!updating_ && paint_) {
            paint_->setSize(size);
        }
    };
    const auto setHardness = [this](int hardness) {
        if (!updating_ && paint_) {
            paint_->setHardness(hardness);
        }
    };
    connect(size_, &QSpinBox::valueChanged, this, setSize);
    connect(sizeSlider_, &QSlider::valueChanged, this,
            [setSize](int p) { setSize(brush_size_scale::sizeAt(p)); });
    connect(hardness_, &QSpinBox::valueChanged, this, setHardness);
    connect(hardnessSlider_, &QSlider::valueChanged, this, setHardness);
    connect(grid_, &QListWidget::itemClicked, this,
            [this](QListWidgetItem* item) { applyLibraryRow(item->data(Qt::UserRole).toInt()); });
    connect(&PresetStore::current(), &PresetStore::changed, this, [this](int type) {
        if (type == int(PresetType::Brushes)) { buildGrid(); }
    });
    if (controller_) {
        connect(controller_, &ToolController::brushSizeChanged, this, [this](int) { sync(); });
        connect(controller_, &ToolController::brushTipChanged, this, [this] { sync(); });
        connect(controller_, &ToolController::backgroundEraserOptionsChanged, this,
                [this] { sync(); });
        connect(controller_, &ToolController::activeToolChanged, this, [this] { sync(); });
    }
    connect(this, &BrushPresetPicker::opened, this, [this] {
        if (controller_) {
            controller_->setBrushPickerOpen(true);
        }
    });
    connect(this, &BrushPresetPicker::closed, this, [this] {
        if (controller_) {
            controller_->setBrushPickerOpen(false);
        }
    });
    sync();
}

int BrushPresetPicker::presetCount() const { return int(PresetStore::current().rows(PresetType::Brushes).size()); }

QStringList BrushPresetPicker::builtInNames()
{
    QStringList names;
    for (const auto& preset : kPresets) {
        names.push_back(QString::fromLatin1(preset.name));
    }
    return names;
}

int BrushPresetPicker::additionalPresetCount() { return kAdditionalCount; }

QString BrushPresetPicker::additionalPresetName(int index)
{
    if (index < 0 || index >= kAdditionalCount) {
        return QString();
    }
    return QString::fromLatin1(kPresets[kPresetCount - kAdditionalCount + index].name);
}

QPixmap BrushPresetPicker::additionalPresetIcon(int index, int edge)
{
    if (index < 0 || index >= kAdditionalCount) {
        return QPixmap();
    }
    return tipIcon(tipOf(kPresets[kPresetCount - kAdditionalCount + index]), edge);
}

void BrushPresetPicker::chooseAdditionalPreset(int index)
{
    if (index < 0 || index >= kAdditionalCount) {
        return;
    }
    applyPreset(kPresetCount - kAdditionalCount + index);
}

void BrushPresetPicker::choosePresetForTest(int index) { applyLibraryRow(index); }

void BrushPresetPicker::buildGrid()
{
    grid_->clear();
    const auto& rows = PresetStore::current().rows(PresetType::Brushes);
    for (int i = 0; i < rows.size(); ++i) {
        const auto& row = rows.at(i);
        const int index = row.values.value(QStringLiteral("index")).toInt(-1);
        if (index < 0 || index >= kPresetCount) {
            auto* item = new QListWidgetItem(QIcon(QPixmap::fromImage(row.preview)), QString(), grid_);
            item->setData(Qt::UserRole, i);
            item->setToolTip(row.name);
            continue;
        }
        const Preset& preset = kPresets[index];
        QPixmap cell(kCell, kCell);
        cell.fill(Qt::transparent);
        {
            QPainter painter(&cell);
            painter.drawPixmap(4, 0, tipIcon(tipOf(preset), kCell - 8));
            QFont small = painter.font();
            small.setPixelSize(8);
            painter.setFont(small);
            QColor label = Theme::tokenColor(QStringLiteral("content"));
            if (!label.isValid()) {
                label = palette().color(QPalette::WindowText);
            }
            painter.setPen(label);
            painter.drawText(QRect(0, kCell - 10, kCell, 10), Qt::AlignHCenter | Qt::AlignBottom,
                             QString::number(preset.size));
        }
        auto* item = new QListWidgetItem(QIcon(cell), QString(), grid_);
        item->setToolTip(row.name);
        item->setData(Qt::UserRole, i);
    }
}

void BrushPresetPicker::applyLibraryRow(int index)
{
    const auto& rows = PresetStore::current().rows(PresetType::Brushes);
    if (!paint_ || index < 0 || index >= rows.size()) { return; }
    const auto& row = rows.at(index);
    const auto values = row.values;
    const int builtIn = values.value(QStringLiteral("index")).toInt(-1);
    if (builtIn >= 0) {
        applyPreset(builtIn);
    } else {
        paint_->setSize(qRound(values.value(QStringLiteral("size")).toDouble(25)));
        paint_->setHardness(100);
        paint_->setRoundness(qRound(values.value(QStringLiteral("roundness")).toDouble(100)));
        paint_->setTipAngle(qRound(values.value(QStringLiteral("angle")).toDouble()));
        paint_->setSpacing(qRound(values.value(QStringLiteral("spacing")).toDouble(25)));
        paint_->setFlip(false, false);
        paint_->setGrain(0);
        paint_->setWetEdges(false);
        paint_->setBristleEnabled(false);
        paint_->setSampledPreset(row.native);
    }
    current_->setText(row.name);
    grid_->setCurrentRow(index);
}

void BrushPresetPicker::applyPreset(int index)
{
    if (!paint_ || index < 0 || index >= kPresetCount) {
        return;
    }
    const Preset& p = kPresets[index];
    paint_->setSampledPreset({});
    paint_->setSize(p.size);
    paint_->setHardness(p.hardness);
    paint_->setRoundness(p.roundness);
    paint_->setTipAngle(p.angle);
    paint_->setSpacing(p.spacing);
    paint_->setFlip(false, false);
    BrushDynamics dynamics = paint_->dynamics();
    if (!dynamics.lockScatter) {
        dynamics.scatter = p.scatter;
        dynamics.count = p.count;
        dynamics.scatterEnabled = p.scatter > 0 || p.count > 1;
    }
    if (!dynamics.lockShape) {
        dynamics.sizeJitter = p.sizeJitter;
        dynamics.angleJitter = p.angleJitter;
        dynamics.roundnessJitter = p.roundnessJitter;
        dynamics.shapeEnabled =
            p.sizeJitter > 0 || p.angleJitter > 0 || p.roundnessJitter > 0;
    }
    if (!dynamics.lockColor) {
        dynamics.colorEnabled = false;
        dynamics.applyPerTip = false;
        dynamics.fgBgJitter = 0;
        dynamics.fgBgControl = 0;
        dynamics.hueJitter = 0;
        dynamics.saturationJitter = 0;
        dynamics.brightnessJitter = 0;
        dynamics.purity = 0;
    }
    if (!dynamics.lockTransfer) {
        dynamics.transferEnabled = false;
        dynamics.opacityJitter = 0;
        dynamics.opacityControl = 0;
        dynamics.flowJitter = 0;
        dynamics.flowControl = 0;
    }
    // A preset carries no texture or second tip. Protect Texture keeps the
    // pattern and scale for the next textured brush.
    if (!dynamics.lockTexture) {
        const BrushDynamics fresh;
        const int pattern = dynamics.texturePattern;
        const int scale = dynamics.textureScale;
        dynamics.textureEnabled = false;
        dynamics.textureInvert = fresh.textureInvert;
        dynamics.textureEachTip = fresh.textureEachTip;
        dynamics.textureMode = fresh.textureMode;
        dynamics.textureDepth = fresh.textureDepth;
        dynamics.textureMinDepth = fresh.textureMinDepth;
        dynamics.textureDepthJitter = fresh.textureDepthJitter;
        dynamics.textureDepthControl = fresh.textureDepthControl;
        dynamics.textureBrightness = fresh.textureBrightness;
        dynamics.textureContrast = fresh.textureContrast;
        dynamics.texturePattern = dynamics.protectTexture ? pattern : fresh.texturePattern;
        dynamics.textureScale = dynamics.protectTexture ? scale : fresh.textureScale;
    }
    if (!dynamics.lockDual) {
        dynamics.dualEnabled = false;
    }
    if (!dynamics.lockPose) {
        dynamics.poseEnabled = false;
        dynamics.overrideTiltX = false;
        dynamics.overrideTiltY = false;
        dynamics.overrideRotation = false;
        dynamics.overridePressure = false;
    }
    paint_->setDynamics(dynamics);
    paint_->setGrain(p.grain);
    paint_->setWetEdges(p.wetEdges);
    paint_->setPenTip(p.penTip);
    paint_->setAliased(p.aliased);
    paint_->setBristleEnabled(p.bristle);
    paint_->setBristleShape(p.bristleShape);
    paint_->setBristleDensity(p.bristleDensity);
    paint_->setBristleLength(p.bristleLength);
    paint_->setBristleThickness(p.bristleThickness);
    paint_->setBristleStiffness(p.bristleStiffness);
    if (controller_ && p.color) {
        controller_->setForeground(QColor(QString::fromLatin1(p.color)));
    }
    if (p.mode) {
        paint_->setMode(QString::fromLatin1(p.mode));
    }
    if (p.opacity >= 0) {
        paint_->setOpacity(p.opacity);
    }
    if (p.flow >= 0) {
        paint_->setFlow(p.flow);
    }
    current_->setText(QString::fromLatin1(p.name));
    grid_->setCurrentRow(index);
}

void BrushPresetPicker::updateSizePressureWarning()
{
    if (!sizePressureWarning_) {
        return;
    }
    const bool pressureMode = sizeControl_ && sizeControl_->currentIndex() != 0;
    const bool unsupported = pressureMode && controller_ && !controller_->hasTabletPressure();
    const QPixmap warning = icon(QStringLiteral("layercomps.warning")).pixmap(QSize(16, 16));
    if (!warning.isNull()) {
        sizePressureWarning_->setPixmap(warning);
    } else {
        sizePressureWarning_->setText(QStringLiteral("!"));
    }
    sizePressureWarning_->setVisible(unsupported);
}

void BrushPresetPicker::sync()
{
    if (!paint_) {
        return;
    }
    updating_ = true;
    const bool eraser = controller_ && controller_->activeTool() == ToolId::BackgroundEraser;
    const bool mixer = controller_ && controller_->activeTool() == ToolId::MixerBrush;
    tipControls_->setVisible(eraser || mixer);
    toleranceLabel_->setVisible(eraser);
    toleranceControl_->setVisible(eraser);
    current_->setVisible(!mixer);
    grid_->setVisible(!mixer);
    grid_->setFixedHeight((eraser ? 3 : 8) * (kCell + 6) + 8);
    if (eraser || mixer) {
        spacing_->setValue(paint_->spacing());
        angle_->setValue(paint_->tipAngle());
        roundness_->setValue(paint_->roundness());
    }
    if (eraser) {
        const auto options = controller_->optionsFor<BackgroundEraseGroup>(ToolId::BackgroundEraser)->get();
        sizeControl_->setCurrentIndex(options.sizeControl);
        toleranceControl_->setCurrentIndex(options.toleranceControl);
    } else if (mixer) {
        const int control = paint_->dynamics().sizeControl;
        sizeControl_->setCurrentIndex(control == 2 ? 1 : control == 4 ? 2 : 0);
    }
    const int size = paint_->size();
    size_->setValue(size);
    // Several positions share a size in the lower half; keep the one dragged to.
    if (brush_size_scale::sizeAt(sizeSlider_->value()) != size) {
        sizeSlider_->setValue(brush_size_scale::positionOf(size));
    }
    hardness_->setValue(paint_->hardness());
    hardnessSlider_->setValue(paint_->hardness());
    updating_ = false;
    updateSizePressureWarning();

    // The tip at a size that fits the preview, crossed at its centre as CS6's is.
    const int edge = preview_->width();
    QPixmap pm(edge, edge);
    pm.fill(Qt::transparent);
    {
        QPainter painter(&pm);
        painter.drawPixmap(0, 0, tipIcon(paintTip(*paint_), edge));
        painter.setPen(QPen(QColor(0x80, 0x80, 0x80), 1));
        painter.drawLine(edge / 2, 2, edge / 2, edge - 2);
        painter.drawLine(2, edge / 2, edge - 2, edge / 2);
    }
    preview_->setPixmap(pm);
}

void BrushPresetPicker::popUpUnder(QWidget* anchor)
{
    sync();
    adjustSize();
    const QPoint where = anchor ? anchor->mapToGlobal(QPoint(0, anchor->height()))
                                : mapToGlobal(QPoint(0, 0));
    moveWithinParent(where);
    raise();
    show();
}

void BrushPresetPicker::popUpAt(const QPoint& globalPos)
{
    sync();
    adjustSize();
    // A small offset keeps the pointer off the overlay, so the canvas brush ring
    // stays visible at once.
    moveWithinParent(globalPos + QPoint(12, 12));
    raise();
    show();
}

void BrushPresetPicker::moveWithinParent(const QPoint& globalTopLeft)
{
    QWidget* host = parentWidget();
    if (!host) {
        move(globalTopLeft);
        return;
    }
    const QPoint local = host->mapFromGlobal(globalTopLeft);
    move(std::clamp(local.x(), 0, std::max(0, host->width() - width())),
         std::clamp(local.y(), 0, std::max(0, host->height() - height())));
}

void BrushPresetPicker::showEvent(QShowEvent* event)
{
    QWidget::showEvent(event);
    emit opened();
}

void BrushPresetPicker::hideEvent(QHideEvent* event)
{
    QWidget::hideEvent(event);
    emit closed();
}

void BrushPresetPicker::changeEvent(QEvent* event)
{
    QWidget::changeEvent(event);
    if (event->type() == QEvent::PaletteChange || event->type() == QEvent::StyleChange) {
        if (grid_) {
            buildGrid();
        }
        if (grid_ && paint_) {
            sync();
        }
    }
}

bool BrushPresetPicker::eventFilter(QObject* watched, QEvent* event)
{
    if (!isVisible()) {
        return QWidget::eventFilter(watched, event);
    }
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::NonClientAreaMouseButtonPress: {
        const auto* mouse = static_cast<QMouseEvent*>(event);
        const QRect frame(mapToGlobal(QPoint(0, 0)), size());
        if (!frame.contains(mouse->globalPosition().toPoint())) {
            // Hide without consuming: the press reaches the widget under the
            // pointer, so a press on the canvas starts the stroke.
            hide();
        }
        break;
    }
    case QEvent::KeyPress:
        if (static_cast<QKeyEvent*>(event)->key() == Qt::Key_Escape) {
            hide();
            return true;
        }
        break;
    default:
        break;
    }
    return QWidget::eventFilter(watched, event);
}

} // namespace pictura

#include "moc_brush_preset_picker.cpp"
