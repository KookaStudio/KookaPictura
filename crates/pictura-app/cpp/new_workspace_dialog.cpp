#include "new_workspace_dialog.h"

#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

NewWorkspaceDialog::NewWorkspaceDialog(QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("newWorkspaceDialog"));
    setWindowTitle(tr("New Workspace"));

    auto* layout = new QVBoxLayout(this);
    layout->addWidget(new QLabel(tr("Workspace name:"), this));
    name_ = new QLineEdit(this);
    name_->setObjectName(QStringLiteral("newWorkspaceName"));
    layout->addWidget(name_);

    auto* capture = new QGroupBox(tr("Capture"), this);
    auto* captureLayout = new QVBoxLayout(capture);
    auto* info = new QLabel(tr("Panel locations will be saved in this workspace. Keyboard "
                               "Shortcuts and Menus are optional."),
                            capture);
    info->setWordWrap(true);
    captureLayout->addWidget(info);
    shortcuts_ = new QCheckBox(tr("Keyboard Shortcuts"), capture);
    shortcuts_->setObjectName(QStringLiteral("newWorkspaceCaptureShortcuts"));
    captureLayout->addWidget(shortcuts_);
    menus_ = new QCheckBox(tr("Menus"), capture);
    menus_->setObjectName(QStringLiteral("newWorkspaceCaptureMenus"));
    menus_->setEnabled(false);
    menus_->setToolTip(tr("Menu customization is not available yet."));
    captureLayout->addWidget(menus_);
    layout->addWidget(capture);

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
    name_->setFocus();
}

QString NewWorkspaceDialog::name() const { return name_->text(); }

bool NewWorkspaceDialog::capturesShortcuts() const { return shortcuts_->isChecked(); }

} // namespace pictura

#include "moc_new_workspace_dialog.cpp"
