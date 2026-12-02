#include "image_processor_profile_dialog.h"

#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

ImageProcessorProfileDialog::ImageProcessorProfileDialog(QWidget* parent) : QDialog(parent)
{
    setWindowTitle(tr("First Image Profile"));
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    auto* profile = new QComboBox(this);
    profile->setObjectName(QStringLiteral("processorFirstProfile"));
    profile->addItem(tr("sRGB IEC61966-2.1"), QStringLiteral("srgb"));
    profile->addItem(tr("Adobe RGB (1998)"), QStringLiteral("adobe-rgb"));
    profile->addItem(tr("ProPhoto RGB"), QStringLiteral("prophoto-rgb"));
    form->addRow(tr("Output Profile:"), profile);
    layout->addLayout(form);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    layout->addWidget(buttons);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

QString ImageProcessorProfileDialog::profileId() const
{
    return findChild<QComboBox*>("processorFirstProfile")->currentData().toString();
}

} // namespace pictura
