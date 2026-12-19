#include "brush_preset_picker.h"
#include "preset_store.h"

#include "../dialogs.h"
#include "../icons.h"
#include "../new_brush_dialog.h"
#include "../icons.h"
#include "../paint_tip.h"
#include "../preset_manager.h"
#include "../theme.h"
#include "../tools.h"
#include "jump_slider.h"

#include "api/paint_bridge.h"

#include <QtCore/QEvent>
#include <QtCore/QSignalBlocker>
#include <QtCore/QString>
#include <QtGui/QAction>
#include <QtGui/QColor>
#include <QtGui/QHideEvent>
#include <QtGui/QImage>
#include <QtGui/QKeyEvent>
#include <QtGui/QMouseEvent>
#include <QtGui/QPainter>
#include <QtGui/QShowEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QSlider>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QVBoxLayout>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <functional>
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

bool isEraserTool(const ToolController* controller)
{
    return controller && controller->activeTool() == ToolId::BackgroundEraser;
}

bool isHealingTool(const ToolController* controller)
{
    if (!controller) {
        return false;
    }
    const ToolId id = controller->activeTool();
    return id == ToolId::SpotHealingBrush || id == ToolId::HealingBrush;
}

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
                    p.bristleStiffness, {}};
}

QColor pickerInk(const QWidget& widget)
{
    QColor ink = Theme::tokenColor(QStringLiteral("icon"));
    if (!ink.isValid()) {
        ink = widget.palette().color(QPalette::WindowText);
    }
    return ink;
}

QPixmap previewPixmap(const QImage& preview, int edge, const QColor& ink)
{
    if (preview.isNull()) {
        return {};
    }
    return QPixmap::fromImage(brushPreviewInk(preview, ink)).scaled(
        edge, edge, Qt::KeepAspectRatio, Qt::SmoothTransformation);
}

