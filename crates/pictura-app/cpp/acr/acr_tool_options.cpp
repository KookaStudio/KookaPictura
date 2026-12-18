#include "acr_tool_options.h"

#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

namespace {

QDoubleSpinBox* addSpin(QGridLayout* grid, int row, int col, const QString& label,
                        const QString& name, double min, double max, int decimals,
                        double value, QWidget* parent)
{
    auto* caption = new QLabel(label, parent);
    auto* spin = new QDoubleSpinBox(parent);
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

    localRow_ = new QWidget(this);
    auto* localGrid = new QGridLayout(localRow_);
    localGrid->setContentsMargins(0, 0, 0, 0);
    localGrid->setHorizontalSpacing(6);
    localGrid->setVerticalSpacing(1);
    exposure_ = addSpin(localGrid, 0, 0, tr("Exposure"), QStringLiteral("acrLocalExposure"),
                        -5.0, 5.0, 2, 0.0, localRow_);
    contrast_ = addSpin(localGrid, 0, 1, tr("Contrast"), QStringLiteral("acrLocalContrast"),
                        -100.0, 100.0, 0, 0.0, localRow_);
    highlights_ = addSpin(localGrid, 0, 2, tr("Highlights"),
                          QStringLiteral("acrLocalHighlights"), -100.0, 100.0, 0, 0.0,
                          localRow_);
    shadows_ = addSpin(localGrid, 0, 3, tr("Shadows"), QStringLiteral("acrLocalShadows"),
                       -100.0, 100.0, 0, 0.0, localRow_);
    saturation_ = addSpin(localGrid, 1, 0, tr("Saturation"),
                          QStringLiteral("acrLocalSaturation"), -100.0, 100.0, 0, 0.0,
                          localRow_);
    temperature_ = addSpin(localGrid, 1, 1, tr("Temp"),
                           QStringLiteral("acrLocalTemperature"), -100.0, 100.0, 0, 0.0,
                           localRow_);
    tint_ = addSpin(localGrid, 1, 2, tr("Tint"), QStringLiteral("acrLocalTint"), -100.0,
                    100.0, 0, 0.0, localRow_);
    clarity_ = addSpin(localGrid, 1, 3, tr("Clarity"), QStringLiteral("acrLocalClarity"),
                       -100.0, 100.0, 0, 0.0, localRow_);
    root->addWidget(localRow_);

    brushRow_ = new QWidget(this);
    auto* brushGrid = new QGridLayout(brushRow_);
    brushGrid->setContentsMargins(0, 0, 0, 0);
    brushGrid->setHorizontalSpacing(6);
    brushGrid->setVerticalSpacing(1);
    size_ = addSpin(brushGrid, 0, 0, tr("Size"), QStringLiteral("acrToolSize"), 0.005, 0.5, 3,
                    0.03, brushRow_);
    size_->setSingleStep(0.005);
    feather_ = addSpin(brushGrid, 0, 1, tr("Feather"), QStringLiteral("acrToolFeather"), 0.0,
                       1.0, 2, 0.5, brushRow_);
    feather_->setSingleStep(0.05);
    root->addWidget(brushRow_);

    eyeRow_ = new QWidget(this);
    auto* eyeGrid = new QGridLayout(eyeRow_);
    eyeGrid->setContentsMargins(0, 0, 0, 0);
    eyeGrid->setHorizontalSpacing(6);
    eyeGrid->setVerticalSpacing(1);
    pupil_ = addSpin(eyeGrid, 0, 0, tr("Pupil Size"), QStringLiteral("acrRedPupil"), 0.0,
                     100.0, 0, 50.0, eyeRow_);
    darken_ = addSpin(eyeGrid, 0, 1, tr("Darken"), QStringLiteral("acrRedDarken"), 0.0, 100.0,
                      0, 50.0, eyeRow_);
    root->addWidget(eyeRow_);
    for (QDoubleSpinBox* spin : findChildren<QDoubleSpinBox*>()) {
        connect(spin, QOverload<double>::of(&QDoubleSpinBox::valueChanged), this,
                [this](double) { emit optionsChanged(); });
    }
    setActiveTool(AcrTool::Zoom);
}

void AcrToolOptions::setActiveTool(AcrTool tool)
{
    const bool local = tool == AcrTool::AdjustmentBrush || tool == AcrTool::GraduatedFilter
        || tool == AcrTool::RadialFilter;
    const bool brush = tool == AcrTool::AdjustmentBrush || tool == AcrTool::SpotRemoval;
    const bool eye = tool == AcrTool::RedEye;
    localRow_->setVisible(local);
    brushRow_->setVisible(brush);
    if (tool == AcrTool::SpotRemoval) {
        size_->setValue(0.03);
    } else if (tool == AcrTool::AdjustmentBrush) {
        size_->setValue(qMax(0.02, size_->value()));
    }
    const bool any = local || brush || eye;
    setVisible(any);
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
