#include <QtTest/QtTest>

#include "frame.h"
#include "document_tabs.h"
#include "icons.h"
#include "options_bar.h"
#include "panels/layers_panel.h"
#include "preferences.h"
#include "theme.h"

#include <QtCore/QPointer>
#include <QtCore/QScopeGuard>
#include <QtGui/QPalette>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QToolButton>

#include "qt_test_support.h"

namespace {

// Records the application style sheet the first time a layers panel and the
// options bar take a child, which is while they build their contents.
class BuildSnapshot : public QObject {
public:
    QString layersPanelSheet;
    QString optionsBarSheet;
    bool sawLayersPanel = false;
    bool sawOptionsBar = false;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() != QEvent::ChildAdded) {
            return false;
        }
        if (!sawLayersPanel && qobject_cast<pictura::LayersPanel*>(watched)) {
            sawLayersPanel = true;
            layersPanelSheet = qApp->styleSheet();
        } else if (!sawOptionsBar && qobject_cast<pictura::OptionsBar*>(watched)) {
            sawOptionsBar = true;
            optionsBarSheet = qApp->styleSheet();
        }
        return false;
    }
};

void seedThemePreferences(int family, int level)
{
    const auto before = pictura::loadPreferences();
    auto preferences = before;
    preferences.themeFamily = family;
    preferences.brightnessLevel = level;
    QVERIFY(pictura::savePreferences(before, preferences));
}

QString themeTokenValue(pictura::Theme::ThemeFamily family, int level, const QString& key)
{
    for (const pictura::ThemeToken& token : pictura::Theme::tokens(family, level)) {
        if (token.key == key) {
            return token.value;
        }
    }
    return {};
}

} // namespace

class ThemeApplyTest : public QObject {
    Q_OBJECT

private slots:
    void init();
    void cleanup();
    void secondWindowKeepsTheme();
    void brightnessStepApplies();
    void chromeBuiltUnderRestoredTheme();
    void reapplyAfterExternalStyleSheet();
    void classicFamiliesKeepTheirChrome();
    void chromeFontsSurvive();
    void midnightRestoresAtStartup();
    void sandRestoresAtStartup();
    void businessClassRestoresAtStartup();
    void flamingoRestoresAtStartup();
    void corrosionRestoresAtStartup();

private:
    std::unique_ptr<pictura::test::ScopedStateHome> stateHome_;
};

void ThemeApplyTest::init()
{
    stateHome_ = std::make_unique<pictura::test::ScopedStateHome>();
    QVERIFY(stateHome_->isValid());
    pictura::Theme::setUiScalePercent(pictura::Theme::kDefaultUiScalePercent);
}

void ThemeApplyTest::cleanup()
{
    stateHome_.reset();
}

void ThemeApplyTest::secondWindowKeepsTheme()
{
    auto first = pictura::test::makeMainWindow();
    const quint64 generation = pictura::Theme::paletteGeneration();
    QStyle* const style = QApplication::style();
    first.reset();

    auto second = pictura::test::makeMainWindow();
    QCOMPARE(pictura::Theme::paletteGeneration(), generation);
    QCOMPARE(QApplication::style(), style);
}

void ThemeApplyTest::brightnessStepApplies()
{
    seedThemePreferences(0, 1);
    auto window = pictura::test::makeMainWindow();
    window->show();
    QVERIFY(QTest::qWaitForWindowExposed(window.get()));
    QCOMPARE(window->brightnessLevel(), 1);
    const quint64 generation = pictura::Theme::paletteGeneration();
    const QPalette before = qApp->palette();

    window->setBrightnessLevel(2);

    QCOMPARE(window->brightnessLevel(), 2);
    QVERIFY(pictura::Theme::paletteGeneration() > generation);
    QVERIFY(qApp->palette() != before);
    QCOMPARE(qApp->styleSheet(), pictura::Theme::styleSheet(pictura::Theme::ThemeFamily::Dark, 2));
}