// Reset or set the shared dynamics for a chosen preset, honoring the padlocks.
void applyPresetDynamics(PaintOptions& paint, int scatter, int count, int sizeJitter,
                         int angleJitter, int roundnessJitter)
{
    BrushDynamics dynamics = paint.dynamics();
    if (!dynamics.lockScatter) {
        dynamics.scatter = scatter;
        dynamics.count = count;
        dynamics.scatterEnabled = scatter > 0 || count > 1;
    }
    if (!dynamics.lockShape) {
        dynamics.sizeJitter = sizeJitter;
        dynamics.angleJitter = angleJitter;
        dynamics.roundnessJitter = roundnessJitter;
        dynamics.shapeEnabled = sizeJitter > 0 || angleJitter > 0 || roundnessJitter > 0;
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
    paint.setDynamics(dynamics);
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
    menuButton_ = new QToolButton(this);
    menuButton_->setObjectName(QStringLiteral("brushPickerMenuButton"));
    menuButton_->setText(QStringLiteral("\u2699"));
    menuButton_->setToolTip(tr("Brush preset options"));
    menuButton_->setAutoRaise(true);
    menuButton_->setPopupMode(QToolButton::InstantPopup);
    menu_ = new QMenu(menuButton_);
    menu_->setObjectName(QStringLiteral("brushPickerMenu"));
    menuButton_->setMenu(menu_);
    top->addWidget(menuButton_, 0, 3, Qt::AlignTop);
    addButton_ = new QToolButton(this);
    addButton_->setObjectName(QStringLiteral("brushPickerAdd"));
    addButton_->setText(QStringLiteral("+"));
    addButton_->setToolTip(tr("New Brush Preset"));
    addButton_->setAutoRaise(true);
    top->addWidget(addButton_, 2, 3, Qt::AlignTop);
    connect(addButton_, &QToolButton::clicked, this, [this] { newBrushPreset(); });
    top->setColumnStretch(1, 1);
    outer->addLayout(top);

    search_ = new QLineEdit(this);
    search_->setObjectName(QStringLiteral("brushPickerSearch"));
    search_->setPlaceholderText(tr("Search Brushes"));
    search_->setClearButtonEnabled(true);
    search_->hide();
    outer->addWidget(search_);
    connect(search_, &QLineEdit::textChanged, this, [this](const QString&) { buildGrid(); });

    const auto addMenuAction = [this](const QString& text, const char* name,
                                      const std::function<void()>& handler) {
        auto* action = menu_->addAction(text);
        action->setObjectName(QString::fromLatin1(name));
        if (handler) {
            connect(action, &QAction::triggered, this, [handler] { handler(); });
        }
        return action;
    };
    addMenuAction(tr("New Brush Preset\u2026"), "brushPickerActionNew", [this] { newBrushPreset(); });
    auto* newGroup = addMenuAction(tr("New Brush Group\u2026"), "brushPickerActionNewGroup", std::function<void()>{});
    newGroup->setEnabled(false);
    menu_->addSeparator();
    auto* rename = addMenuAction(tr("Rename Brush\u2026"), "brushPickerActionRename",
                                 [this] { renameBrush(); });
    auto* remove = addMenuAction(tr("Delete Brush\u2026"), "brushPickerActionDelete",
                                 [this] { deleteBrush(); });
    connect(menu_, &QMenu::aboutToShow, this, [this, rename, remove] {
        const bool selected = selectedRowIndex() >= 0;
        rename->setEnabled(selected);
        remove->setEnabled(selected);
    });
    menu_->addSeparator();
    auto* names = addMenuAction(tr("Brush Name"), "brushPickerActionBrushName", std::function<void()>{});
    names->setCheckable(true);
    names->setChecked(showNames_);
    connect(names, &QAction::triggered, this, [this](bool on) {
        showNames_ = on;
        buildGrid();
    });
    auto* stroke = addMenuAction(tr("Brush Stroke"), "brushPickerActionBrushStroke", std::function<void()>{});
    stroke->setCheckable(true);
    stroke->setChecked(showStroke_);
    connect(stroke, &QAction::triggered, this, [this](bool on) {
        showStroke_ = on;
        buildGrid();
    });
    auto* tip = addMenuAction(tr("Brush Tip"), "brushPickerActionBrushTip", std::function<void()>{});
    tip->setCheckable(true);
    tip->setChecked(showTip_);
    connect(tip, &QAction::triggered, this, [this](bool on) {
        showTip_ = on;
        buildGrid();
    });
    auto* info = addMenuAction(tr("Show Additional Preset Info"),
                               "brushPickerActionAdditionalInfo", std::function<void()>{});
    info->setCheckable(true);
    info->setChecked(showAdditionalInfo_);
    connect(info, &QAction::triggered, this, [this](bool on) {
        showAdditionalInfo_ = on;
        buildGrid();
    });
    auto* searchAction = addMenuAction(tr("Show Search Bar"), "brushPickerActionSearch", std::function<void()>{});
    searchAction->setCheckable(true);
    searchAction->setChecked(false);
    connect(searchAction, &QAction::triggered, this, [this](bool on) {
        search_->setVisible(on);
        if (on) {
            search_->setFocus();
        } else {
            search_->clear();
        }
        buildGrid();
    });
    auto* recent = addMenuAction(tr("Show Recent Brushes"), "brushPickerActionRecent", std::function<void()>{});
    recent->setCheckable(true);
    recent->setChecked(showRecent_);
    connect(recent, &QAction::triggered, this, [this](bool on) {
        showRecent_ = on;
        buildGrid();
    });
    menu_->addSeparator();
    addMenuAction(tr("Append Default Brushes\u2026"), "brushPickerActionAppendDefaults",
                  [this] { appendDefaultBrushes(); });
    addMenuAction(tr("Import Brushes\u2026"), "brushPickerActionImport", [this] {
        hide();
        openPresetManager(window(), PresetType::Brushes, QStringLiteral("brushes.load"));
    });
    addMenuAction(tr("Export Selected Brushes\u2026"), "brushPickerActionExport", [this] {
        hide();
        openPresetManager(window(), PresetType::Brushes, QStringLiteral("brushes.save"));
    });
    auto* getMore = addMenuAction(tr("Get More Brushes\u2026"), "brushPickerActionGetMore", std::function<void()>{});
    getMore->setEnabled(false);
    menu_->addSeparator();
    auto* converted = addMenuAction(tr("Converted Legacy Tool Presets"),
                                    "brushPickerActionConvertedLegacy", std::function<void()>{});
    converted->setEnabled(false);
    auto* legacy = addMenuAction(tr("Legacy Brushes"), "brushPickerActionLegacy", std::function<void()>{});
    legacy->setEnabled(false);
    sampleSize_ = new QPushButton(tr("Use Sample Size"), this);
    sampleSize_->setObjectName(QStringLiteral("brushPickerSampleSize"));
    outer->addWidget(sampleSize_);
    sampleSize_->hide();
    connect(sampleSize_, &QPushButton::clicked, this, [this] {
        if (paint_ && paint_->sampledSize() > 0) {
            paint_->setSize(paint_->sampledSize());
            sync();
        }
    });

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
    spacingSlider_ = new JumpSlider(Qt::Horizontal, tipControls_);
    spacingSlider_->setObjectName(QStringLiteral("brushPickerSpacingSlider"));
    spacingSlider_->setRange(1, 1000);
    spacingSlider_->setFixedWidth(90);
    controls->addWidget(spacingSlider_, 0, 2);
    connect(spacingSlider_, &QSlider::valueChanged, this, [this](int value) {
        if (!updating_ && paint_) {
            paint_->setSpacing(value);
        }
    });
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
    sizeControlLabel_ = new QLabel(tr("Size Control:"), tipControls_);
    toleranceLabel_ = new QLabel(tr("Tolerance Control:"), tipControls_);
    sizeControlLabel_->setBuddy(sizeControl_);
    toleranceLabel_->setBuddy(toleranceControl_);
    controls->addWidget(sizeControlLabel_, 3, 0);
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
    pressureControlLabel_ = new QLabel(tr("Size Control:"), tipControls_);
    pressureControl_ = new QComboBox(tipControls_);
    pressureControl_->setObjectName(QStringLiteral("brushPickerSizePressure"));
    pressureControl_->addItem(tr("Off"), 0);
    pressureControl_->addItem(tr("Pen Pressure"), 1);
    pressureControl_->setToolTip(tr("Use pen pressure to control brush size"));
    pressureControlLabel_->setBuddy(pressureControl_);
    controls->addWidget(pressureControlLabel_, 5, 0);
    controls->addWidget(pressureControl_, 5, 1);
    pressureWarning_ = new QLabel(tipControls_);
    pressureWarning_->setObjectName(QStringLiteral("brushPickerPressureWarning"));
    pressureWarning_->setPixmap(icon(QStringLiteral("layercomps.warning")).pixmap(16, 16));
    pressureWarning_->setToolTip(
        tr("Tablet pressure is unavailable; Pen Pressure falls back to the full brush size."));
    controls->addWidget(pressureWarning_, 5, 2);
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
    connect(pressureControl_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (!updating_ && paint_) {
            paint_->setPressureSize(index == 1);
        }
        if (pressureWarning_) {
            pressureWarning_->setVisible(isHealingTool(controller_) && index == 1
                                         && controller_ && !controller_->hasTabletPressure());
        }
    });

    current_ = new QLabel(this);
    current_->setObjectName(QStringLiteral("brushPickerCurrent"));
    current_->setProperty("picturaUserLabel", true);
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
    const QString needle = search_ ? search_->text().trimmed() : QString();
    QList<int> order;
    if (showRecent_ && needle.isEmpty()) {
        for (const int index : recentRows_) {
            if (index >= 0 && index < rows.size() && !order.contains(index)) {
                order.push_back(index);
            }
        }
        for (int i = 0; i < rows.size(); ++i) {
            if (!order.contains(i)) {
                order.push_back(i);
            }
        }
    } else {
        for (int i = 0; i < rows.size(); ++i) {
            order.push_back(i);
        }
    }
    const QColor ink = pickerInk(*this);
    for (const int i : order) {
        const auto& row = rows.at(i);
        if (!needle.isEmpty() && !row.name.contains(needle, Qt::CaseInsensitive)) {
            continue;
        }
        const int index = row.values.value(QStringLiteral("index")).toInt(-1);
        QPixmap cell(kCell, kCell);
        cell.fill(Qt::transparent);
        if (index < 0 || index >= kPresetCount) {
            if (showTip_) {
                QPainter painter(&cell);
                const QPixmap thumb = previewPixmap(row.preview, kCell - 6, ink);
                if (!thumb.isNull()) {
                    if (showStroke_) {
                        for (int x = 0; x + 2 < kCell; x += qMax(4, thumb.width() / 2)) {
                            painter.drawPixmap(x, (kCell - thumb.height()) / 2, thumb);
                        }
                    } else {
                        painter.drawPixmap((kCell - thumb.width()) / 2,
                                           (kCell - thumb.height()) / 2, thumb);
                    }
                } else {
                    painter.setPen(ink);
                    painter.drawText(cell.rect(), Qt::AlignCenter, row.name.left(1));
                }
            }
        } else {
            const Preset& preset = kPresets[index];
            if (showTip_) {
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
                painter.drawText(QRect(0, kCell - 10, kCell, 10),
                                 Qt::AlignHCenter | Qt::AlignBottom,
                                 QString::number(preset.size));
            }
        }
        auto* item = new QListWidgetItem(
            QIcon(cell), showNames_ ? row.name : QString(), grid_);
        item->setData(Qt::UserRole, i);
        item->setToolTip(showAdditionalInfo_
                             ? tr("%1 (%2 px)").arg(row.name).arg(
                                   qRound(row.values.value(QStringLiteral("size")).toDouble(25)))
                             : row.name);
        item->setSizeHint(QSize(kCell + 6, kCell + 6));
    }
    selectItemForIndex(currentIndex_);
}

