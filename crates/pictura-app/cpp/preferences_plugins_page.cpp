#include "preferences_plugins_page.h"

#include <QtWidgets/QFileDialog>
#include <QtWidgets/QFormLayout>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

PluginsPreferencesPage::PluginsPreferencesPage(QWidget* parent)
    : QWidget(parent)
{
    setObjectName(QStringLiteral("preferencesPluginsPage"));
    auto* layout = new QVBoxLayout(this);
    auto* form = new QFormLayout;
    auto* row = new QWidget(this);
    auto* rowLayout = new QHBoxLayout(row);
    rowLayout->setContentsMargins(0, 0, 0, 0);
    folder_ = new QLineEdit(row);
    folder_->setObjectName(QStringLiteral("pluginsAdditionalFolder"));
    choose_ = new QPushButton(tr("Choose…"), row);
    choose_->setObjectName(QStringLiteral("pluginsChooseFolder"));
    rowLayout->addWidget(folder_, 1);
    rowLayout->addWidget(choose_);
    form->addRow(tr("Additional Plug-ins Folder:"), row);
    layout->addLayout(form);
    auto* actions = new QHBoxLayout;
    reload_ = new QPushButton(tr("Reload Plug-ins"), this);
    reload_->setObjectName(QStringLiteral("pluginsReload"));
    manage_ = new QPushButton(tr("Manage Plug-ins…"), this);
    manage_->setObjectName(QStringLiteral("pluginsManage"));
    actions->addWidget(reload_);
    actions->addWidget(manage_);
    actions->addStretch(1);
    layout->addLayout(actions);
    note_ = new QLabel(
        tr("Files and folders whose names begin with ~ are not loaded. "
           "Adobe binary plug-ins are not supported."),
        this);
    note_->setObjectName(QStringLiteral("pluginsTildeNote"));
    note_->setWordWrap(true);
    note_->setTextFormat(Qt::PlainText);
    layout->addWidget(note_);
    layout->addStretch(1);

    connect(choose_, &QPushButton::clicked, this, [this] {
        const QString chosen = QFileDialog::getExistingDirectory(
            this, tr("Additional Plug-ins Folder"), folder_->text());
        if (!chosen.isEmpty()) {
            folder_->setText(chosen);
            emit folderChanged(chosen);
        }
    });
    connect(folder_, &QLineEdit::editingFinished, this, [this] {
        emit folderChanged(folder_->text().trimmed());
    });
    connect(reload_, &QPushButton::clicked, this, &PluginsPreferencesPage::reloadRequested);
    connect(manage_, &QPushButton::clicked, this, &PluginsPreferencesPage::manageRequested);
}

void PluginsPreferencesPage::setAdditionalFolder(const QString& path)
{
    if (folder_) {
        folder_->setText(path);
    }
}

QString PluginsPreferencesPage::additionalFolder() const
{
    return folder_ ? folder_->text().trimmed() : QString();
}

QString PluginsPreferencesPage::noteForTest() const
{
    return note_ ? note_->text() : QString();
}

} // namespace pictura

#include "moc_preferences_plugins_page.cpp"
