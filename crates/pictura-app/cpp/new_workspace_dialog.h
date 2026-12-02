#pragma once

#include <QtWidgets/QDialog>

class QCheckBox;
class QLineEdit;

namespace pictura {

// Window > Workspace > New Workspace: the name and what the workspace captures
// besides panel locations. Menus capture is shown disabled until menu
// customization exists (#501).
class NewWorkspaceDialog : public QDialog {
    Q_OBJECT

public:
    explicit NewWorkspaceDialog(QWidget* parent = nullptr);

    QString name() const;
    bool capturesShortcuts() const;

private:
    QLineEdit* name_ = nullptr;
    QCheckBox* shortcuts_ = nullptr;
    QCheckBox* menus_ = nullptr;
};

} // namespace pictura
