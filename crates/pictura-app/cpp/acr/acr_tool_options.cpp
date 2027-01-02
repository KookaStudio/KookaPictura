#include "acr_tool_options.h"

#include "acr_controls.h"

#include <QTabWidget>
#include <QComboBox>
#include <QCheckBox>
#include <QToolButton>
#include <QColorDialog>
#include <QStandardItemModel>
#include <QSignalBlocker>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>

namespace pictura
{

namespace
{

    QDoubleSpinBox* addSpin(QGridLayout* grid, int row, int col, const QString& label,
        const QString& name, double min, double max, int decimals, double value, QWidget* parent)
    {
        auto* caption = new QLabel(label, parent);
        auto* spin = new AcrValueField(parent);
        spin->setObjectName(name);
        spin->setRange(min, max);
        spin->setDecimals(decimals);
        spin->setValue(value);
        spin->setSingleStep(decimals > 0 ? 0.05 : 1.0);
        grid->addWidget(caption, row * 2, col);
        grid->addWidget(spin, row * 2 + 1, col);
        return spin;
    }

} // namespace

AcrToolOptions::AcrToolOptions(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("acrToolOptions"));
    auto* root = new QVBoxLayout(this);
    root->setContentsMargins(2, 0, 2, 2);
    root->setSpacing(2);

    auto* actions = new QHBoxLayout;
    root->addLayout(actions);
    const auto command = [this, actions](QString title, auto signal) {
        auto* button = new QToolButton(this);
        button->setText(title);
        connect(button, &QToolButton::clicked, this, signal);
        actions->addWidget(button);
    };
    command(tr("New"), &AcrToolOptions::newRequested);
    command(tr("Delete"), &AcrToolOptions::deleteRequested);
    command(tr("Clear All"), &AcrToolOptions::clearRequested);
    mode_ = new QComboBox(this);
    mode_->setObjectName("acrBrushMode");
    mode_->addItems({ tr("Edit"), tr("Brush A"), tr("Brush B"), tr("Erase") });
    actions->addWidget(mode_);
    overlay_ = new QCheckBox(tr("Pins"), this);
    overlay_->setChecked(true);
    mask_ = new QCheckBox(tr("Mask"), this);
    actions->addWidget(overlay_);
    actions->addWidget(mask_);
    actions->addStretch();
    auto* note = new QLabel(tr("Approximate"), this);
    note->setToolTip(tr("Pictura uses independent approximations for local corrections."));
    actions->addWidget(note);
    connect(overlay_, &QCheckBox::toggled, this, &AcrToolOptions::overlayChanged);
    connect(mask_, &QCheckBox::toggled, this, &AcrToolOptions::maskChanged);
    pages_ = new QTabWidget(this);
    root->addWidget(pages_);
    localRow_ = new QWidget(this);
    auto* localGrid = new QGridLayout(localRow_);
    localGrid->setContentsMargins(0, 0, 0, 0);
    localGrid->setHorizontalSpacing(6);
    localGrid->setVerticalSpacing(1);
    exposure_ = addSpin(localGrid, 0, 0, tr("Exposure"), QStringLiteral("acrLocalExposure"), -5.0,
        5.0, 2, 0.0, localRow_);
    contrast_ = addSpin(localGrid, 0, 1, tr("Contrast"), QStringLiteral("acrLocalContrast"), -100.0,
        100.0, 0, 0.0, localRow_);
    highlights_ = addSpin(localGrid, 0, 2, tr("Highlights"), QStringLiteral("acrLocalHighlights"),
        -100.0, 100.0, 0, 0.0, localRow_);
    shadows_ = addSpin(localGrid, 0, 3, tr("Shadows"), QStringLiteral("acrLocalShadows"), -100.0,
        100.0, 0, 0.0, localRow_);
    saturation_ = addSpin(localGrid, 1, 0, tr("Saturation"), QStringLiteral("acrLocalSaturation"),
        -100.0, 100.0, 0, 0.0, localRow_);
    temperature_ = addSpin(localGrid, 1, 1, tr("Temp"), QStringLiteral("acrLocalTemperature"),
        -100.0, 100.0, 0, 0.0, localRow_);
    tint_ = addSpin(localGrid, 1, 2, tr("Tint"), QStringLiteral("acrLocalTint"), -100.0, 100.0, 0,
        0.0, localRow_);
    clarity_ = addSpin(localGrid, 1, 3, tr("Clarity"), QStringLiteral("acrLocalClarity"), -100.0,
        100.0, 0, 0.0, localRow_);
    pages_->addTab(localRow_, tr("Light"));

