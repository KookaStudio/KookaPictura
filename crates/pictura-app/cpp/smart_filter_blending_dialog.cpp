#include "smart_filter_blending_dialog.h"
#include "panels/jump_slider.h"

#include "blend_modes.h"

#include "api/layers_bridge.h"

#include <QtGui/QStandardItemModel>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>
#include <QtWidgets/QWidget>

namespace pictura {

SmartFilterBlendingDialog::SmartFilterBlendingDialog(PictureView& view, const QString& path,
                                                     int index, QWidget* parent)
    : QDialog(parent)
    , view_(&view)
    , path_(path)
    , index_(index)
{
    setWindowTitle(tr("Edit Smart Filter Blending Options"));
    setFixedSize(320, 190);

    auto* outer = new QVBoxLayout(this);
    auto* form = new QFormLayout;

    mode_ = new QComboBox(this);
    mode_->setObjectName(QStringLiteral("smartFilterBlendMode"));
    for (const BlendEntry& entry : blendModes()) {
        mode_->addItem(entry.displayName(), entry.key);
    }
    if (auto* model = qobject_cast<QStandardItemModel*>(mode_->model())) {
        for (int i = 0; i < mode_->count(); ++i) {
            const QString key = mode_->itemData(i).toString();
            if (!smart_filter_blend_mode_allowed(view, key)) {
                if (auto* item = model->item(i)) {
                    item->setEnabled(false);
                }
            }
        }
    }
    const int current = mode_->findData(layer_smart_filter_blend_mode(view, path_, index_));
    mode_->setCurrentIndex(current >= 0 ? current : 0);
    form->addRow(tr("Mode:"), mode_);

    auto* opacityRow = new QWidget(this);
    auto* opacityLayout = new QHBoxLayout(opacityRow);
    opacityLayout->setContentsMargins(0, 0, 0, 0);
    opacitySlider_ = new JumpSlider(Qt::Horizontal, opacityRow);
    opacitySlider_->setObjectName(QStringLiteral("smartFilterBlendOpacitySlider"));
    opacitySlider_->setRange(0, 100);
    opacityLayout->addWidget(opacitySlider_, 1);
    opacity_ = new QSpinBox(opacityRow);
    opacity_->setObjectName(QStringLiteral("smartFilterBlendOpacity"));
    opacity_->setRange(0, 100);
    opacity_->setSuffix(QStringLiteral(" %"));
    opacity_->setValue(layer_smart_filter_opacity(view, path_, index_));
    opacitySlider_->setValue(opacity_->value());
    opacityLayout->addWidget(opacity_);
    form->addRow(tr("Opacity:"), opacityRow);

    outer->addLayout(form);

    preview_ = new QCheckBox(tr("Preview"), this);
    preview_->setObjectName(QStringLiteral("smartFilterBlendPreview"));
    preview_->setChecked(true);
    outer->addWidget(preview_);
    outer->addStretch();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    buttons->button(QDialogButtonBox::Ok)->setObjectName(QStringLiteral("smartFilterBlendOk"));
    buttons->button(QDialogButtonBox::Cancel)
        ->setObjectName(QStringLiteral("smartFilterBlendCancel"));
    outer->addWidget(buttons);

    connect(opacitySlider_, &QSlider::valueChanged, opacity_, &QSpinBox::setValue);
    connect(opacity_, QOverload<int>::of(&QSpinBox::valueChanged), opacitySlider_,
            &QSlider::setValue);
    connect(opacity_, QOverload<int>::of(&QSpinBox::valueChanged), this,
            [this](int) { preview(); });
    connect(mode_, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            [this](int) { preview(); });
    connect(preview_, &QCheckBox::toggled, this, [this](bool on) {
        if (on) {
            preview();
        } else {
            smart_filter_blend_cancel(*view_);
        }
    });
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

SmartFilterBlendingDialog::~SmartFilterBlendingDialog()
{
    if (!applied_) {
        smart_filter_blend_cancel(*view_);
    }
}

int SmartFilterBlendingDialog::opacity() const
{
    return opacity_->value();
}

QString SmartFilterBlendingDialog::modeKey() const
{
    return mode_->currentData().toString();
}

void SmartFilterBlendingDialog::preview()
{
    if (preview_->isChecked()) {
        smart_filter_blend_preview(*view_, path_, index_, opacity_->value(), modeKey());
    }
}

bool SmartFilterBlendingDialog::apply()
{
    if (!smart_filter_blend_apply(*view_, path_, index_, opacity_->value(), modeKey())) {
        return false;
    }
    applied_ = true;
    return true;
}

void SmartFilterBlendingDialog::reject()
{
    if (!applied_) {
        smart_filter_blend_cancel(*view_);
    }
    QDialog::reject();
}

} // namespace pictura

#include "moc_smart_filter_blending_dialog.cpp"
