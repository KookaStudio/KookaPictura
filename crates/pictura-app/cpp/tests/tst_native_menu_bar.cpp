#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtGui/QGuiApplication>
#include <QtWidgets/QApplication>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QToolButton>

#include <memory>

#include "command_ids.h"
#include "commands.h"
#include "frame.h"
#include "native_window_macos.h"
#include "options_bar.h"

#include "qt_test_support.h"

namespace {

// Qt reports the menu bar as native only when the platform bar is actually in
// use: the macOS system-wide bar under the cocoa plugin. CI runs the suites
// under the offscreen plugin, where the bar is drawn in the window on every
// platform, so the expected value tracks the platform plugin, not the OS.
bool nativeBarExpected()
{
    return QGuiApplication::platformName().contains(QStringLiteral("cocoa"));
}

} // namespace

class NativeMenuBarTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void nativeBarMatchesPlatform();
    void nativeBarUnchangedAcrossScreenModes();
    void cornerButtonsHaveAHome();
    void trailingWidgetSitsLeftOfSwitcher();
    void menuIconsAreTemplatesOnMac();
    void uiSizeUsesNativeRowsOnMac();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void NativeMenuBarTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->resize(1100, 700);
    window_->show();
    QCoreApplication::processEvents();
}

void NativeMenuBarTest::nativeBarMatchesPlatform()
{
    // The shell SHALL NOT opt out of the native menu bar. On macOS that is the
    // system-wide bar; without one Qt draws the bar inside the window.
    QVERIFY(!QApplication::instance()->testAttribute(Qt::AA_DontUseNativeMenuBar));
    QMenuBar* bar = window_->menuBar();
    QVERIFY(bar != nullptr);
    QCOMPARE(bar->isNativeMenuBar(), nativeBarExpected());
}

void NativeMenuBarTest::nativeBarUnchangedAcrossScreenModes()
{
    using ScreenMode = pictura::PicturaMainWindow::ScreenMode;
    QMenuBar* bar = window_->menuBar();
    QVERIFY(bar != nullptr);
    const bool initial = bar->isNativeMenuBar();

    // Entering or leaving a full-screen mode changes chrome visibility but SHALL
    // NOT switch the platform's menu-bar presentation.
    window_->setScreenMode(ScreenMode::FullWithMenuBar);
    QCOMPARE(bar->isNativeMenuBar(), initial);
    window_->setScreenMode(ScreenMode::Full);
    QCOMPARE(bar->isNativeMenuBar(), initial);
    window_->setScreenMode(ScreenMode::Standard);
    QCOMPARE(bar->isNativeMenuBar(), initial);
}

void NativeMenuBarTest::cornerButtonsHaveAHome()
{
    // A native bar draws no corner widget, so the theme and link buttons move to
    // the options bar; an in-window bar keeps them in its corner (#1784).
    auto* theme = window_->findChild<QToolButton*>(QStringLiteral("menuThemeButton"));
    QVERIFY(theme != nullptr);
    QWidget* corner = theme->parentWidget();
    QVERIFY(corner != nullptr);
    auto* options = window_->findChild<pictura::OptionsBar*>(QStringLiteral("optionsBar"));
    QVERIFY(options != nullptr);
    if (window_->menuBar()->isNativeMenuBar()) {
        QCOMPARE(corner->parentWidget(), static_cast<QWidget*>(options));
    } else {
        QCOMPARE(window_->menuBar()->cornerWidget(Qt::TopRightCorner), corner);
    }
}

void NativeMenuBarTest::trailingWidgetSitsLeftOfSwitcher()
{
    auto* options = window_->findChild<pictura::OptionsBar*>(QStringLiteral("optionsBar"));
    QVERIFY(options != nullptr);
    QToolButton* switcher = options->workspaceSwitcherForTest();
    QVERIFY(switcher != nullptr);
    auto* probe = new QToolButton;
    probe->setText(QStringLiteral("Probe"));
    options->setTrailingWidget(probe);
    QCOMPARE(probe->parentWidget(), static_cast<QWidget*>(options));
    QVERIFY(probe->isVisible());
    QVERIFY(probe->width() > 0);
    QVERIFY(probe->geometry().right() < switcher->geometry().left());

    // Replacing the widget hides the old one; deleting the current one leaves
    // the bar laying out without it.
    auto* second = new QToolButton;
    options->setTrailingWidget(second);
    QVERIFY(!probe->isVisible());
    QVERIFY(second->isVisible());
    delete second;
    options->resize(options->width() - 1, options->height());
    QCoreApplication::processEvents();

    auto* theme = window_->findChild<QToolButton*>(QStringLiteral("menuThemeButton"));
    QVERIFY(theme != nullptr);
    options->setTrailingWidget(window_->menuBar()->isNativeMenuBar() ? theme->parentWidget()
                                                                     : nullptr);
    delete probe;
}

void NativeMenuBarTest::menuIconsAreTemplatesOnMac()
{
    QAction* about = window_->registry()->action(
        QString::fromLatin1(pictura::command_ids::HelpAbout));
    QVERIFY(about != nullptr);
    QVERIFY(!about->icon().isNull());
#ifdef Q_OS_MACOS
    // The system menu follows the macOS appearance, not the Pictura theme: a
    // mask icon becomes a template image Cocoa tints to match (#1784).
    QVERIFY(about->icon().isMask());
#else
    QVERIFY(!about->icon().isMask());
#endif
}

void NativeMenuBarTest::uiSizeUsesNativeRowsOnMac()
{
    // An open native macOS menu neither redraws nor reliably clicks a hosted
    // widget, so under cocoa the UI size readout and its commands are plain
    // menu rows; elsewhere the in-menu stepper row replaces them (#1784).
    auto* registry = window_->registry();
    QMenu* windowMenu = registry->menu({QStringLiteral("Window")});
    QVERIFY(windowMenu != nullptr);
    QAction* readout = registry->action(QString::fromLatin1(pictura::command_ids::WindowUiSize));
    QAction* enlarge =
        registry->action(QString::fromLatin1(pictura::command_ids::WindowUiEnlarge));
    QVERIFY(readout != nullptr);
    QVERIFY(enlarge != nullptr);
    auto* row = window_->findChild<QWidget*>(QStringLiteral("uiSizeControl"));
    if (pictura::native_window::available()) {
        QVERIFY(row == nullptr);
        QVERIFY(readout->isVisible());
        QVERIFY(windowMenu->actions().contains(enlarge));
        const int before = window_->uiScalePercent();
        enlarge->trigger();
        QMetaObject::invokeMethod(windowMenu, "aboutToShow");
        QVERIFY(readout->text().contains(QString::number(window_->uiScalePercent())));
        window_->setUiScalePercent(before);
    } else {
        QVERIFY(row != nullptr);
        QVERIFY(!readout->isVisible());
        QVERIFY(!windowMenu->actions().contains(enlarge));
    }
}

PICTURA_QT_TEST_MAIN(NativeMenuBarTest)
#include "tst_native_menu_bar.moc"
