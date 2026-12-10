#include "layer_new_dialog.h"
#include <QtCore/QCoreApplication>
#include "blend_modes.h"
#include "dialogs.h"

#include "panels/layers_panel_internal.h"
#include "panels/numeric_field.h"

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QLineEdit>

namespace pictura {

LayerNewDialog::LayerNewDialog(bool group, QWidget* parent, PictureView* view)
    : QDialog(parent)
    , group_(group)
{
    setWindowTitle(group ? QStringLiteral("New Group") : QStringLiteral("New Layer"));

    nameEdit_ = new QLineEdit(this);
    nameEdit_->setObjectName(QStringLiteral("layerNewName"));

    colorCombo_ = new QComboBox(this);
    colorCombo_->setObjectName(QStringLiteral("layerNewColor"));
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "None"), 0);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Red"), 1);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Orange"), 2);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Yellow"), 3);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Green"), 4);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Blue"), 5);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Violet"), 6);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Gray"), 7);

    modeCombo_ = new QComboBox(this);
    modeCombo_->setObjectName(QStringLiteral("layerNewMode"));
    for (const BlendEntry& entry : allowedBlendModes(view)) {
        modeCombo_->addItem(entry.displayName(), entry.key);
    }

    NumericFieldConfig opacityConfig;
    opacityConfig.minimum = 0;
    opacityConfig.maximum = 255;
    opacityConfig.decimals = 0;
    opacityConfig.objectName = QStringLiteral("layerNewOpacity");
    opacitySpin_ = new NumericField(QString(), opacityConfig, this);
    opacitySpin_->setValue(255);

    if (!group_) {
        neutralCheck_ = new QCheckBox(QCoreApplication::translate("PicturaUi", "Fill With Mode-Neutral Color"), this);
        neutralCheck_->setObjectName(QStringLiteral("layerNewNeutral"));
        clippingCheck_ =
            new QCheckBox(QCoreApplication::translate("PicturaUi", "Use Previous Layer to Create Clipping Mask"), this);
        clippingCheck_->setObjectName(QStringLiteral("layerNewClipping"));
    }

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &LayerNewDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &LayerNewDialog::reject);

    auto* form = new QFormLayout(this);
    form->addRow(QCoreApplication::translate("PicturaUi", "Name:"), nameEdit_);
    form->addRow(QCoreApplication::translate("PicturaUi", "Color:"), colorCombo_);
    form->addRow(QCoreApplication::translate("PicturaUi", "Mode:"), modeCombo_);
    form->addRow(QCoreApplication::translate("PicturaUi", "Opacity:"), opacitySpin_);
    if (neutralCheck_) {
        form->addRow(neutralCheck_);
    }
    if (clippingCheck_) {
        form->addRow(clippingCheck_);
    }
    form->addRow(buttons);

    connect(modeCombo_, &QComboBox::currentIndexChanged, this,
            [this](int) { syncNeutralForMode(); });
    syncNeutralForMode();
}

void LayerNewDialog::syncNeutralForMode()
{
    if (!neutralCheck_) {
        return;
    }
    // The engine's `neutral_color` decides which modes have a neutral fill.
    const QString key = modeCombo_->currentData().toString();
    bool available = false;
    for (const BlendEntry& entry : blendModes()) {
        if (entry.key == key) {
            available = entry.hasNeutral;
            break;
        }
    }
    neutralCheck_->setEnabled(available);
    if (!available) {
        neutralCheck_->setChecked(false);
    }
}

LayerNewDialog::LayerNewDialog(const QString& defaultName, QWidget* parent)
    : QDialog(parent)
    , nameColorOnly_(true)
{
    setWindowTitle(QStringLiteral("Layer from Background"));
    nameEdit_ = new QLineEdit(defaultName, this);
    colorCombo_ = new QComboBox(this);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "None"), 0);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Red"), 1);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Orange"), 2);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Yellow"), 3);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Green"), 4);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Blue"), 5);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Violet"), 6);
    colorCombo_->addItem(QCoreApplication::translate("PicturaUi", "Gray"), 7);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &LayerNewDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &LayerNewDialog::reject);

    auto* form = new QFormLayout(this);
    form->addRow(QCoreApplication::translate("PicturaUi", "Name:"), nameEdit_);
    form->addRow(QCoreApplication::translate("PicturaUi", "Color:"), colorCombo_);
    form->addRow(buttons);
}

LayerNewSpec LayerNewDialog::spec() const
{
    LayerNewSpec result;
    result.name = nameEdit_->text();
    result.color = colorCombo_->currentData().toInt();
    result.blend = modeCombo_ ? modeCombo_->currentData().toString() : QStringLiteral("norm");
    result.opacity = opacitySpin_ ? qRound(opacitySpin_->value()) : 255;
    result.neutralFill = neutralCheck_ && neutralCheck_->isChecked();
    result.clipping = clippingCheck_ && clippingCheck_->isChecked();
    return result;
}

bool LayerNewDialog::getNameColor(QWidget* parent, const QString& defaultName, LayerNewSpec* out)
{
    LayerNewDialog dialog(defaultName, parent);
    if (runDialog(dialog, parent) != QDialog::Accepted) {
        return false;
    }
    *out = dialog.spec();
    return true;
}

bool LayerNewDialog::get(bool group, QWidget* parent, LayerNewSpec* out,
                         const QString& defaultName, PictureView* view)
{
    LayerNewDialog dialog(group, parent, view);
    if (!defaultName.isEmpty()) {
        dialog.nameEdit_->setText(defaultName);
    }
    if (runDialog(dialog, parent) != QDialog::Accepted) {
        return false;
    }
    *out = dialog.spec();
    return true;
}

bool LayerNewDialog::getContentLayer(QWidget* parent, LayerNewSpec* out,
                                     const QString& defaultName, PictureView* view)
{
    LayerNewDialog dialog(false, parent, view);
    dialog.dropNeutralFill();
    dialog.nameEdit_->setText(defaultName);
    dialog.nameEdit_->selectAll();
    dialog.nameEdit_->setFocus();
    if (runDialog(dialog, parent) != QDialog::Accepted) {
        return false;
    }
    *out = dialog.spec();
    return true;
}

void LayerNewDialog::dropNeutralFill()
{
    if (!neutralCheck_) {
        return;
    }
    if (auto* form = qobject_cast<QFormLayout*>(layout())) {
        form->removeRow(neutralCheck_);
    } else {
        delete neutralCheck_;
    }
    neutralCheck_ = nullptr;
}

bool LayerNewDialog::neutralEnabledForTest() const
{
    return neutralCheck_ && neutralCheck_->isEnabled();
}

bool LayerNewDialog::clippingVisibleForTest() const
{
    return clippingCheck_ != nullptr;
}

void LayerNewDialog::setModeForTest(const QString& blendKey)
{
    const int index = modeCombo_->findData(blendKey);
    if (index >= 0) {
        modeCombo_->setCurrentIndex(index);
    }
}

} // namespace pictura

#include "moc_layer_new_dialog.cpp"