void ThemeApplyTest::chromeBuiltUnderRestoredTheme()
{
    using pictura::Theme;
    // Start from the other family, so the window has to change the theme.
    Theme::apply(Theme::ThemeFamily::Dark, Theme::kDefaultLevel);
    seedThemePreferences(1, 2);
    const QString lightSheet = Theme::styleSheet(Theme::ThemeFamily::Light, 2);

    BuildSnapshot snapshot;
    qApp->installEventFilter(&snapshot);
    auto window = pictura::test::makeMainWindow();
    qApp->removeEventFilter(&snapshot);

    QVERIFY(snapshot.sawLayersPanel);
    QVERIFY(snapshot.sawOptionsBar);
    QVERIFY2(snapshot.layersPanelSheet == lightSheet,
             "the layers panel was built before the restored theme was applied");
    QVERIFY2(snapshot.optionsBarSheet == lightSheet,
             "the options bar was built before the restored theme was applied");

    QCOMPARE(qApp->styleSheet(), lightSheet);
    const QPalette built = qApp->palette();
    // Force a full application with the same settings and compare.
    qApp->setStyleSheet(QString());
    Theme::apply(Theme::ThemeFamily::Light, 2);
    QCOMPARE(qApp->styleSheet(), lightSheet);
    QVERIFY(qApp->palette() == built);
}

void ThemeApplyTest::reapplyAfterExternalStyleSheet()
{
    using pictura::Theme;
    Theme::apply(Theme::ThemeFamily::Dark, 1);
    const QString sheet = Theme::styleSheet(Theme::ThemeFamily::Dark, 1);
    QCOMPARE(qApp->styleSheet(), sheet);

    qApp->setStyleSheet(QString());
    Theme::apply(Theme::ThemeFamily::Dark, 1);

    QCOMPARE(qApp->styleSheet(), sheet);
}

void ThemeApplyTest::chromeFontsSurvive()
{
    auto window = pictura::test::makeMainWindow();
    const int basePx = QApplication::font().pixelSize();
    QVERIFY(basePx > 0);

    auto* tabs = window->findChild<pictura::DocumentTabs*>(QStringLiteral("documentTabs"));
    QVERIFY(tabs != nullptr);
    const QFont tabFont = tabs->tabBar()->font();
    QCOMPARE(tabFont.pixelSize(), qMax(1, basePx - 2));
    QCOMPARE(tabFont.weight(), QFont::Bold);

    window->setThemeFamily(1 - window->themeFamily());
    QCOMPARE(tabs->tabBar()->font().pixelSize(), qMax(1, basePx - 2));
    QCOMPARE(tabs->tabBar()->font().weight(), QFont::Bold);
    window->setBrightnessLevel((window->brightnessLevel() + 1) % 4);
    QCOMPARE(tabs->tabBar()->font().pixelSize(), qMax(1, basePx - 2));
    QCOMPARE(tabs->tabBar()->font().weight(), QFont::Bold);

    QCOMPARE(window->statusBar()->font().pixelSize(), basePx - 2);
}

// [ds_classic_chrome]
void ThemeApplyTest::classicFamiliesKeepTheirChrome()
{
    using pictura::Theme;
    for (const Theme::ThemeFamily family : {Theme::ThemeFamily::Dark, Theme::ThemeFamily::Light}) {
        for (int level = 0; level < Theme::kLevelCount; ++level) {
            const auto value = [&](const char* key) {
                return themeTokenValue(family, level, QString::fromLatin1(key));
            };
            QCOMPARE(value("surface-color-footer"), value("surface"));
            QCOMPARE(value("surface-color-footer-field"), value("surface-input"));
            QCOMPARE(value("border-width-bar-top"), QStringLiteral("0"));
            const QString sheet = Theme::styleSheet(family, level);
            for (const char* bar : {"QMenuBar { ", "QStatusBar { "}) {
                const qsizetype start = sheet.indexOf(QLatin1String(bar));
                QVERIFY(start >= 0);
                QVERIFY(sheet.mid(start, sheet.indexOf(QLatin1Char('}'), start) - start)
                            .contains(QStringLiteral("border-top: 0px")));
            }
        }
    }
}