void BrushPresetPicker::selectItemForIndex(int index)
{
    if (index < 0) {
        return;
    }
    for (int row = 0; row < grid_->count(); ++row) {
        if (grid_->item(row)->data(Qt::UserRole).toInt() == index) {
            grid_->setCurrentRow(row);
            return;
        }
    }
}

int BrushPresetPicker::selectedRowIndex() const
{
    if (!grid_) {
        return -1;
    }
    QListWidgetItem* item = grid_->currentItem();
    if (!item && !grid_->selectedItems().isEmpty()) {
        item = grid_->selectedItems().first();
    }
    return item ? item->data(Qt::UserRole).toInt() : -1;
}

void BrushPresetPicker::applyLibraryRow(int index)
{
    const auto& rows = PresetStore::current().rows(PresetType::Brushes);
    if (!paint_ || index < 0 || index >= rows.size()) {
        return;
    }
    const auto& row = rows.at(index);
    const auto values = row.values;
    const auto numberValue = [&values](const char* key, double fallback) {
        const auto value = values.value(QLatin1String(key));
        return value.isDouble() ? value.toDouble() : fallback;
    };
    const int builtIn = values.value(QStringLiteral("index")).toInt(-1);
    if (builtIn >= 0) {
        applyPreset(builtIn);
    } else {
        if (!values.value(QStringLiteral("keepSize")).toBool()) {
            paint_->setSize(qRound(numberValue("size", 25)));
        }
        paint_->setHardness(100);
        paint_->setRoundness(qRound(numberValue("roundness", 100)));
        paint_->setTipAngle(qRound(numberValue("angle", 0)));
        paint_->setSpacing(qRound(numberValue("spacing", 25)));
        paint_->setFlip(false, false);
        paint_->setGrain(0);
        paint_->setWetEdges(false);
        paint_->setPenTip(false);
        paint_->setAliased(false);
        paint_->setBristleEnabled(false);
        applyPresetDynamics(*paint_, 0, 1, 0, 0, 0);
        const QColor fg(values.value(QStringLiteral("fgColor")).toString());
        if (controller_ && fg.isValid()) {
            controller_->setForeground(fg);
        }
        paint_->setSampledPreset(row.native,
                                 qRound(numberValue("sampleSize", paint_->size())),
                                 row.preview);
        const auto toolSettings = values.value(QStringLiteral("toolSettings")).toObject();
        paint_->setOpacity(toolSettings.value(QStringLiteral("opacity")).toInt(paint_->opacity()));
        paint_->setFlow(toolSettings.value(QStringLiteral("flow")).toInt(paint_->flow()));
        paint_->setMode(toolSettings.value(QStringLiteral("mode")).toString(paint_->mode()));
    }
    current_->setText(row.name);
    currentIndex_ = index;
    recentRows_.removeAll(index);
    recentRows_.prepend(index);
    while (recentRows_.size() > 8) {
        recentRows_.removeLast();
    }
    if (showRecent_) {
        buildGrid();
    }
    selectItemForIndex(index);
    sync();
}