    brushRow_ = new QWidget(this);
    auto* brushGrid = new QGridLayout(brushRow_);
    brushGrid->setContentsMargins(0, 0, 0, 0);
    brushGrid->setHorizontalSpacing(6);
    brushGrid->setVerticalSpacing(1);
    size_ = addSpin(
        brushGrid, 0, 0, tr("Size"), QStringLiteral("acrToolSize"), 0.005, 0.5, 3, 0.03, brushRow_);
    size_->setSingleStep(0.005);
    feather_ = addSpin(brushGrid, 0, 1, tr("Feather"), QStringLiteral("acrToolFeather"), 0.0, 1.0,
        2, 0.5, brushRow_);
    feather_->setSingleStep(0.05);

    eyeRow_ = new QWidget(this);
    auto* eyeGrid = new QGridLayout(eyeRow_);
    eyeGrid->setContentsMargins(0, 0, 0, 0);
    eyeGrid->setHorizontalSpacing(6);
    eyeGrid->setVerticalSpacing(1);
    pupil_ = addSpin(eyeGrid, 0, 0, tr("Pupil Size"), QStringLiteral("acrRedPupil"), 0.0, 100.0, 0,
        50.0, eyeRow_);
    darken_ = addSpin(
        eyeGrid, 0, 1, tr("Darken"), QStringLiteral("acrRedDarken"), 0.0, 100.0, 0, 50.0, eyeRow_);
    pet_ = new QCheckBox(tr("Pet Eye"), eyeRow_);
    pet_->setObjectName(QStringLiteral("acrPetEye"));
    catchlight_ = new QCheckBox(tr("Catchlight"), eyeRow_);
    eyeGrid->addWidget(pet_, 2, 0);
    eyeGrid->addWidget(catchlight_, 2, 1);
    detailRow_ = new QWidget(this);
    auto* detail = new QGridLayout(detailRow_);
    rangeRow_ = new QWidget(this);
    auto* ranges = new QGridLayout(rangeRow_);
    spotRow_ = new QWidget(this);
    auto* spots = new QGridLayout(spotRow_);
    for (auto* grid : { detail, ranges, spots }) {
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setVerticalSpacing(1);
    }
    range_ = new QComboBox(rangeRow_);
    range_->setObjectName(QStringLiteral("acrRangeMask"));
    range_->addItems({ tr("Off"), tr("Luminance"), tr("Color"), tr("Depth (unavailable)") });
    setDepthAvailable(false);
    ranges->addWidget(range_, 0, 0);
    auto* picker = new QToolButton(rangeRow_);
    picker->setText(tr("Sample color"));
    connect(picker, &QToolButton::clicked, this, &AcrToolOptions::sampleRequested);
    ranges->addWidget(picker, 1, 0);
    auto* wash = new QToolButton(rangeRow_);
    wash->setText(tr("Tint color…"));
    connect(wash, &QToolButton::clicked, this, [this] {
        QColor value = QColorDialog::getColor(wash_, this);
        if (value.isValid()) {
            wash_ = value;
            emit optionsChanged();
        }
    });
    ranges->addWidget(wash, 2, 0);
    pressure_ = new QCheckBox(tr("Pressure"), brushRow_);
    pressure_->setToolTip(tr("Scale Flow by the average pen pressure during each stroke"));
    pressure_->setChecked(true);
    brushGrid->addWidget(pressure_, 3, 3);
    autoMask_ = new QCheckBox(tr("Auto Mask"), brushRow_);
    invert_ = new QCheckBox(tr("Invert"), brushRow_);
    invert_->setObjectName(QStringLiteral("acrInvert"));
    brushGrid->addWidget(autoMask_, 3, 1);
    brushGrid->addWidget(invert_, 3, 2);
    clone_ = new QCheckBox(tr("Clone"), spotRow_);
    clone_->setObjectName(QStringLiteral("acrClone"));
    spots->addWidget(clone_, 1, 1);
    auto* visualize = new QCheckBox(tr("Visualize Spots"), spotRow_);
    connect(visualize, &QCheckBox::toggled, this, &AcrToolOptions::visualizeChanged);
    spots->addWidget(visualize, 1, 2);
    addSpin(brushGrid, 0, 2, tr("Flow"), QStringLiteral("acrLocalFlow"), 0, 100, 0, 100,
        brushGrid->parentWidget());
    addSpin(brushGrid, 0, 3, tr("Density"), QStringLiteral("acrLocalDensity"), 0, 100, 0, 100,
        brushGrid->parentWidget());
    addSpin(brushGrid, 1, 0, tr("Angle"), QStringLiteral("acrLocalAngle"), -180, 180, 0, 0,
        brushGrid->parentWidget());
    addSpin(ranges, 0, 1, tr("Low"), QStringLiteral("acrLocalLow"), 0, 100, 0, 0,
        ranges->parentWidget());
    addSpin(ranges, 0, 2, tr("High"), QStringLiteral("acrLocalHigh"), 0, 100, 0, 100,
        ranges->parentWidget());
    addSpin(ranges, 0, 3, tr("Tolerance"), QStringLiteral("acrLocalTolerance"), 0, 100, 0, 30,
        ranges->parentWidget());
    addSpin(detail, 0, 0, tr("Whites"), QStringLiteral("acrLocalWhites"), -100, 100, 0, 0,
        detail->parentWidget());
    addSpin(detail, 0, 1, tr("Blacks"), QStringLiteral("acrLocalBlacks"), -100, 100, 0, 0,
        detail->parentWidget());
    addSpin(detail, 0, 2, tr("Texture"), QStringLiteral("acrLocalTexture"), -100, 100, 0, 0,
        detail->parentWidget());
    addSpin(detail, 0, 3, tr("Dehaze"), QStringLiteral("acrLocalDehaze"), -100, 100, 0, 0,
        detail->parentWidget());
    addSpin(detail, 1, 0, tr("Sharpness"), QStringLiteral("acrLocalSharpness"), -100, 100, 0, 0,
        detail->parentWidget());
    addSpin(detail, 1, 1, tr("Noise"), QStringLiteral("acrLocalNoise"), -100, 100, 0, 0,
        detail->parentWidget());
    addSpin(detail, 1, 2, tr("Moire"), QStringLiteral("acrLocalMoire"), -100, 100, 0, 0,
        detail->parentWidget());
    addSpin(detail, 1, 3, tr("Defringe"), QStringLiteral("acrLocalDefringe"), -100, 100, 0, 0,
        detail->parentWidget());
    addSpin(ranges, 1, 1, tr("Amount"), QStringLiteral("acrLocalAmount"), 0, 100, 0, 0,
        ranges->parentWidget());
    addSpin(spots, 0, 0, tr("Opacity"), QStringLiteral("acrLocalOpacity"), 0, 100, 0, 100,
        spots->parentWidget());
    addSpin(eyeGrid, 0, 2, tr("Light X"), QStringLiteral("acrLocalLightX"), 0, 1, 2, 0.35,
        eyeGrid->parentWidget());
    addSpin(eyeGrid, 0, 3, tr("Light Y"), QStringLiteral("acrLocalLightY"), 0, 1, 2, 0.35,
        eyeGrid->parentWidget());
    pages_->addTab(detailRow_, tr("Detail"));
    pages_->addTab(rangeRow_, tr("Range / Color"));
    pages_->addTab(brushRow_, tr("Mask"));
    pages_->addTab(spotRow_, tr("Source"));
    pages_->addTab(eyeRow_, tr("Eye"));
    for (auto* item : { autoMask_, invert_, clone_, pet_, catchlight_ })
        connect(item, &QCheckBox::toggled, this, &AcrToolOptions::optionsChanged);
    connect(range_, &QComboBox::currentIndexChanged, this, &AcrToolOptions::optionsChanged);
    connect(mode_, &QComboBox::currentIndexChanged, this, [this](int mode) {
        auto* flow = spinForTest("acrLocalFlow");
        auto* density = spinForTest("acrLocalDensity");
        auto& previous = profiles_[profile_];
        previous = { size(), feather(), flow->value(), density->value(), autoMask_->isChecked() };
        profile_ = mode;
        if (!signalsBlocked()) {
            const QSignalBlocker guard(this);
            const auto& current = profiles_[mode];
            size_->setValue(current.size);
            feather_->setValue(current.feather);
            flow->setValue(current.flow);
            density->setValue(current.density);
            autoMask_->setChecked(current.autoMask);
        }
        emit optionsChanged();
    });
    for (QDoubleSpinBox* spin : findChildren<QDoubleSpinBox*>()) {
        connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
            [this](double) { emit optionsChanged(); });
    }
    setActiveTool(AcrTool::Zoom);
}

