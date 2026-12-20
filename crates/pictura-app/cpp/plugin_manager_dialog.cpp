#include "plugin_manager_dialog.h"

#include "plugin_host.h"
#include "plugin_models.h"

#include <QtCore/QJsonArray>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QTableView>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

PluginManagerDialog::PluginManagerDialog(PluginHost& host, QWidget* parent)
    : QDialog(parent)
    , host_(host)
{
    setObjectName(QStringLiteral("pluginManagerDialog"));
    setWindowTitle(tr("Plug-in Manager"));
    resize(900, 360);
    auto* layout = new QVBoxLayout(this);
    summary_ = new QLabel(this);
    summary_->setObjectName(QStringLiteral("pluginManagerSummary"));
    summary_->setWordWrap(true);
    summary_->setTextFormat(Qt::PlainText);
    layout->addWidget(summary_);
    model_ = new PluginListModel(this);
    model_->setEnabledHandler([this](const QString& id, bool enabled) {
        host_.setEnabled(id, enabled);
    });
    table_ = new QTableView(this);
    table_->setObjectName(QStringLiteral("pluginManagerTable"));
    table_->setModel(model_);
    table_->setSelectionBehavior(QAbstractItemView::SelectRows);
    table_->setSelectionMode(QAbstractItemView::SingleSelection);
    table_->horizontalHeader()->setStretchLastSection(true);
    table_->resizeColumnsToContents();
    layout->addWidget(table_, 1);
    auto* actions = new QHBoxLayout;
    auto* reload = new QPushButton(tr("Reload"), this);
    reload->setObjectName(QStringLiteral("pluginManagerReload"));
    auto* about = new QPushButton(tr("About"), this);
    about->setObjectName(QStringLiteral("pluginManagerAbout"));
    auto* close = new QPushButton(tr("Close"), this);
    close->setObjectName(QStringLiteral("pluginManagerClose"));
    actions->addWidget(reload);
    actions->addWidget(about);
    actions->addStretch(1);
    actions->addWidget(close);
    layout->addLayout(actions);
    connect(reload, &QPushButton::clicked, this, &PluginManagerDialog::reload);
    connect(about, &QPushButton::clicked, this, &PluginManagerDialog::openAboutForSelected);
    connect(close, &QPushButton::clicked, this, &QDialog::close);
    connect(&host_, &PluginHost::changed, this, [this] { refresh(); });
    refresh();
}

void PluginManagerDialog::refresh()
{
    if (!model_) {
        return;
    }
    const QJsonObject snapshot = host_.snapshot();
    model_->setSnapshot(snapshot);
    if (table_) {
        table_->resizeColumnsToContents();
    }
    if (summary_) {
        const int plugins = snapshot.value(QStringLiteral("plugins")).toArray().size();
        const int errors = snapshot.value(QStringLiteral("errors")).toArray().size();
        const int warnings = snapshot.value(QStringLiteral("warnings")).toArray().size();
        summary_->setText(tr("%1 plug-in(s), %2 error(s), %3 warning(s)")
                              .arg(plugins)
                              .arg(errors)
                              .arg(warnings));
    }
}

void PluginManagerDialog::reload()
{
    host_.reload();
}

void PluginManagerDialog::openAboutForSelected()
{
    QString id;
    if (table_ && table_->currentIndex().isValid()) {
        id = model_->idAt(table_->currentIndex().row());
    }
    host_.openAboutDialog(id);
}

} // namespace pictura

#include "moc_plugin_manager_dialog.cpp"
