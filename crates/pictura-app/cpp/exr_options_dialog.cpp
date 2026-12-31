#include "exr_options_dialog.h"

#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

ExrOptionsDialog::ExrOptionsDialog(const SaveFormatOptions& initial, QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("exrOptionsDialog"));
    setWindowTitle(tr("OpenEXR Options"));
    auto* root = new QVBoxLayout(this);
    auto* form = new QFormLayout;

    pixelType_ = new QComboBox(this);
    pixelType_->setObjectName(QStringLiteral("exrOptionsPixelType"));
    pixelType_->addItem(tr("32-bit Float"));
    pixelType_->addItem(tr("16-bit Half Float (Smaller File)"));
    pixelType_->setCurrentIndex(initial.exrHalf ? 1 : 0);
    form->addRow(tr("Pixel Type:"), pixelType_);

    compression_ = new QComboBox(this);
    compression_->setObjectName(QStringLiteral("exrOptionsCompression"));
    compression_->addItems({
        tr("None"),
        tr("RLE"),
        tr("ZIP (Single Line)"),
        tr("ZIP (16 Lines)"),
        tr("PIZ (Wavelet)"),
        tr("PXR24 (32-bit Float Is Lossy)"),
        tr("B44 (Half Float Is Lossy)"),
        tr("B44A (Half Float Is Lossy)"),
        tr("DWAA (Lossy)"),
        tr("DWAB (Lossy)"),
    });
    compression_->setCurrentIndex(qBound(0, initial.exrCompression, compression_->count() - 1));
    form->addRow(tr("Compression:"), compression_);
    root->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &ExrOptionsDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &ExrOptionsDialog::reject);
    root->addWidget(buttons);
    setMinimumWidth(340);
}

bool ExrOptionsDialog::half() const
{
    return pixelType_->currentIndex() == 1;
}

int ExrOptionsDialog::compression() const
{
    return compression_->currentIndex();
}

} // namespace pictura

#include "moc_exr_options_dialog.cpp"
