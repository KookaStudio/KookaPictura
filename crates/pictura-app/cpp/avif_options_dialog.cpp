#include "avif_options_dialog.h"

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

AvifOptionsDialog::AvifOptionsDialog(const SaveFormatOptions& initial, QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("avifOptionsDialog"));
    setWindowTitle(tr("AVIF Options"));
    auto* root = new QVBoxLayout(this);
    auto* form = new QFormLayout;

    auto* qualityRow = new QHBoxLayout;
    qualitySlider_ = new QSlider(Qt::Horizontal, this);
    qualitySlider_->setObjectName(QStringLiteral("avifOptionsQualitySlider"));
    qualitySlider_->setRange(0, 100);
    quality_ = new QSpinBox(this);
    quality_->setObjectName(QStringLiteral("avifOptionsQuality"));
    quality_->setRange(0, 100);
    connect(qualitySlider_, &QSlider::valueChanged, quality_, &QSpinBox::setValue);
    connect(quality_, &QSpinBox::valueChanged, qualitySlider_, &QSlider::setValue);
    quality_->setValue(qBound(0, initial.avifQuality, 100));
    qualityRow->addWidget(qualitySlider_, 1);
    qualityRow->addWidget(quality_);
    form->addRow(tr("Quality:"), qualityRow);

    speed_ = new QSlider(Qt::Horizontal, this);
    speed_->setObjectName(QStringLiteral("avifOptionsSpeed"));
    speed_->setRange(0, 10);
    speed_->setTickPosition(QSlider::TicksBelow);
    speed_->setValue(qBound(0, initial.avifSpeed, 10));
    speed_->setToolTip(tr("Slower speeds make smaller files"));
    form->addRow(tr("Speed:"), speed_);

    chroma_ = new QComboBox(this);
    chroma_->setObjectName(QStringLiteral("avifOptionsChroma"));
    chroma_->addItem(tr("4:4:4 (Best Quality)"));
    chroma_->addItem(tr("4:2:0 (Smaller File)"));
    chroma_->setCurrentIndex(initial.avifChroma444 ? 0 : 1);
    form->addRow(tr("Chroma:"), chroma_);
    root->addLayout(form);

    lossless_ = new QCheckBox(tr("Near Lossless"), this);
    lossless_->setObjectName(QStringLiteral("avifOptionsLossless"));
    lossless_->setToolTip(tr("Full colour resolution at the finest quantizer: "
                             "each sample stays within one step of the original"));
    const auto syncLossless = [this](bool on) {
        qualitySlider_->setEnabled(!on);
        quality_->setEnabled(!on);
        chroma_->setEnabled(!on);
    };
    connect(lossless_, &QCheckBox::toggled, this, syncLossless);
    lossless_->setChecked(initial.avifLossless);
    syncLossless(initial.avifLossless);
    root->addWidget(lossless_);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &AvifOptionsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &AvifOptionsDialog::reject);
    root->addWidget(buttons);
    setMinimumWidth(340);
}

int AvifOptionsDialog::quality() const
{
    return quality_->value();
}

int AvifOptionsDialog::speed() const
{
    return speed_->value();
}

bool AvifOptionsDialog::lossless() const
{
    return lossless_->isChecked();
}

bool AvifOptionsDialog::chroma444() const
{
    return chroma_->currentIndex() == 0;
}

} // namespace pictura

#include "moc_avif_options_dialog.cpp"
