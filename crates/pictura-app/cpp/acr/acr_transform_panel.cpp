#include "acr_panels.h"
#include "acr_settings.h"

#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

AcrTransformPanel::AcrTransformPanel(AcrSettings* settings, QWidget* parent)
    : AcrPanel(settings, parent)
{
    settingKeys_ << acr::PerspectiveUpright;
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);

    addSection(column, tr("Upright"));
    auto* uprightRow = new QHBoxLayout;
    uprightRow->addWidget(new QLabel(tr("Upright"), this));
    uprightRow->addStretch(1);
    auto* upright = new QComboBox(this);
    upright->setObjectName(QStringLiteral("acrUpright"));
    upright->addItems({tr("Off"), tr("Auto"), tr("Level"), tr("Vertical"), tr("Full")});
    upright->setCurrentIndex(qBound(0, settings_->intValue(acr::PerspectiveUpright, 0), 4));
    uprightRow->addWidget(upright);
    column->addLayout(uprightRow);
    connect(upright, &QComboBox::currentIndexChanged, this, [this](int index) {
        settings_->setInt(acr::PerspectiveUpright, index);
        emit changed();
    });

    addSection(column, tr("Transform"));
    addSlider(column, acr::PerspectiveVertical, tr("Vertical"), -100, 100, 0, 0);
    addSlider(column, acr::PerspectiveHorizontal, tr("Horizontal"), -100, 100, 0, 0);
    addSlider(column, acr::PerspectiveRotate, tr("Rotate"), -10, 10, 1, 0);
    addSlider(column, acr::PerspectiveAspect, tr("Aspect"), -100, 100, 0, 0);
    addSlider(column, acr::PerspectiveScale, tr("Scale"), 50, 200, 0, 100);
    addSlider(column, acr::PerspectiveOffsetX, tr("X Offset"), -100, 100, 0, 0);
    addSlider(column, acr::PerspectiveOffsetY, tr("Y Offset"), -100, 100, 0, 0);
    auto* note = new QLabel(tr("Upright and perspective are approximate; use Vertical and Horizontal to correct keystone."), this);
    note->setWordWrap(true);
    column->addWidget(note);
    column->addStretch(1);
}

void AcrTransformPanel::reloadFromSettings()
{
    AcrPanel::reloadFromSettings();
    if (auto* upright = findChild<QComboBox*>(QStringLiteral("acrUpright"))) {
        const bool blocked = upright->blockSignals(true);
        upright->setCurrentIndex(qBound(0, settings_->intValue(acr::PerspectiveUpright, 0), 4));
        upright->blockSignals(blocked);
    }
}

} // namespace pictura