void AcrToolOptions::setDepthAvailable(bool available)
{
    const QSignalBlocker blocker(range_);
    auto* item = static_cast<QStandardItemModel*>(range_->model())->item(3);
    item->setEnabled(available);
    item->setText(available ? tr("Depth") : tr("Depth (unavailable)"));
    item->setToolTip(available ? tr("Low and High run from nearest (0) to farthest (100)")
                               : tr("Requires an aligned depth map in the source image"));
    if (!available && range_->currentIndex() == 3)
        range_->setCurrentIndex(0);
}

void AcrToolOptions::setActiveTool(AcrTool tool)
{
    const bool local = tool == AcrTool::AdjustmentBrush || tool == AcrTool::GraduatedFilter
        || tool == AcrTool::RadialFilter;
    const QSignalBlocker guard(this);
    const bool spot = tool == AcrTool::SpotRemoval;
    const bool eye = tool == AcrTool::RedEye;
    const auto page = [this](QWidget* widget, bool visible) {
        pages_->setTabVisible(pages_->indexOf(widget), visible);
    };
    page(localRow_, local);
    page(detailRow_, local);
    page(rangeRow_, local);
    page(brushRow_, local || spot);
    page(spotRow_, spot);
    page(eyeRow_, eye);
    pages_->setCurrentWidget(eye ? eyeRow_ : spot ? spotRow_ : localRow_);
    mode_->setVisible(local);
    mask_->setVisible(local);
    mode_->setCurrentIndex(0);
    spinForTest(QStringLiteral("acrLocalAngle"))->setEnabled(tool == AcrTool::RadialFilter);
    spinForTest(QStringLiteral("acrLocalAngle"))->setValue(0);
    invert_->setChecked(false);
    feather_->setValue(spot ? 0.35 : 0.5);
    size_->setValue(0.03);
    for (const auto* name : { "acrLocalFlow", "acrLocalDensity" }) {
        auto* field = spinForTest(QString::fromLatin1(name));
        field->setEnabled(local);
        field->setValue(100);
    }
    pressure_->setVisible(local);
    autoMask_->setEnabled(local);
    autoMask_->setChecked(false);
    setVisible(local || spot || eye);
}

