#include "about_plugin_dialog.h"

#include <QtCore/QJsonArray>
#include <QtCore/QStringList>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QVBoxLayout>

namespace pictura {

QString AboutPluginDialog::formatText(const QJsonObject& about)
{
    if (about.isEmpty() || about.value(QStringLiteral("id")).toString().isEmpty()) {
        return QStringLiteral("No plug-ins loaded.");
    }
    QStringList capabilities;
    for (const QJsonValue& value : about.value(QStringLiteral("capabilities")).toArray()) {
        capabilities.append(value.toString());
    }
    return QStringLiteral("Name: %1\nVersion: %2\nCategory: %3\nCapabilities: %4")
        .arg(about.value(QStringLiteral("name")).toString(),
             about.value(QStringLiteral("version")).toString(),
             about.value(QStringLiteral("category")).toString(),
             capabilities.isEmpty() ? QStringLiteral("None")
                                    : capabilities.join(QStringLiteral(", ")));
}

AboutPluginDialog::AboutPluginDialog(const QJsonObject& about, QWidget* parent)
    : QDialog(parent)
{
    setObjectName(QStringLiteral("aboutPluginDialog"));
    setWindowTitle(tr("About Plug-in"));
    setModal(false);
    auto* layout = new QVBoxLayout(this);
    text_ = formatText(about);
    label_ = new QLabel(text_, this);
    label_->setObjectName(QStringLiteral("aboutPluginText"));
    label_->setTextFormat(Qt::PlainText);
    label_->setWordWrap(true);
    layout->addWidget(label_);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    layout->addWidget(buttons);
}

} // namespace pictura

#include "moc_about_plugin_dialog.cpp"
