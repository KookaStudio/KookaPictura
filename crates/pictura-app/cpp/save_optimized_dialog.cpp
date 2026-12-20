#include "save_optimized_dialog.h"
#include <QtCore/QCoreApplication>

#include <QtCore/QFileInfo>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

#include <utility>

namespace pictura {

SaveOptimizedDialog::SaveOptimizedDialog(const QString& defaultPath, QWidget* parent,
                                         bool hasSelection, WebOutputSettings output)
    : QDialog(parent)
    , output_(std::move(output))
{
    setObjectName(QStringLiteral("saveOptimizedDialog"));
    setWindowTitle(QStringLiteral("Save Optimized As"));

    auto* root = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    auto* pathRow = new QHBoxLayout;
    path_ = new QLineEdit(defaultPath, this);
    path_->setObjectName(QStringLiteral("saveOptimizedPath"));
    auto* browse = new QPushButton(QCoreApplication::translate("PicturaUi", "Browse..."), this);
    browse->setObjectName(QStringLiteral("saveOptimizedBrowse"));
    pathRow->addWidget(path_, 1);
    pathRow->addWidget(browse);
    form->addRow(QCoreApplication::translate("PicturaUi", "File name:"), pathRow);

    format_ = new QComboBox(this);
    format_->setObjectName(QStringLiteral("saveOptimizedFormat"));
    format_->addItems({QStringLiteral("HTML and Images"), QStringLiteral("Images Only"),
                       QStringLiteral("HTML Only")});
    form->addRow(QCoreApplication::translate("PicturaUi", "Format:"), format_);

    slices_ = new QComboBox(this);
    slices_->setObjectName(QStringLiteral("saveOptimizedSlices"));
    slices_->addItem(tr("All Slices"));
    if (hasSelection) {
        slices_->addItem(tr("Selected Slices"));
    }
    slices_->setEnabled(hasSelection);
    form->addRow(QCoreApplication::translate("PicturaUi", "Slices:"), slices_);

    layout_ = new QComboBox(this);
    layout_->setObjectName(QStringLiteral("saveOptimizedLayout"));
    layout_->addItems({QStringLiteral("Table"), QStringLiteral("CSS")});
    form->addRow(QCoreApplication::translate("PicturaUi", "Layout:"), layout_);
    layout_->setCurrentIndex(qBound(0, output_.layout, 1));
    auto* settings = new QPushButton(tr("Output Settings…"), this);
    settings->setObjectName(QStringLiteral("saveOptimizedOutputSettings"));
    connect(settings, &QPushButton::clicked, this, [this] {
        if (auto edited = editWebOutputSettings(this, outputSettings())) {
            output_ = std::move(*edited);
            layout_->setCurrentIndex(output_.layout);
            rememberWebOutputSettings(output_);
        }
    });
    form->addRow(QString(), settings);
    root->addLayout(form);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel,
                                         this);
    connect(browse, &QPushButton::clicked, this, [this] {
        const QString chosen = QFileDialog::getSaveFileName(
            this, QStringLiteral("Save Optimized As"), path_->text(),
            QStringLiteral("HTML (*.html);;Images (*.gif *.jpg *.png *.wbmp)"),
            nullptr, QFileDialog::DontConfirmOverwrite);
        if (!chosen.isEmpty()) {
            path_->setText(chosen);
        }
    });
    connect(buttons, &QDialogButtonBox::accepted, this, [this] {
        if (!path_->text().trimmed().isEmpty()) {
            accept();
        }
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    root->addWidget(buttons);
}

QString SaveOptimizedDialog::path() const
{
    return path_->text();
}

int SaveOptimizedDialog::format() const
{
    return format_->currentIndex();
}

int SaveOptimizedDialog::layout() const
{
    return layout_->currentIndex();
}

WebOutputSettings SaveOptimizedDialog::outputSettings() const
{
    WebOutputSettings settings = output_;
    settings.layout = layout();
    return settings;
}

bool SaveOptimizedDialog::selectedOnly() const
{
    return slices_->currentIndex() == 1;
}

} // namespace pictura

#include "moc_save_optimized_dialog.cpp"