void AcrToolOptions::setSelected(bool selected)
{
    const QSignalBlocker guard(this);
    mode_->setCurrentIndex(0);
    mode_->setEnabled(selected);
}

void AcrToolOptions::stepSize(int direction)
{
    size_->setValue(size() + direction * size_->singleStep());
}
void AcrToolOptions::toggleAutoMask()
{
    autoMask_->toggle();
}
void AcrToolOptions::toggleOverlay()
{
    overlay_->toggle();
}
void AcrToolOptions::toggleMask()
{
    mask_->toggle();
}
bool AcrToolOptions::refining() const
{
    return mode_->currentIndex() != 0;
}
bool AcrToolOptions::erasing() const
{
    return mode_->currentIndex() == 3;
}
bool AcrToolOptions::pressureEnabled() const
{
    return pressure_->isChecked();
}
void AcrToolOptions::sampleColor(QColor color)
{
    color_ = color;
    range_->setCurrentIndex(2);
    emit optionsChanged();
}

void AcrToolOptions::load(const AcrRawLocal& edit)
{
    const QSignalBlocker guard(this);
    size_->setValue(edit.radius);
    feather_->setValue(edit.feather);
    exposure_->setValue(edit.effects.exposure);
    contrast_->setValue(edit.effects.contrast);
    highlights_->setValue(edit.effects.highlights);
    shadows_->setValue(edit.effects.shadows);
    temperature_->setValue(edit.effects.temperature);
    tint_->setValue(edit.effects.tint);
    saturation_->setValue(edit.effects.saturation);
    clarity_->setValue(edit.effects.clarity);
    spinForTest(QStringLiteral("acrLocalFlow"))->setValue(edit.flow);
    spinForTest(QStringLiteral("acrLocalDensity"))->setValue(edit.density);
    spinForTest(QStringLiteral("acrLocalAngle"))->setValue(edit.angle);
    spinForTest(QStringLiteral("acrLocalLow"))->setValue(edit.low);
    spinForTest(QStringLiteral("acrLocalHigh"))->setValue(edit.high);
    spinForTest(QStringLiteral("acrLocalTolerance"))->setValue(edit.tolerance);
    spinForTest(QStringLiteral("acrLocalWhites"))->setValue(edit.whites);
    spinForTest(QStringLiteral("acrLocalBlacks"))->setValue(edit.blacks);
    spinForTest(QStringLiteral("acrLocalTexture"))->setValue(edit.texture);
    spinForTest(QStringLiteral("acrLocalDehaze"))->setValue(edit.dehaze);
    spinForTest(QStringLiteral("acrLocalSharpness"))->setValue(edit.sharpness);
    spinForTest(QStringLiteral("acrLocalNoise"))->setValue(edit.noise);
    spinForTest(QStringLiteral("acrLocalMoire"))->setValue(edit.moire);
    spinForTest(QStringLiteral("acrLocalDefringe"))->setValue(edit.defringe);
    spinForTest(QStringLiteral("acrLocalAmount"))->setValue(edit.amount);
    autoMask_->setChecked(edit.autoMask);
    invert_->setChecked(edit.invert);
    range_->setCurrentIndex(int(edit.range));
    color_ = QColor::fromRgb(uint(edit.color));
    wash_ = QColor::fromRgb(uint(edit.wash));
}
void AcrToolOptions::store(AcrRawLocal& edit) const
{
    edit.radius = size_->value();
    edit.feather = feather_->value();
    edit.effects.exposure = exposure_->value();
    edit.effects.contrast = contrast_->value();
    edit.effects.highlights = highlights_->value();
    edit.effects.shadows = shadows_->value();
    edit.effects.temperature = temperature_->value();
    edit.effects.tint = tint_->value();
    edit.effects.saturation = saturation_->value();
    edit.effects.clarity = clarity_->value();
    edit.flow = spinForTest(QStringLiteral("acrLocalFlow"))->value();
    edit.density = spinForTest(QStringLiteral("acrLocalDensity"))->value();
    edit.angle = spinForTest(QStringLiteral("acrLocalAngle"))->value();
    edit.low = spinForTest(QStringLiteral("acrLocalLow"))->value();
    edit.high = spinForTest(QStringLiteral("acrLocalHigh"))->value();
    edit.tolerance = spinForTest(QStringLiteral("acrLocalTolerance"))->value();
    edit.whites = spinForTest(QStringLiteral("acrLocalWhites"))->value();
    edit.blacks = spinForTest(QStringLiteral("acrLocalBlacks"))->value();
    edit.texture = spinForTest(QStringLiteral("acrLocalTexture"))->value();
    edit.dehaze = spinForTest(QStringLiteral("acrLocalDehaze"))->value();
    edit.sharpness = spinForTest(QStringLiteral("acrLocalSharpness"))->value();
    edit.noise = spinForTest(QStringLiteral("acrLocalNoise"))->value();
    edit.moire = spinForTest(QStringLiteral("acrLocalMoire"))->value();
    edit.defringe = spinForTest(QStringLiteral("acrLocalDefringe"))->value();
    edit.amount = spinForTest(QStringLiteral("acrLocalAmount"))->value();
    edit.autoMask = autoMask_->isChecked();
    edit.invert = invert_->isChecked();
    edit.range = range_->currentIndex();
    edit.color = color_.rgb() & 0xffffff;
    edit.wash = wash_.rgb() & 0xffffff;
}

