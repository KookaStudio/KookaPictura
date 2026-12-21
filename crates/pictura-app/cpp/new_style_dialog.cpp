#include "new_style_dialog.h"

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

NewStyleDialog::NewStyleDialog(const QString& defaultName, bool hasEffects, QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("newStyleDialog"));
    setWindowTitle(tr("New Style"));
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;

    name_ = new QLineEdit(defaultName, this);
    name_->setObjectName(QStringLiteral("newStyleName"));
    form->addRow(tr("Name:"), name_);

    effects_ = new QCheckBox(tr("Include Layer Effects"), this);
    effects_->setObjectName(QStringLiteral("newStyleIncludeEffects"));
    effects_->setChecked(hasEffects);
    effects_->setEnabled(hasEffects);
    form->addRow(QString(), effects_);

    blending_ = new QCheckBox(tr("Include Layer Blending Options"), this);
    blending_->setObjectName(QStringLiteral("newStyleIncludeBlending"));
    blending_->setChecked(true);
    form->addRow(QString(), blending_);
    layout->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    ok_ = buttons->button(QDialogButtonBox::Ok);
    ok_->setObjectName(QStringLiteral("newStyleOk"));
    buttons->button(QDialogButtonBox::Cancel)->setObjectName(QStringLiteral("newStyleCancel"));
    layout->addWidget(buttons);

    connect(name_, &QLineEdit::textChanged, this, [this] { updateOk(); });
    connect(effects_, &QCheckBox::toggled, this, [this] { updateOk(); });
    connect(blending_, &QCheckBox::toggled, this, [this] { updateOk(); });
    connect(buttons, &QDialogButtonBox::accepted, this, &NewStyleDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    updateOk();
    name_->selectAll();
    name_->setFocus();
}

QString NewStyleDialog::name() const
{
    return name_->text();
}

bool NewStyleDialog::includeEffects() const
{
    return effects_->isChecked();
}

bool NewStyleDialog::includeBlending() const
{
    return blending_->isChecked();
}

bool NewStyleDialog::valid() const
{
    return !name_->text().trimmed().isEmpty() && (effects_->isChecked() || blending_->isChecked());
}

void NewStyleDialog::updateOk()
{
    ok_->setEnabled(valid());
}

void NewStyleDialog::accept()
{
    if (valid()) {
        QDialog::accept();
    }
}

} // namespace pictura

#include "moc_new_style_dialog.cpp"
