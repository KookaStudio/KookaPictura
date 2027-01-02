#include "acr_panels.h"
#include "acr_settings.h"

#include <QtWidgets/QComboBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>

namespace pictura {
namespace {
const QList<int> versions = {2012, 2010, 2003, 2017, 2018};
}

AcrCalibrationPanel::AcrCalibrationPanel(AcrSettings* settings, QWidget* parent)
    : AcrPanel(settings, parent)
{
    settingKeys_ << acr::ProcessVersion;
    auto* column = new QVBoxLayout(this);
    column->setContentsMargins(0, 0, 0, 0);

    addSection(column, tr("Process"));
    auto* processRow = new QHBoxLayout;
    processRow->addWidget(new QLabel(tr("Process"), this));
    auto* process = new QComboBox(this);
    process->setObjectName(QStringLiteral("acrProcess"));
    process->addItems(
        {tr("3 (2012)"), tr("2 (2010)"), tr("1 (2003)"), tr("4 (2017)"), tr("5 (2018)")});
    const int version = settings_->intValue(acr::ProcessVersion, 2012);
    process->setCurrentIndex(qMax(0, int(versions.indexOf(version))));
    process->setToolTip(tr("Pictura approximation of process version tone recovery"));
    connect(process, &QComboBox::currentIndexChanged, this, [this](int index) {
        settings_->setInt(acr::ProcessVersion, versions.value(index, 2012));
        emit changed();
    });
    processRow->addStretch(1);
    processRow->addWidget(process);
    column->addLayout(processRow);

    addSlider(column, acr::ShadowTint, tr("Shadows Tint"), -100, 100, 0, 0,
              {Qt::green, Qt::gray, Qt::magenta});

    addSection(column, tr("Primary"));
    addSlider(column, acr::RedHue, tr("Red Hue"), -100, 100, 0, 0,
              {Qt::magenta, Qt::red, Qt::yellow});
    addSlider(column, acr::RedSat, tr("Red Saturation"), -100, 100, 0, 0, {Qt::gray, Qt::red});
    addSlider(column, acr::GreenHue, tr("Green Hue"), -100, 100, 0, 0,
              {Qt::yellow, Qt::green, Qt::cyan});
    addSlider(column, acr::GreenSat, tr("Green Saturation"), -100, 100, 0, 0,
              {Qt::gray, Qt::green});
    addSlider(column, acr::BlueHue, tr("Blue Hue"), -100, 100, 0, 0,
              {Qt::cyan, Qt::blue, Qt::magenta});
    addSlider(column, acr::BlueSat, tr("Blue Saturation"), -100, 100, 0, 0, {Qt::gray, Qt::blue});
    column->addStretch(1);
}

void AcrCalibrationPanel::reloadFromSettings()
{
    AcrPanel::reloadFromSettings();
    auto* process = findChild<QComboBox*>(QStringLiteral("acrProcess"));
    if (process) {
        const int version = settings_->intValue(acr::ProcessVersion, 2012);
        process->blockSignals(true);
        process->setCurrentIndex(qMax(0, int(versions.indexOf(version))));
        process->blockSignals(false);
    }
}

} // namespace pictura