void AcrToolOptions::load(const AcrRawSpot& edit)
{
    const QSignalBlocker guard(this);
    size_->setValue(edit.radius);
    feather_->setValue(edit.feather);
    spinForTest(QStringLiteral("acrLocalOpacity"))->setValue(edit.opacity);
    clone_->setChecked(edit.mode);
}
void AcrToolOptions::store(AcrRawSpot& edit) const
{
    edit.radius = size_->value();
    edit.feather = feather_->value();
    edit.opacity = spinForTest(QStringLiteral("acrLocalOpacity"))->value();
    edit.mode = clone_->isChecked();
}

void AcrToolOptions::load(const AcrRawRedEye& edit)
{
    const QSignalBlocker guard(this);
    pupil_->setValue(edit.pupil);
    darken_->setValue(edit.darken);
    spinForTest(QStringLiteral("acrLocalLightX"))->setValue(edit.lightX);
    spinForTest(QStringLiteral("acrLocalLightY"))->setValue(edit.lightY);
    pet_->setChecked(edit.pet);
    catchlight_->setChecked(edit.catchlight);
}
void AcrToolOptions::store(AcrRawRedEye& edit) const
{
    edit.pupil = pupil_->value();
    edit.darken = darken_->value();
    edit.lightX = spinForTest(QStringLiteral("acrLocalLightX"))->value();
    edit.lightY = spinForTest(QStringLiteral("acrLocalLightY"))->value();
    edit.pet = pet_->isChecked();
    edit.catchlight = catchlight_->isChecked();
}