void ThemeApplyTest::midnightRestoresAtStartup()
{
    using pictura::Theme;
    const auto restore = qScopeGuard([&] {
        Theme::apply(Theme::kDefaultFamily, Theme::kDefaultLevel);
    });
    Theme::apply(Theme::ThemeFamily::Dark, Theme::kDefaultLevel);
    seedThemePreferences(2, 2);
    const QString midnightSheet = Theme::styleSheet(Theme::ThemeFamily::Midnight, 2);

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window != nullptr);
    QCOMPARE(window->themeFamily(), 2);
    QCOMPARE(Theme::currentFamily(), Theme::ThemeFamily::Midnight);
    QCOMPARE(Theme::currentLevel(), 2);
    QCOMPARE(qApp->styleSheet(), midnightSheet);
    const int barStart = midnightSheet.indexOf(QStringLiteral("QToolBar#optionsBar { "));
    QVERIFY(barStart >= 0);
    const QString barRule =
        midnightSheet.mid(barStart, midnightSheet.indexOf(QLatin1Char('}'), barStart) - barStart);
    QVERIFY2(barRule.contains(QStringLiteral("background: ")
                              + Theme::tokenColor(QStringLiteral("surface-options-bar")).name()),
             "the restored midnight options bar uses its surface token");
    QVERIFY2(barRule.contains(QStringLiteral("border-bottom: 1px solid ")
                              + Theme::tokenColor(QStringLiteral("border-options-bar")).name()),
             "the restored midnight options bar has the hot-pink edge");
    QCOMPARE(Theme::tokenColor(QStringLiteral("icon")), QColor(Qt::white));
    QCOMPARE(Theme::tokenColor(QStringLiteral("surface-canvas")).rgb(),
             Theme::shade(QColor(0x0f, 0x20, 0x33), 1).rgb());

    auto* button = window->findChild<QToolButton*>(QStringLiteral("menuThemeButton"));
    QVERIFY(button != nullptr);
    QCOMPARE(button->icon().pixmap(16, 16).toImage(),
             pictura::icon(QStringLiteral("theme.sun")).pixmap(16, 16).toImage());

    window->setBrightnessLevel(3);
    QCOMPARE(window->themeFamily(), 2);
    QCOMPARE(Theme::currentFamily(), Theme::ThemeFamily::Midnight);
    QCOMPARE(Theme::currentLevel(), 3);
    QCOMPARE(qApp->styleSheet(), Theme::styleSheet(Theme::ThemeFamily::Midnight, 3));
    QCOMPARE(pictura::loadPreferences().themeFamily, 2);
}

