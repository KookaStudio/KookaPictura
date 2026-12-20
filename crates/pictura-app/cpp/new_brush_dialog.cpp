#include "new_brush_dialog.h"

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QGridLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

NewBrushDialog::NewBrushDialog(const QPixmap& preview, const QString& defaultName,
                               QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("newBrushDialog"));
    setWindowTitle(tr("New Brush"));

    auto* outer = new QVBoxLayout(this);
    outer->setContentsMargins(12, 12, 12, 12);
    outer->setSpacing(8);

    auto* grid = new QGridLayout;
    grid->setHorizontalSpacing(10);
    grid->setVerticalSpacing(6);

    preview_ = new QLabel(this);
    preview_->setObjectName(QStringLiteral("newBrushPreview"));
    preview_->setFixedSize(64, 64);
    preview_->setAlignment(Qt::AlignCenter);
    preview_->setPixmap(preview);
    grid->addWidget(preview_, 0, 0, 4, 1);

    auto* nameLabel = new QLabel(tr("Name:"), this);
    name_ = new QLineEdit(defaultName, this);
    name_->setObjectName(QStringLiteral("newBrushName"));
    name_->setMaximumWidth(180);
    nameLabel->setBuddy(name_);
    grid->addWidget(nameLabel, 0, 1);
    grid->addWidget(name_, 0, 2);

    captureSize_ = new QCheckBox(tr("Capture Brush Size in Preset"), this);
    captureSize_->setObjectName(QStringLiteral("newBrushCaptureSize"));
    captureSize_->setChecked(false);
    grid->addWidget(captureSize_, 1, 1, 1, 2);

    includeToolSettings_ = new QCheckBox(tr("Include Tool Settings"), this);
    includeToolSettings_->setObjectName(QStringLiteral("newBrushIncludeToolSettings"));
    includeToolSettings_->setChecked(true);
    grid->addWidget(includeToolSettings_, 2, 1, 1, 2);

    includeColor_ = new QCheckBox(tr("Include Color"), this);
    includeColor_->setObjectName(QStringLiteral("newBrushIncludeColor"));
    includeColor_->setChecked(false);
    grid->addWidget(includeColor_, 3, 1, 1, 2);

    outer->addLayout(grid);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
                                         this);
    buttons->setObjectName(QStringLiteral("newBrushButtons"));
    if (auto* ok = buttons->button(QDialogButtonBox::Ok)) {
        ok->setObjectName(QStringLiteral("newBrushOk"));
        ok->setDefault(true);
    }
    if (auto* cancel = buttons->button(QDialogButtonBox::Cancel)) {
        cancel->setObjectName(QStringLiteral("newBrushCancel"));
    }
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    outer->addWidget(buttons);
    name_->setFocus();
    name_->selectAll();
}

QString NewBrushDialog::name() const { return name_->text().trimmed(); }
bool NewBrushDialog::captureSize() const { return captureSize_->isChecked(); }
bool NewBrushDialog::includeToolSettings() const { return includeToolSettings_->isChecked(); }
bool NewBrushDialog::includeColor() const { return includeColor_->isChecked(); }

} // namespace pictura

#include "moc_new_brush_dialog.cpp"
