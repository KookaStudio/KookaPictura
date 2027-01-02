#include "acr_panels.h"
#include "acr_settings.h"

#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

AcrEffectsPanel::AcrEffectsPanel(AcrSettings* settings, QWidget* parent)
    : AcrPanel(settings, parent)
{
    settingKeys_ << acr::PcvStyle;
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);

    addSection(column, tr("Grain"));
    addSlider(column, acr::GrainAmount, tr("Amount"), 0, 100, 0, 0);
    addSlider(column, acr::GrainSize, tr("Size"), 0, 100, 0, 25);
    addSlider(column, acr::GrainFrequency, tr("Roughness"), 0, 100, 0, 50);

    addSection(column, tr("Post Crop Vignetting"));
    auto* styleRow = new QHBoxLayout;
    styleRow->addWidget(new QLabel(tr("Style"), this));
    styleRow->addStretch(1);
    auto* styleCombo = new QComboBox(this);
    styleCombo->setObjectName(QStringLiteral("acrPcvStyle"));
    styleCombo->addItems({tr("Highlight Priority"), tr("Color Priority"), tr("Paint Overlay")});
    styleCombo->setCurrentIndex(qBound(0, settings_->intValue(acr::PcvStyle, 0), 2));
    styleRow->addWidget(styleCombo);
    column->addLayout(styleRow);
    connect(styleCombo, &QComboBox::currentIndexChanged, this, [this](int index) {
        settings_->setInt(acr::PcvStyle, index);
        emit changed();
    });

    AcrSlider* amount = addSlider(column, acr::PcvAmount, tr("Amount"), -100, 100, 0, 0);
    addSlider(column, acr::PcvMidpoint, tr("Midpoint"), 0, 100, 0, 50);
    addSlider(column, acr::PcvRoundness, tr("Roundness"), -100, 100, 0, 0);
    addSlider(column, acr::PcvFeather, tr("Feather"), 0, 100, 0, 50);
    addSlider(column, acr::PcvHighlights, tr("Highlights"), 0, 100, 0, 0);

    styleCombo->setEnabled(amount->value() != 0.0);
    connect(amount, &AcrSlider::valueChanged, styleCombo,
            [styleCombo, amount] { styleCombo->setEnabled(amount->value() != 0.0); });

    column->addStretch(1);
    connect(this, &AcrPanel::changed, this, &AcrEffectsPanel::syncEnabled);
    syncEnabled();
}

void AcrEffectsPanel::syncEnabled()
{
    const bool grain = settings_->intValue(acr::GrainAmount) > 0;
    for (const auto& key : {acr::GrainSize, acr::GrainFrequency})
        findChild<AcrSlider*>(QString::fromLatin1(key))->setEnabled(grain);
    const int amount = settings_->intValue(acr::PcvAmount);
    for (const auto& key : {acr::PcvMidpoint, acr::PcvRoundness, acr::PcvFeather})
        findChild<AcrSlider*>(QString::fromLatin1(key))->setEnabled(amount != 0);
    findChild<AcrSlider*>(QString::fromLatin1(acr::PcvHighlights))
        ->setEnabled(amount < 0 && settings_->intValue(acr::PcvStyle) != 2);
}

void AcrEffectsPanel::reloadFromSettings()
{
    AcrPanel::reloadFromSettings();
    syncEnabled();
    auto* style = findChild<QComboBox*>(QStringLiteral("acrPcvStyle"));
    auto* amount = findChild<AcrSlider*>(QString::fromLatin1(acr::PcvAmount));
    if (style) {
        style->blockSignals(true);
        style->setCurrentIndex(qBound(0, settings_->intValue(acr::PcvStyle, 0), 2));
        style->blockSignals(false);
        if (amount) {
            style->setEnabled(amount->value() != 0.0);
        }
    }
}

} // namespace pictura