void ThemeApplyTest::sandRestoresAtStartup()
{
    using pictura::Theme;
    const auto restore = qScopeGuard([&] {
        Theme::apply(Theme::kDefaultFamily, Theme::kDefaultLevel);
    });
    Theme::apply(Theme::ThemeFamily::Dark, Theme::kDefaultLevel);
    seedThemePreferences(3, 2);
    const QString sandSheet = Theme::styleSheet(Theme::ThemeFamily::Sand, 2);

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window != nullptr);
    QCOMPARE(window->themeFamily(), 3);
    QCOMPARE(Theme::currentFamily(), Theme::ThemeFamily::Sand);
    QCOMPARE(Theme::currentLevel(), 2);
    QCOMPARE(qApp->styleSheet(), sandSheet);
    const int barStart = sandSheet.indexOf(QStringLiteral("QToolBar#optionsBar { "));
    QVERIFY(barStart >= 0);
    const QString barRule =
        sandSheet.mid(barStart, sandSheet.indexOf(QLatin1Char('}'), barStart) - barStart);
    QVERIFY2(barRule.contains(QStringLiteral("background: ")
                              + Theme::tokenColor(QStringLiteral("surface-options-bar")).name()),
             "the restored sand options bar uses its surface token");
    QVERIFY2(barRule.contains(QStringLiteral("border-bottom: 1px solid ")
                              + Theme::tokenColor(QStringLiteral("border-options-bar")).name()),
             "the restored sand options bar has the orange edge");
    QCOMPARE(Theme::tokenColor(QStringLiteral("icon")).rgb(),
             QColor(0x3a, 0x2e, 0x22).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("surface-menu-bar")).rgb(),
             Theme::shade(QColor(0xce, 0x9b, 0x78), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("surface-options-bar")).rgb(),
             Theme::tokenColor(QStringLiteral("surface")).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("surface-panel")).rgb(),
             Theme::shade(QColor(0xde, 0xcd, 0xb5), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("surface-color-footer")).rgb(),
             Theme::shade(QColor(0xd4, 0xbb, 0x9f), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("layer-selected")).rgb(),
             Theme::shade(QColor(0xe1, 0xc7, 0xae), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("content-layer-selected")).rgb(),
             QColor(0x3a, 0x2e, 0x22).rgb());

    auto* button = window->findChild<QToolButton*>(QStringLiteral("menuThemeButton"));
    QVERIFY(button != nullptr);
    QCOMPARE(button->icon().pixmap(16, 16).toImage(),
             pictura::icon(QStringLiteral("theme.moon")).pixmap(16, 16).toImage());

    window->setBrightnessLevel(3);
    QCOMPARE(window->themeFamily(), 3);
    QCOMPARE(Theme::currentFamily(), Theme::ThemeFamily::Sand);
    QCOMPARE(Theme::currentLevel(), 3);
    QCOMPARE(qApp->styleSheet(), Theme::styleSheet(Theme::ThemeFamily::Sand, 3));
    QCOMPARE(pictura::loadPreferences().themeFamily, 3);
}

