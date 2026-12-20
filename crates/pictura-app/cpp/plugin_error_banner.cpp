#include "plugin_error_banner.h"

#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QLabel>
#include <QtWidgets/QToolButton>

namespace pictura {

PluginErrorBanner::PluginErrorBanner(QWidget* parent)
    : QFrame(parent)
{
    setObjectName(QStringLiteral("pluginErrorBanner"));
    setFrameShape(QFrame::StyledPanel);
    auto* layout = new QHBoxLayout(this);
    layout->setContentsMargins(8, 4, 4, 4);
    label_ = new QLabel(this);
    label_->setObjectName(QStringLiteral("pluginErrorBannerText"));
    label_->setWordWrap(true);
    label_->setTextFormat(Qt::PlainText);
    layout->addWidget(label_, 1);
    close_ = new QToolButton(this);
    close_->setObjectName(QStringLiteral("pluginErrorBannerClose"));
    close_->setText(QStringLiteral("x"));
    close_->setAutoRaise(true);
    layout->addWidget(close_);
    connect(close_, &QToolButton::clicked, this, [this] { hide(); });
    hide();
}

void PluginErrorBanner::setMessage(const QString& message)
{
    label_->setText(message);
    if (message.isEmpty()) {
        hide();
        return;
    }
    adjustSize();
    show();
    raise();
}

QString PluginErrorBanner::messageForTest() const
{
    return label_ ? label_->text() : QString();
}

} // namespace pictura

#include "moc_plugin_error_banner.cpp"
