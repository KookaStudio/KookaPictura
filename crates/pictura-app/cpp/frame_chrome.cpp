#include "frame.h"

#include "fonts.h"
#include "icons.h"
#include "options_bar.h"
#include "theme.h"

#include <QtCore/QSize>
#include <QtCore/QUrl>
#include <QtGui/QDesktopServices>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QWidget>

namespace pictura {
namespace {

bool lightFamilyActive(int family)
{
    return Theme::isLightFamily(Theme::familyFromIndex(family));
}

} // namespace

void PicturaMainWindow::setThemeFamily(int family)
{
    const int clamped = Theme::familyIndex(Theme::familyFromIndex(family));
    if (clamped == themeFamily_) {
        return;
    }
    themeFamily_ = clamped;
    Theme::apply(Theme::familyFromIndex(themeFamily_), brightnessLevel_);
    applyTabBarFont(documents_->tabBar());
    applyWorkspaceCanvasColor();
    updateThemeCornerIcon();
    refresh();
    saveSession();
}

void PicturaMainWindow::installMenuCornerButtons()
{
    auto* corner = new QWidget(menuBar());
    corner->setObjectName(QStringLiteral("menuCorner"));
    auto* layout = new QHBoxLayout(corner);
    layout->setContentsMargins(0, 0, 6, 0);
    layout->setSpacing(2);

    themeCornerButton_ = new QToolButton(corner);
    themeCornerButton_->setObjectName(QStringLiteral("menuThemeButton"));
    themeCornerButton_->setAutoRaise(true);
    themeCornerButton_->setIconSize(QSize(16, 16));
    themeCornerButton_->setToolTip(tr("Toggle the light / dark theme"));
    connect(themeCornerButton_, &QToolButton::clicked, this,
            [this]() { setThemeFamily(lightFamilyActive(themeFamily_) ? 0 : 1); });
    layout->addWidget(themeCornerButton_);

    const auto addLink = [&](const QString& iconId, const QString& tip, const QString& url) {
        auto* button = new QToolButton(corner);
        button->setAutoRaise(true);
        button->setIcon(icon(iconId));
        button->setIconSize(QSize(16, 16));
        button->setToolTip(tip);
        connect(button, &QToolButton::clicked, this,
                [url]() { QDesktopServices::openUrl(QUrl(url)); });
        layout->addWidget(button);
    };
    addLink(QStringLiteral("link.discord"), tr("Join the Kooka Pictura Discord"),
            QStringLiteral("https://discord.gg/VFvFgJ3MF5"));
    addLink(QStringLiteral("link.github"), tr("Kooka Pictura on GitHub"),
            QStringLiteral("https://github.com/KookaStudio/KookaPictura"));

    placeMenuCorner();
    updateThemeCornerIcon();
}

void PicturaMainWindow::placeMenuCorner()
{
    QWidget* corner = themeCornerButton_ ? themeCornerButton_->parentWidget() : nullptr;
    if (!corner) {
        return;
    }
    if (!menuBar()->isNativeMenuBar()) {
        menuBar()->setCornerWidget(corner, Qt::TopRightCorner);
    } else if (optionsBar_) {
        optionsBar_->setTrailingWidget(corner);
    }
}

void PicturaMainWindow::updateThemeCornerIcon()
{
    if (themeCornerButton_) {
        themeCornerButton_->setIcon(icon(lightFamilyActive(themeFamily_)
                                             ? QStringLiteral("theme.moon")
                                             : QStringLiteral("theme.sun")));
    }
}

void PicturaMainWindow::setBrightnessLevel(int level)
{
    applyBrightness(level);
}

void PicturaMainWindow::applyBrightness(int level)
{
    brightnessLevel_ = Theme::clampLevel(level);
    Theme::apply(Theme::familyFromIndex(themeFamily_), brightnessLevel_);
    applyTabBarFont(documents_->tabBar());
    applyWorkspaceCanvasColor();
}

} // namespace pictura