void ThemeApplyTest::businessClassRestoresAtStartup()
{
    using pictura::Theme;
    const auto restore = qScopeGuard([&] {
        Theme::apply(Theme::kDefaultFamily, Theme::kDefaultLevel);
    });
    Theme::apply(Theme::ThemeFamily::Dark, Theme::kDefaultLevel);
    seedThemePreferences(4, 2);
    const QString businessSheet = Theme::styleSheet(Theme::ThemeFamily::BusinessClass, 2);

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window != nullptr);
    QCOMPARE(window->themeFamily(), 4);
    QCOMPARE(Theme::currentFamily(), Theme::ThemeFamily::BusinessClass);
    QCOMPARE(Theme::currentLevel(), 2);
    QCOMPARE(qApp->styleSheet(), businessSheet);
    const int menuStart = businessSheet.indexOf(QStringLiteral("QMenuBar { "));
    QVERIFY(menuStart >= 0);
    const QString menuRule =
        businessSheet.mid(menuStart, businessSheet.indexOf(QLatin1Char('}'), menuStart) - menuStart);
    QVERIFY2(menuRule.contains(QStringLiteral("border-top: 1px solid ")
                               + Theme::tokenColor(QStringLiteral("border-header")).name()),
             "the restored business-class menu bar has the gold top border");
    const int statusStart = businessSheet.indexOf(QStringLiteral("QStatusBar { "));
    QVERIFY(statusStart >= 0);
    const QString statusRule =
        businessSheet.mid(statusStart, businessSheet.indexOf(QLatin1Char('}'), statusStart) - statusStart);
    QVERIFY2(statusRule.contains(QStringLiteral("border-top: 1px solid ")
                                 + Theme::tokenColor(QStringLiteral("border-subtle")).name()),
             "the restored business-class status bar has the subtle gold top border");
    const int barStart = businessSheet.indexOf(QStringLiteral("QToolBar#optionsBar { "));
    QVERIFY(barStart >= 0);
    const QString barRule =
        businessSheet.mid(barStart, businessSheet.indexOf(QLatin1Char('}'), barStart) - barStart);
    QVERIFY2(barRule.contains(QStringLiteral("background: ")
                              + Theme::tokenColor(QStringLiteral("surface-options-bar")).name()),
             "the restored business-class options bar uses its surface token");
    QVERIFY2(barRule.contains(QStringLiteral("border-bottom: 1px solid ")
                              + Theme::tokenColor(QStringLiteral("border-options-bar")).name()),
             "the restored business-class options bar has the gold edge");
    QCOMPARE(Theme::tokenColor(QStringLiteral("surface-canvas")).rgb(),
             Theme::shade(QColor(0x1f, 0x21, 0x25), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border")).rgb(),
             Theme::shade(QColor(0xbd, 0xac, 0x50), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border-header")).rgb(),
             Theme::shade(QColor(0xbd, 0xac, 0x50), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border-subtle")).rgb(),
             Theme::shade(QColor(0x7a, 0x72, 0x42), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border-column")).rgb(),
             Theme::shade(QColor(0x3f, 0x42, 0x47), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border-tab")).rgb(),
             Theme::shade(QColor(0x3f, 0x42, 0x47), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border-disabled")).rgb(),
             Theme::shade(QColor(0x4a, 0x4d, 0x52), 1).rgb());
    QVERIFY2(Theme::tokenColor(QStringLiteral("border-column")).red()
                 <= Theme::tokenColor(QStringLiteral("border-column")).blue() + 8,
             "the business-class column border is neutral, not yellow");
    QVERIFY2(Theme::tokenColor(QStringLiteral("border-tab")).red()
                 <= Theme::tokenColor(QStringLiteral("border-tab")).blue() + 8,
             "the business-class tab border is neutral, not yellow");
    QVERIFY2(Theme::tokenColor(QStringLiteral("border-disabled")).red()
                 <= Theme::tokenColor(QStringLiteral("border-disabled")).blue() + 8,
             "the business-class disabled border is neutral, not yellow");
    QCOMPARE(Theme::tokenColor(QStringLiteral("layer-selected")).rgb(),
             Theme::shade(QColor(0x4e, 0x4f, 0x53), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("content-layer-selected")).rgb(),
             QColor(0xf5, 0xf5, 0xf5).rgb());

    auto* button = window->findChild<QToolButton*>(QStringLiteral("menuThemeButton"));
    QVERIFY(button != nullptr);
    QCOMPARE(button->icon().pixmap(16, 16).toImage(),
             pictura::icon(QStringLiteral("theme.sun")).pixmap(16, 16).toImage());

    window->setBrightnessLevel(3);
    QCOMPARE(window->themeFamily(), 4);
    QCOMPARE(Theme::currentFamily(), Theme::ThemeFamily::BusinessClass);
    QCOMPARE(Theme::currentLevel(), 3);
    QCOMPARE(qApp->styleSheet(), Theme::styleSheet(Theme::ThemeFamily::BusinessClass, 3));
    QCOMPARE(pictura::loadPreferences().themeFamily, 4);
}

void ThemeApplyTest::flamingoRestoresAtStartup()
{
    using pictura::Theme;
    const auto restore = qScopeGuard([&] {
        Theme::apply(Theme::kDefaultFamily, Theme::kDefaultLevel);
    });
    Theme::apply(Theme::ThemeFamily::Dark, Theme::kDefaultLevel);
    seedThemePreferences(5, 2);
    const QString flamingoSheet = Theme::styleSheet(Theme::ThemeFamily::Flamingo, 2);

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window != nullptr);
    QCOMPARE(window->themeFamily(), 5);
    QCOMPARE(Theme::currentFamily(), Theme::ThemeFamily::Flamingo);
    QCOMPARE(Theme::currentLevel(), 2);
    QCOMPARE(qApp->styleSheet(), flamingoSheet);
    QCOMPARE(themeTokenValue(Theme::ThemeFamily::Flamingo, 2, QStringLiteral("border-width-tab")),
             QStringLiteral("0"));
    QCOMPARE(themeTokenValue(Theme::ThemeFamily::Flamingo, 2, QStringLiteral("border-width-input")),
             QStringLiteral("0"));
    const int menuStart = flamingoSheet.indexOf(QStringLiteral("QMenuBar { "));
    QVERIFY(menuStart >= 0);
    const QString menuRule =
        flamingoSheet.mid(menuStart, flamingoSheet.indexOf(QLatin1Char('}'), menuStart) - menuStart);
    QVERIFY2(menuRule.contains(QStringLiteral("border-top: 1px solid ")
                               + Theme::tokenColor(QStringLiteral("border-header")).name()),
             "the restored flamingo menu bar has the lavender top border");
    const int tabStart = flamingoSheet.indexOf(QStringLiteral("QTabBar#panelTabBar::tab { "));
    QVERIFY(tabStart >= 0);
    const QString tabRule =
        flamingoSheet.mid(tabStart, flamingoSheet.indexOf(QLatin1Char('}'), tabStart) - tabStart);
    QVERIFY2(tabRule.contains(QStringLiteral("border: 0px solid ")),
             "the restored flamingo panel tabs are borderless");
    const int inputStart = flamingoSheet.indexOf(
        QStringLiteral("QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit, QTextEdit { "));
    QVERIFY(inputStart >= 0);
    const QString inputRule =
        flamingoSheet.mid(inputStart, flamingoSheet.indexOf(QLatin1Char('}'), inputStart) - inputStart);
    QVERIFY2(inputRule.contains(QStringLiteral("border: 0px solid ")),
             "the restored flamingo input fields are borderless");
    QCOMPARE(Theme::tokenColor(QStringLiteral("surface-canvas")).rgb(),
             Theme::shade(QColor(0xd9, 0xd9, 0xd9), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border")).rgb(),
             Theme::shade(QColor(0xc3, 0xb2, 0xd6), 1).rgb());

    auto* button = window->findChild<QToolButton*>(QStringLiteral("menuThemeButton"));
    QVERIFY(button != nullptr);
    QCOMPARE(button->icon().pixmap(16, 16).toImage(),
             pictura::icon(QStringLiteral("theme.moon")).pixmap(16, 16).toImage());

    window->setBrightnessLevel(3);
    QCOMPARE(window->themeFamily(), 5);
    QCOMPARE(Theme::currentFamily(), Theme::ThemeFamily::Flamingo);
    QCOMPARE(Theme::currentLevel(), 3);
    QCOMPARE(qApp->styleSheet(), Theme::styleSheet(Theme::ThemeFamily::Flamingo, 3));
    QCOMPARE(pictura::loadPreferences().themeFamily, 5);
}

void ThemeApplyTest::corrosionRestoresAtStartup()
{
    using pictura::Theme;
    const auto restore = qScopeGuard([&] {
        Theme::apply(Theme::kDefaultFamily, Theme::kDefaultLevel);
    });
    Theme::apply(Theme::ThemeFamily::Dark, Theme::kDefaultLevel);
    seedThemePreferences(6, 2);
    const QString corrosionSheet = Theme::styleSheet(Theme::ThemeFamily::Corrosion, 2);

    auto window = pictura::test::makeMainWindow();
    QVERIFY(window != nullptr);
    QCOMPARE(window->themeFamily(), 6);
    QCOMPARE(Theme::currentFamily(), Theme::ThemeFamily::Corrosion);
    QCOMPARE(Theme::currentLevel(), 2);
    QCOMPARE(qApp->styleSheet(), corrosionSheet);
    QCOMPARE(themeTokenValue(Theme::ThemeFamily::Corrosion, 2, QStringLiteral("border-width-tab")),
             QStringLiteral("1"));
    QCOMPARE(themeTokenValue(Theme::ThemeFamily::Corrosion, 2, QStringLiteral("border-width-input")),
             QStringLiteral("1"));
    const int menuStart = corrosionSheet.indexOf(QStringLiteral("QMenuBar { "));
    QVERIFY(menuStart >= 0);
    const QString menuRule =
        corrosionSheet.mid(menuStart, corrosionSheet.indexOf(QLatin1Char('}'), menuStart) - menuStart);
    QVERIFY2(menuRule.contains(QStringLiteral("border-top: 1px solid ")
                               + Theme::tokenColor(QStringLiteral("border-header")).name()),
             "the restored corrosion menu bar has the dark-brown top border");
    const int statusStart = corrosionSheet.indexOf(QStringLiteral("QStatusBar { "));
    QVERIFY(statusStart >= 0);
    const QString statusRule =
        corrosionSheet.mid(statusStart, corrosionSheet.indexOf(QLatin1Char('}'), statusStart) - statusStart);
    QVERIFY2(statusRule.contains(QStringLiteral("border-top: 1px solid ")
                                 + Theme::tokenColor(QStringLiteral("border-subtle")).name()),
             "the restored corrosion status bar has the subtle brown top border");
    const int barStart = corrosionSheet.indexOf(QStringLiteral("QToolBar#optionsBar { "));
    QVERIFY(barStart >= 0);
    const QString barRule =
        corrosionSheet.mid(barStart, corrosionSheet.indexOf(QLatin1Char('}'), barStart) - barStart);
    QVERIFY2(barRule.contains(QStringLiteral("background: ")
                              + Theme::tokenColor(QStringLiteral("surface-options-bar")).name()),
             "the restored corrosion options bar uses its surface token");
    QVERIFY2(barRule.contains(QStringLiteral("border-bottom: 1px solid ")
                              + Theme::tokenColor(QStringLiteral("border-options-bar")).name()),
             "the restored corrosion options bar has the dark-brown edge");
    QCOMPARE(Theme::tokenColor(QStringLiteral("surface-canvas")).rgb(),
             Theme::shade(QColor(0x42, 0x38, 0x34), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("surface-options-bar")).rgb(),
             Theme::shade(QColor(0x7d, 0x70, 0x5e), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border-options-bar")).rgb(),
             Theme::shade(QColor(0x62, 0x56, 0x49), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border")).rgb(),
             Theme::shade(QColor(0x5a, 0x4e, 0x44), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border-header")).rgb(),
             Theme::shade(QColor(0x5b, 0x4f, 0x45), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border-subtle")).rgb(),
             Theme::shade(QColor(0x6a, 0x5d, 0x51), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border-column")).rgb(),
             Theme::shade(QColor(0x65, 0x58, 0x4e), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border-tab")).rgb(),
             Theme::shade(QColor(0x5c, 0x50, 0x46), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("border-disabled")).rgb(),
             Theme::shade(QColor(0x6e, 0x62, 0x55), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("layer-selected")).rgb(),
             Theme::shade(QColor(0x95, 0x88, 0x7b), 1).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("content-layer-selected")).rgb(),
             QColor(0xf7, 0xf2, 0xea).rgb());
    QCOMPARE(Theme::tokenColor(QStringLiteral("selection")).rgb(),
             QColor(0x8a, 0x5a, 0x3c).rgb());

    auto* button = window->findChild<QToolButton*>(QStringLiteral("menuThemeButton"));
    QVERIFY(button != nullptr);
    QCOMPARE(button->icon().pixmap(16, 16).toImage(),
             pictura::icon(QStringLiteral("theme.sun")).pixmap(16, 16).toImage());

    window->setBrightnessLevel(3);
    QCOMPARE(window->themeFamily(), 6);
    QCOMPARE(Theme::currentFamily(), Theme::ThemeFamily::Corrosion);
    QCOMPARE(Theme::currentLevel(), 3);
    QCOMPARE(qApp->styleSheet(), Theme::styleSheet(Theme::ThemeFamily::Corrosion, 3));
    QCOMPARE(pictura::loadPreferences().themeFamily, 6);
}

namespace picturaQtTest_ThemeApplyTest {
int main(int argc, char* argv[])
{
    return pictura::test::shardedMain<ThemeApplyTest>(argc, argv);
}
PICTURA_QT_TEST_REGISTER(ThemeApplyTest)
}

#include "tst_theme_apply.moc"
