#include "brush_preset_picker.h"

#include "icons.h"
#include "tools.h"

#include <QtCore/QSignalBlocker>
#include <QtGui/QIcon>
#include <QtGui/QStandardItemModel>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>

namespace pictura {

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

void BrushPresetPicker::buildHealingSizeInput(QGridLayout* layout)
{
    pressureControlLabel_ = new QLabel(tr("Size Control:"), tipControls_);
    pressureControl_ = new QComboBox(tipControls_);
    pressureControl_->setObjectName(QStringLiteral("brushPickerSizePressure"));
    pressureControlLabel_->setBuddy(pressureControl_);
    layout->addWidget(pressureControlLabel_, 5, 0);
    layout->addWidget(pressureControl_, 5, 1);

    pressureWarning_ = new QLabel(tipControls_);
    pressureWarning_->setObjectName(QStringLiteral("brushPickerPressureWarning"));
    pressureWarning_->setPixmap(icon(QStringLiteral("layercomps.warning")).pixmap(16, 16));
    layout->addWidget(pressureWarning_, 5, 2);

    connect(pressureControl_, &QComboBox::currentIndexChanged, this, [this](int index) {
        if (updating_ || !paint_ || !controller_ || index < 0) {
            return;
        }
        const int input = pressureControl_->itemData(index).toInt();
        if (controller_->activeTool() == ToolId::HealingBrush) {
            auto* healing = controller_->optionsFor<HealingGroup>(ToolId::HealingBrush);
            auto options = healing->get();
            options.sizeInput = input;
            healing->set(options);
        } else {
            paint_->setPressureSize(input == HealingOptions::PenPressure);
            syncHealingSizeInput(true);
        }
    });
    if (controller_) {
        const auto refresh = [this] {
            if (isVisible()) {
                const ToolId tool = controller_->activeTool();
                syncHealingSizeInput(tool == ToolId::HealingBrush || tool == ToolId::SpotHealingBrush);
            }
        };
        connect(controller_, &ToolController::healingOptionsChanged, this, refresh);
        connect(controller_, &ToolController::tabletSizeInputChanged, this, refresh);
        connect(controller_, &ToolController::paintSettingsChanged, this, refresh);
    }
}

void BrushPresetPicker::syncHealingSizeInput(bool healing)
{
    pressureControlLabel_->setVisible(healing);
    pressureControl_->setVisible(healing);
    pressureWarning_->hide();
    if (!healing || !controller_ || !paint_) {
        return;
    }
    const QSignalBlocker block(pressureControl_);
    const bool full = controller_->activeTool() == ToolId::HealingBrush;
    const auto* options = controller_->optionsFor<HealingGroup>(ToolId::HealingBrush);
    if (pressureControl_->count() != (full ? 4 : 2)) {
        pressureControl_->clear();
        pressureControl_->addItem(tr("Off"), HealingOptions::Off);
        if (full) {
            pressureControl_->addItem(tr("Dial"), HealingOptions::Dial);
            if (auto* model = qobject_cast<QStandardItemModel*>(pressureControl_->model())) {
                model->item(1)->setEnabled(false);
                model->item(1)->setToolTip(tr("Dial input is not available"));
            }
        }
        pressureControl_->addItem(tr("Pen Pressure"), HealingOptions::PenPressure);
        if (full) {
            pressureControl_->addItem(tr("Stylus Wheel"), HealingOptions::StylusWheel);
        }
    }
    int input = full ? options->get().sizeInput
                     : paint_->pressureSize() ? HealingOptions::PenPressure : HealingOptions::Off;
    pressureControl_->setCurrentIndex(pressureControl_->findData(input));
    if (full && paint_->pressureSize()) {
        input = HealingOptions::PenPressure;
    }
    QString warning;
    if (input == HealingOptions::PenPressure && !controller_->hasTabletPressure()) {
        warning = tr("Pen pressure is unavailable on this device. The brush uses the full size.");
    } else if (input == HealingOptions::StylusWheel && !controller_->hasTabletWheel()) {
        warning = tr("Stylus wheel is unavailable on this device. The brush uses the full size.");
    } else if (input == HealingOptions::Dial) {
        warning = tr("Dial input is not available. The brush uses the full size.");
    }
    pressureWarning_->setToolTip(warning);
    pressureWarning_->setAccessibleName(warning);
    pressureWarning_->setVisible(!warning.isEmpty());
}

} // namespace pictura