void BrushPresetPicker::applyPreset(int index)
{
    if (!paint_ || index < 0 || index >= kPresetCount) {
        return;
    }
    const Preset& p = kPresets[index];
    paint_->setSampledPreset({});
    auto media = paint_->media();
    media.kind = 0;
    paint_->setMedia(media);
    paint_->setSize(p.size);
    paint_->setHardness(p.hardness);
    paint_->setRoundness(p.roundness);
    paint_->setTipAngle(p.angle);
    paint_->setSpacing(p.spacing);
    paint_->setFlip(false, false);
    applyPresetDynamics(*paint_, p.scatter, p.count, p.sizeJitter, p.angleJitter,
                        p.roundnessJitter);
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

void BrushPresetPicker::newBrushPreset()
{
    if (!paint_) {
        return;
    }
    QPixmap preview(64, 64);
    preview.fill(Qt::transparent);
    {
        QPainter painter(&preview);
        if (!paint_->sampledPreview().isNull()) {
            const QPixmap sample = previewPixmap(paint_->sampledPreview(), 60, pickerInk(*this));
            painter.drawPixmap((64 - sample.width()) / 2, (64 - sample.height()) / 2, sample);
        } else {
            painter.drawPixmap(0, 0, tipIcon(paintTip(*paint_), 64));
        }
    }
    NewBrushDialog dialog(preview, tr("Soft Round %1 1").arg(paint_->size()), window());
    if (runDialog(dialog, window()) != QDialog::Accepted) {
        return;
    }
    const QString name = dialog.name();
    if (name.isEmpty()) {
        return;
    }
    const QString color = controller_ ? controller_->foreground().name(QColor::HexRgb)
                                      : QStringLiteral("#000000");
    const PaintTip tip = paintTip(*paint_);
    const BrushPresetOptions options{
        dialog.captureSize(), dialog.includeToolSettings(), paint_->opacity(), paint_->flow(),
        paint_->mode(), dialog.includeColor() ? color : QString(),
    };
    const QByteArray& sampled = paint_->sampledPreset();
    const ::rust::Slice<const std::uint8_t> sampleSlice{
        reinterpret_cast<const std::uint8_t*>(sampled.constData()), size_t(sampled.size())};
    const ::rust::Vec<std::uint8_t> encoded = brush_preset_from_tip(
        name, tip, options, sampleSlice);
    if (encoded.empty()) {
        QMessageBox::warning(window(), tr("New Brush"),
                             tr("Could not create the brush preset."));
        return;
    }
    const QByteArray bytes(reinterpret_cast<const char*>(encoded.data()),
                           qsizetype(encoded.size()));
    const auto result = readPresetLibrary(PresetType::Brushes, QStringLiteral("kpset"), bytes);
    QString error;
    if (!result.ok || result.rows.isEmpty()
        || !PresetStore::current().append(PresetType::Brushes, result.rows, &error)) {
        QMessageBox::warning(window(), tr("New Brush"),
                             error.isEmpty() ? tr("Could not save the brush preset.") : error);
        return;
    }
    const int index = PresetStore::current().rows(PresetType::Brushes).size() - 1;
    buildGrid();
    applyLibraryRow(index);
}

void BrushPresetPicker::renameBrush()
{
    const int index = selectedRowIndex();
    auto rows = PresetStore::current().rows(PresetType::Brushes);
    if (index < 0 || index >= rows.size()) {
        return;
    }
    QInputDialog dialog(window());
    dialog.setObjectName(QStringLiteral("renameBrushDialog"));
    dialog.setWindowTitle(tr("Rename Brush"));
    dialog.setLabelText(tr("Name:"));
    dialog.setTextValue(rows.at(index).name);
    if (runDialog(dialog, window()) != QDialog::Accepted) {
        return;
    }
    const QString name = dialog.textValue().trimmed();
    if (name.isEmpty()) {
        return;
    }
    rows[index].name = name;
    QString error;
    if (!PresetStore::current().replace(PresetType::Brushes, std::move(rows), &error)) {
        QMessageBox::warning(window(), tr("Rename Brush"),
                             error.isEmpty() ? tr("Could not rename the brush.") : error);
    }
}

void BrushPresetPicker::deleteBrush()
{
    const int index = selectedRowIndex();
    auto rows = PresetStore::current().rows(PresetType::Brushes);
    if (index < 0 || index >= rows.size()) {
        return;
    }
    rows.removeAt(index);
    if (currentIndex_ == index) {
        currentIndex_ = -1;
    } else if (currentIndex_ > index) {
        --currentIndex_;
    }
    recentRows_.removeAll(index);
    for (int& recent : recentRows_) {
        if (recent > index) {
            --recent;
        }
    }
    QString error;
    if (!PresetStore::current().replace(PresetType::Brushes, std::move(rows), &error)) {
        QMessageBox::warning(window(), tr("Delete Brush"),
                             error.isEmpty() ? tr("Could not delete the brush.") : error);
    }
}

void BrushPresetPicker::appendDefaultBrushes()
{
    QString error;
    if (!PresetStore::current().reset(PresetType::Brushes, true, &error)) {
        QMessageBox::warning(window(), tr("Append Default Brushes"),
                             error.isEmpty() ? tr("Could not append the default brushes.") : error);
    }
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
    const bool eraser = isEraserTool(controller_);
    const bool mixer = controller_ && controller_->activeTool() == ToolId::MixerBrush;
    const bool healing = isHealingTool(controller_);
    tipControls_->setVisible(eraser || mixer || healing);
    sizeControlLabel_->setVisible(eraser || mixer);
    sizeControl_->setVisible(eraser || mixer);
    pressureControlLabel_->setVisible(healing);
    pressureControl_->setVisible(healing);
    spacingSlider_->setVisible(eraser || healing);
    toleranceLabel_->setVisible(eraser);
    toleranceControl_->setVisible(eraser);
    current_->setVisible(!mixer && !healing);
    grid_->setVisible(!mixer && !healing);
    grid_->setFixedHeight((eraser ? 3 : 8) * (kCell + 6) + 8);
    if (eraser || mixer || healing) {
        spacing_->setValue(paint_->spacing());
        const QSignalBlocker block(spacingSlider_);
        spacingSlider_->setValue(paint_->spacing());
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
    if (healing) {
        const int pressure = paint_->pressureSize() ? 1 : 0;
        if (pressureControl_->currentIndex() != pressure) {
            const QSignalBlocker block(pressureControl_);
            pressureControl_->setCurrentIndex(pressure);
        }
        pressureWarning_->setVisible(pressure == 1 && controller_
                                     && !controller_->hasTabletPressure());
    } else {
        pressureWarning_->setVisible(false);
    }
    const int size = paint_->size();
    size_->setValue(size);
    // Several positions share a size in the lower half; keep the one dragged to.
    if (brush_size_scale::sizeAt(sizeSlider_->value()) != size) {
        sizeSlider_->setValue(brush_size_scale::positionOf(size));
    }
    hardness_->setValue(paint_->hardness());
    hardnessSlider_->setValue(paint_->hardness());
    const bool sampled = paint_->sampledSize() > 0;
    const bool editableHardness = !sampled && !paint_->bristleEnabled() && paint_->media().kind != 1;
    hardness_->setEnabled(editableHardness);
    hardnessSlider_->setEnabled(editableHardness);
    sampleSize_->setVisible(sampled);
    updating_ = false;
    updateSizePressureWarning();

    // The tip at a size that fits the preview, crossed at its centre as CS6's is.
    const int edge = preview_->width();
    QPixmap pm(edge, edge);
    pm.fill(Qt::transparent);
    {
        QPainter painter(&pm);
        if (sampled && !paint_->sampledPreview().isNull()) {
            const QPixmap sample = previewPixmap(paint_->sampledPreview(), edge - 4, pickerInk(*this));
            painter.drawPixmap((edge - sample.width()) / 2, (edge - sample.height()) / 2, sample);
        } else {
            painter.drawPixmap(0, 0, tipIcon(paintTip(*paint_), edge));
        }
        painter.setPen(QPen(QColor(0x80, 0x80, 0x80), 1));
        painter.drawLine(edge / 2, 2, edge / 2, edge - 2);
        painter.drawLine(2, edge / 2, edge - 2, edge / 2);
        // The healing tip's angle / roundness handles around the preview.
        if (healing) {
            painter.save();
            painter.translate(edge / 2.0, edge / 2.0);
            painter.rotate(paint_->angle());
            const double rx = edge * 0.30;
            const double ry =
                std::max(1.0, rx * std::clamp(paint_->roundness(), 0, 100) / 100.0);
            painter.drawEllipse(QPointF(0.0, 0.0), rx, ry);
            painter.setBrush(painter.pen().color());
            painter.drawEllipse(QPointF(rx, 0.0), 2.0, 2.0);
            painter.drawEllipse(QPointF(0.0, -ry), 2.0, 2.0);
            painter.restore();
        }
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
