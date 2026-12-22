#include <QtTest/QtTest>

#include <QtCore/QString>
#include <QtCore/QVector>
#include <QtGui/QColor>

#include "theme.h"
#include "visual_assets.h"

using pictura::Theme;
using pictura::ThemeToken;

namespace {

QString declaration(const QString& sheet, const QString& selector)
{
    const qsizetype start = sheet.indexOf(selector);
    if (start < 0) {
        return {};
    }
    return sheet.mid(start, sheet.indexOf(QLatin1Char('}'), start) - start);
}

bool isPaintOnlyToken(const QString& key)
{
    return key == QLatin1String("graph-fill") || key == QLatin1String("graph-axis")
           || key == QLatin1String("icon") || key == QLatin1String("quick-mask-active")
           || key == QLatin1String("layer-selected")
           || key == QLatin1String("content-layer-selected");
}

} // namespace

class CorrosionThemeTest : public QObject {
    Q_OBJECT

private slots:
    void corrosionFamilyTokensAreConsistent();
};

void CorrosionThemeTest::corrosionFamilyTokensAreConsistent()
{
    const auto tokenOf = [](const QVector<ThemeToken>& tokens, const QString& key) {
        for (const ThemeToken& token : tokens) {
            if (token.key == key) {
                return QColor(token.value);
            }
        }
        return QColor();
    };
    const auto isEarthy = [](const QColor& color) {
        return color.red() > color.green() && color.green() > color.blue();
    };
    using Family = Theme::ThemeFamily;
    QCOMPARE(Theme::familyName(Family::Corrosion), QStringLiteral("corrosion"));
    QCOMPARE(Theme::familyFromName(QStringLiteral("corrosion")), Family::Corrosion);
    QCOMPARE(Theme::familyFromName(QStringLiteral("Corrosion")), Family::Corrosion);
    QCOMPARE(Theme::familyFromIndex(6), Family::Corrosion);
    QCOMPARE(Theme::familyIndex(Family::Corrosion), 6);
    QVERIFY(!Theme::isLightFamily(Family::Corrosion));
    QCOMPARE(Theme::kFamilyCount, 7);
    QCOMPARE(Theme::familyFromIndex(99), Family::Dark);

    const QVector<ThemeToken> dark = Theme::tokens(Family::Dark, Theme::kDefaultLevel);
    const QVector<ThemeToken> corrosion = Theme::tokens(Family::Corrosion, Theme::kDefaultLevel);
    QCOMPARE(corrosion.size(), dark.size());
    for (int i = 0; i < dark.size(); ++i) {
        QCOMPARE(corrosion.at(i).key, dark.at(i).key);
        QCOMPARE(corrosion.at(i).color, dark.at(i).color);
    }
    QCOMPARE(tokenOf(corrosion, QStringLiteral("surface")), QColor(0x7d, 0x70, 0x60));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("surface-canvas")), QColor(0x42, 0x38, 0x34));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("surface-menu-bar")), QColor(0x45, 0x39, 0x34));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("surface-header")), QColor(0x65, 0x58, 0x4e));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("surface-recessed")), QColor(0x62, 0x56, 0x4b));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("surface-field")), QColor(0x74, 0x67, 0x59));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("surface-panel")), QColor(0x7b, 0x72, 0x60));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("surface-color-footer")), QColor(0x6e, 0x62, 0x55));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("layer-selected")), QColor(0x95, 0x88, 0x7b));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("content-layer-selected")),
             QColor(0xf7, 0xf2, 0xea));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("surface-options-bar")), QColor(0x7d, 0x70, 0x5e));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("border-options-bar")), QColor(0x62, 0x56, 0x49));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("selection")), QColor(0x8a, 0x5a, 0x3c));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("accent")), QColor(0xc4, 0x7b, 0x4a));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("content-link")), QColor(0xd6, 0xa8, 0x78));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("border")), QColor(0x5a, 0x4e, 0x44));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("border-header")), QColor(0x5b, 0x4f, 0x45));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("border-subtle")), QColor(0x6a, 0x5d, 0x51));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("border-column")), QColor(0x65, 0x58, 0x4e));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("border-tab")), QColor(0x5c, 0x50, 0x46));
    QCOMPARE(tokenOf(corrosion, QStringLiteral("border-disabled")), QColor(0x6e, 0x62, 0x55));

    const QColor surface = tokenOf(corrosion, QStringLiteral("surface"));
    const QColor content = tokenOf(corrosion, QStringLiteral("content-body"));
    const QColor selection = tokenOf(corrosion, QStringLiteral("selection"));
    const QColor accent = tokenOf(corrosion, QStringLiteral("accent"));
    QVERIFY2(isEarthy(surface), "corrosion surfaces are earthy brown");
    QVERIFY2(content.lightness() > surface.lightness(),
             "corrosion text and icons are lighter than the surface");
    QVERIFY2(selection.red() > selection.green() && selection.green() > selection.blue()
                 && selection.red() < 0xa0,
             "corrosion selection is a toned-down rust");
    QVERIFY2(accent.red() > accent.green() && accent.green() > accent.blue()
                 && accent.red() < 0xe0,
             "corrosion accent is a toned-down copper");
    QVERIFY2(tokenOf(corrosion, QStringLiteral("border")).lightness() < surface.lightness(),
             "corrosion borders are darker than the panel surface");

    const QString sheet = Theme::styleSheet(Family::Corrosion, Theme::kDefaultLevel);
    QVERIFY(declaration(sheet, QStringLiteral("QToolBar#optionsBar { "))
                .contains(QStringLiteral("background: #7d705e")));
    QVERIFY(declaration(sheet, QStringLiteral("QToolBar#optionsBar { "))
                .contains(QStringLiteral("border-bottom: 1px solid #625649")));
    QVERIFY(declaration(sheet, QStringLiteral("QMenuBar { "))
                .contains(QStringLiteral("background: #453934")));
    QVERIFY(declaration(sheet, QStringLiteral("QMenuBar { "))
                .contains(QStringLiteral("border-top: 1px solid #5b4f45")));
    QVERIFY(declaration(sheet, QStringLiteral("QStatusBar { "))
                .contains(QStringLiteral("border-top: 1px solid #6a5d51")));
    QVERIFY(declaration(sheet, QStringLiteral("QWidget#workspaceFrameLine { "))
                .contains(QStringLiteral("background: #5a4e44")));
    QVERIFY(declaration(sheet, QStringLiteral("QWidget#panelColumnContainer { "))
                .contains(QStringLiteral("border-left: 1px solid #65584e")));
    QVERIFY(declaration(sheet, QStringLiteral("QTabBar#panelTabBar::tab { "))
                .contains(QStringLiteral("border: 1px solid #5c5046")));

    for (int level = 0; level < Theme::kLevelCount; ++level) {
        const QVector<ThemeToken> tokens = Theme::tokens(Family::Corrosion, level);
        QVERIFY2(!tokens.isEmpty(), "the corrosion family exposes its tokens");
        const QColor levelSurface = tokenOf(tokens, QStringLiteral("surface"));
        const QColor canvas = tokenOf(tokens, QStringLiteral("surface-canvas"));
        const QColor body = tokenOf(tokens, QStringLiteral("content-body"));
        const QColor barSurface = tokenOf(tokens, QStringLiteral("surface-options-bar"));
        const QColor barEdge = tokenOf(tokens, QStringLiteral("border-options-bar"));
        QVERIFY2(isEarthy(levelSurface), "corrosion surfaces stay earthy brown at every level");
        QVERIFY2(isEarthy(canvas) && canvas.lightness() < levelSurface.lightness(),
                 "the corrosion workspace stays a darker earthy brown");
        QVERIFY2(body.lightness() > levelSurface.lightness(),
                 "corrosion text and icons stay lighter than the surface");
        QVERIFY2(barSurface.isValid() && barEdge.isValid(),
                 "the corrosion options bar tokens resolve at every level");
        QVERIFY2(barSurface != barEdge, "the corrosion options bar edge stays distinct");
        QVERIFY2(isEarthy(barEdge) && barEdge.lightness() < barSurface.lightness(),
                 "the corrosion options bar edge stays dark brown at every level");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-field-alternate"))
                     != tokenOf(tokens, QStringLiteral("surface-field")),
                 "the corrosion alternate row stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("content-disabled-menu"))
                     != tokenOf(tokens, QStringLiteral("content-disabled")),
                 "the corrosion disabled menu text stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("border-subtle-alt"))
                     != tokenOf(tokens, QStringLiteral("border-subtle")),
                 "the corrosion subtle border shade stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("border-header"))
                     != tokenOf(tokens, QStringLiteral("surface-header")),
                 "the corrosion header border stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("scrollbar-thumb-hover"))
                     != tokenOf(tokens, QStringLiteral("scrollbar-thumb")),
                 "the corrosion scrollbar hover stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-hover")) != levelSurface,
                 "the corrosion hover surface stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-pressed")) != levelSurface,
                 "the corrosion pressed surface stays distinct");

        const QString qss = Theme::styleSheet(Family::Corrosion, level);
        QVERIFY2(!qss.contains(QStringLiteral("${")), "no placeholder survives substitution");
        const QString barRule = declaration(qss, QStringLiteral("QToolBar#optionsBar { "));
        QVERIFY2(barRule.contains(QStringLiteral("background: ") + barSurface.name()),
                 "the corrosion options bar rule uses the level surface token");
        QVERIFY2(barRule.contains(QStringLiteral("border-bottom: 1px solid ") + barEdge.name()),
                 "the corrosion options bar rule uses the level edge token");
        QVERIFY(declaration(qss, QStringLiteral("QMenuBar { "))
                    .contains(QStringLiteral("border-top: 1px solid ")
                              + tokenOf(tokens, QStringLiteral("border-header")).name()));
        QVERIFY(declaration(qss, QStringLiteral("QStatusBar { "))
                    .contains(QStringLiteral("border-top: 1px solid ")
                              + tokenOf(tokens, QStringLiteral("border-subtle")).name()));
        QVERIFY(declaration(qss, QStringLiteral("QWidget#workspaceFrameLine { "))
                    .contains(QStringLiteral("background: ")
                              + tokenOf(tokens, QStringLiteral("border")).name()));
        QVERIFY(declaration(qss, QStringLiteral("QWidget#panelColumnContainer { "))
                    .contains(QStringLiteral("border-left: 1px solid ")
                              + tokenOf(tokens, QStringLiteral("border-column")).name()));
        QVERIFY(declaration(qss, QStringLiteral("QTabBar#panelTabBar::tab { "))
                    .contains(QStringLiteral("border: 1px solid ")
                              + tokenOf(tokens, QStringLiteral("border-tab")).name()));
        for (const ThemeToken& token : tokens) {
            if (!token.color || isPaintOnlyToken(token.key)) {
                continue;
            }
            QVERIFY2(qss.contains(token.value),
                     qPrintable(QStringLiteral("%1 (%2) is not used").arg(token.key, token.value)));
        }
    }

    QVERIFY(Theme::styleSheet(Family::Corrosion, 0) != Theme::styleSheet(Family::Corrosion, 3));
    QVERIFY(Theme::styleSheet(Family::Corrosion, 1) != Theme::styleSheet(Family::Dark, 1));
    QVERIFY2(sheet.contains(
                 pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron"))),
             "corrosion uses the dark-family light chevron");
    QVERIFY2(!sheet.contains(
                 pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron-light"))),
             "corrosion does not use the light-family dark chevron");

    QCOMPARE(tokenOf(Theme::tokens(Family::Dark, 1), QStringLiteral("surface")),
             QColor(0x4d, 0x4d, 0x4d));
    QCOMPARE(tokenOf(Theme::tokens(Family::Light, 1), QStringLiteral("surface")),
             QColor(0xe4, 0xe4, 0xe4));
    QCOMPARE(tokenOf(Theme::tokens(Family::Midnight, 1), QStringLiteral("surface")),
             QColor(0x17, 0x3a, 0x61));
    QCOMPARE(tokenOf(Theme::tokens(Family::Sand, 1), QStringLiteral("surface")),
             QColor(0xf1, 0xe3, 0xd3));
    QCOMPARE(tokenOf(Theme::tokens(Family::BusinessClass, 1), QStringLiteral("surface")),
             QColor(0x2e, 0x30, 0x34));
    QCOMPARE(tokenOf(Theme::tokens(Family::Flamingo, 1), QStringLiteral("surface")),
             QColor(0xe4, 0xe4, 0xe4));
    QCOMPARE(tokenOf(Theme::tokens(Family::Midnight, 1), QStringLiteral("border-options-bar")),
             QColor(0xff, 0x3d, 0x9a));
    QCOMPARE(tokenOf(Theme::tokens(Family::Sand, 1), QStringLiteral("border-options-bar")),
             QColor(0xff, 0xa3, 0x48));
    QCOMPARE(tokenOf(Theme::tokens(Family::BusinessClass, 1),
                     QStringLiteral("border-options-bar")),
             QColor(0xbd, 0xac, 0x50));
    QCOMPARE(tokenOf(Theme::tokens(Family::Flamingo, 1), QStringLiteral("border-options-bar")),
             QColor(0xc3, 0xb2, 0xd6));
}

#include "qt_test_support.h"

PICTURA_QT_TEST_MAIN(CorrosionThemeTest)
#include "tst_corrosion_theme.moc"