double AcrToolOptions::exposure() const
{
    return exposure_->value();
}
double AcrToolOptions::contrast() const
{
    return contrast_->value();
}
double AcrToolOptions::highlights() const
{
    return highlights_->value();
}
double AcrToolOptions::shadows() const
{
    return shadows_->value();
}
double AcrToolOptions::saturation() const
{
    return saturation_->value();
}
double AcrToolOptions::temperature() const
{
    return temperature_->value();
}
double AcrToolOptions::tint() const
{
    return tint_->value();
}
double AcrToolOptions::clarity() const
{
    return clarity_->value();
}
double AcrToolOptions::size() const
{
    return size_->value();
}
double AcrToolOptions::feather() const
{
    return feather_->value();
}
double AcrToolOptions::pupil() const
{
    return pupil_->value();
}
double AcrToolOptions::darken() const
{
    return darken_->value();
}

AcrRawLocalEffects AcrToolOptions::localEffects() const
{
    AcrRawLocalEffects effects;
    effects.exposure = exposure();
    effects.contrast = contrast();
    effects.highlights = highlights();
    effects.shadows = shadows();
    effects.saturation = saturation();
    effects.temperature = temperature();
    effects.tint = tint();
    effects.clarity = clarity();
    return effects;
}

QDoubleSpinBox* AcrToolOptions::spinForTest(const QString& name) const
{
    return findChild<QDoubleSpinBox*>(name);
}

} // namespace pictura

#include "moc_acr_tool_options.cpp"
