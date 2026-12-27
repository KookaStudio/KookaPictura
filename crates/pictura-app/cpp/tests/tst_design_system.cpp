#include <QtTest/QtTest>
#include <QtTest/QSignalSpy>

#include <QtCore/QCoreApplication>
#include <QtGui/QIcon>
#include <QtGui/QImage>
#include <QtGui/QPainter>
#include <QtGui/QPalette>
#include <QtGui/QPixmap>
#include <QtSvg/QSvgRenderer>
#include <QtWidgets/QApplication>

#include <array>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHeaderView>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QMenu>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QRadioButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QSplitter>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QWidget>

#include "panels/color_swatch_widget.h"
#include "icons.h"
#include "panels/curve_widget.h"
#include "panels/histogram_panel.h"
#include "panels/navigator_panel.h"
#include "panels/numeric_field.h"
#include "panels/spectrum_bar.h"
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

QColor tokenColor(int level, const QString& key)
{
    for (const ThemeToken& token : Theme::tokens(level)) {
        if (token.key == key) {
            return QColor(token.value);
        }
    }
    return {};
}

QString tokenValue(int level, const QString& key)
{
    for (const ThemeToken& token : Theme::tokens(level)) {
        if (token.key == key) {
            return token.value;
        }
    }
    return {};
}

// The declaration block of `selector` in `qss`, or empty when it has no rule.
QString ruleBody(const QString& qss, const QString& selector)
{
    const int start = qss.indexOf(selector);
    if (start < 0) {
        return {};
    }
    const int open = qss.indexOf(QLatin1Char('{'), start);
    const int close = qss.indexOf(QLatin1Char('}'), open);
    if (open < 0 || close < 0) {
        return {};
    }
    return qss.mid(open + 1, close - open - 1);
}

// Tokens consumed only by custom-painted widgets, which the global stylesheet
// never references; the single-source rule below covers stylesheet-referenced
// tokens, not the whole paint-only set.
bool isPaintOnlyToken(const QString& key)
{
    return key == QLatin1String("graph-fill") || key == QLatin1String("graph-axis")
           || key == QLatin1String("icon") || key == QLatin1String("quick-mask-active")
           || key == QLatin1String("layer-selected")
           || key == QLatin1String("content-layer-selected");
}

bool imageHasColor(const QImage& image, const QColor& color)
{
    if (!color.isValid()) {
        return false;
    }
    const QRgb target = color.rgb() & 0x00ffffffu;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if ((image.pixel(x, y) & 0x00ffffffu) == target) {
                return true;
            }
        }
    }
    return false;
}

} // namespace

class DesignSystemTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();

    void tokensCoverColoursAndMetrics();
    void tokensClampTheLevel();
    void stylesheetSubstitutesEveryToken();
    void stylesheetDeclaresPrimitives();
    void menuPopupChrome();
    void loadingBannerRuleIsGone();
    void brushPressureTogglesAreFlatAtRest();
    void primitivesCarryTheirContract();
    void paletteMatchesTokens();
    void swatchPaintsDataColour();
    void paintedWidgetsUseTokens();
    void lightFamilyTokensAreConsistent();
    void midnightFamilyTokensAreConsistent();
    void sandFamilyTokensAreConsistent();
    void businessClassFamilyTokensAreConsistent();
    void flamingoFamilyTokensAreConsistent();
    void contrastShadeFollowsFamily();
    void numericFieldArrowIsInset();
    void inputsShareOneHeight();
    void inputFamilySharesSurfaceAndFont();
    void inputChevronsFollowTheme();
};

void DesignSystemTest::initTestCase()
{
    Theme::apply(Theme::kDefaultLevel);
}

void DesignSystemTest::tokensCoverColoursAndMetrics()
{
    for (int level = 0; level < Theme::kLevelCount; ++level) {
        const QVector<ThemeToken> tokens = Theme::tokens(level);
        QVERIFY(!tokens.isEmpty());
        for (const ThemeToken& token : tokens) {
            QVERIFY2(!token.key.isEmpty(), "every token has a key");
            QVERIFY2(!token.value.isEmpty(), qPrintable(token.key));
            if (token.color) {
                QVERIFY2(QColor(token.value).isValid(), qPrintable(token.value));
            }
        }
        // The derived shades the stylesheet uses are part of the contract.
        for (const char* key : {"content-disabled-menu", "border-subtle-alt", "surface-field-alternate",
                                "border-header", "scrollbar-thumb-hover", "surface-hover", "surface-pressed"}) {
            QVERIFY2(tokenColor(level, QLatin1String(key)).isValid(), key);
        }
    }

    // The CS6 drop accent is explicit and constant across levels.
    QCOMPARE(tokenColor(0, QStringLiteral("accent")), QColor(0x2a, 0x7f, 0xff));
    QCOMPARE(tokenColor(3, QStringLiteral("accent")), QColor(0x2a, 0x7f, 0xff));

    // The icon tint is a dedicated token, constant across dark levels.
    QCOMPARE(tokenColor(0, QStringLiteral("icon")), QColor(255, 255, 255));
    QCOMPARE(tokenColor(3, QStringLiteral("icon")), QColor(255, 255, 255));

    // Inline warning / info text is dark-on-yellow at every level.
    for (int level = 0; level < Theme::kLevelCount; ++level) {
        const QColor bg = tokenColor(level, QStringLiteral("surface-notice"));
        const QColor text = tokenColor(level, QStringLiteral("content-notice"));
        QCOMPARE(bg, tokenColor(0, QStringLiteral("surface-notice")));
        QVERIFY(bg.hue() >= 40 && bg.hue() <= 60 && bg.lightness() > 140);
        QVERIFY(text.lightness() < 48);
    }

    // Metrics join the same contract, once.
    QCOMPARE(tokenValue(1, QStringLiteral("border-width-panel")),
             QString::number(Theme::kPanelBorderWidth));
    QCOMPARE(tokenValue(1, QStringLiteral("border-width-tab")), QStringLiteral("1"));
    QCOMPARE(tokenValue(1, QStringLiteral("border-width-input")), QStringLiteral("1"));
    QCOMPARE(tokenValue(1, QStringLiteral("border-width-chrome")),
             QString::number(Theme::kChromeBorderWidth));
    QCOMPARE(tokenValue(1, QStringLiteral("divider-width-group")),
             QString::number(Theme::kGroupDividerWidth));
    QCOMPARE(tokenValue(1, QStringLiteral("slot-base-width")), QString::number(Theme::kSlotBaseW));
    QCOMPARE(tokenValue(1, QStringLiteral("slot-base-height")), QString::number(Theme::kSlotBaseH));
    QCOMPARE(tokenValue(1, QStringLiteral("slot-icon-max-width")), QString::number(Theme::kSlotIconMaxW));
    QCOMPARE(tokenValue(1, QStringLiteral("slot-icon-max-height")), QString::number(Theme::kSlotIconMaxH));
    QCOMPARE(tokenValue(1, QStringLiteral("shade-step")), QString::number(Theme::kShadeStep));
}

void DesignSystemTest::tokensClampTheLevel()
{
    QCOMPARE(Theme::tokens(-1).size(), Theme::tokens(0).size());
    for (const ThemeToken& token : Theme::tokens(0)) {
        QCOMPARE(tokenValue(-1, token.key), token.value);
    }
    for (const ThemeToken& token : Theme::tokens(Theme::kLevelCount - 1)) {
        QCOMPARE(tokenValue(99, token.key), token.value);
    }
}

void DesignSystemTest::stylesheetSubstitutesEveryToken()
{
    for (int level = 0; level < Theme::kLevelCount; ++level) {
        const QString qss = Theme::styleSheet(level);
        QVERIFY2(!qss.contains(QStringLiteral("${")), "no placeholder survives substitution");
        for (const ThemeToken& token : Theme::tokens(level)) {
            if (!token.color || isPaintOnlyToken(token.key)) {
                continue;
            }
            QVERIFY2(qss.contains(token.value),
                     qPrintable(QStringLiteral("%1 (%2) is not used").arg(token.key, token.value)));
        }
    }
}

void DesignSystemTest::stylesheetDeclaresPrimitives()
{
    const QString qss = Theme::styleSheet(Theme::kDefaultLevel);
    const char* selectors[] = {
        "QPushButton:hover",
        "QPushButton:pressed",
        "QPushButton:checked",
        "QPushButton:disabled",
        "QPushButton:focus",
        "QToolButton:hover",
        "QToolButton:pressed",
        "QToolButton:checked",
        "QToolButton:disabled",
        "QToolButton:focus",
        "QLineEdit:hover",
        "QLineEdit:focus",
        "QLineEdit:disabled",
        "QComboBox:focus",
        "QComboBox::drop-down",
        "QComboBox::down-arrow",
        "QComboBox QAbstractItemView",
        "QCheckBox::indicator",
        "QCheckBox::indicator:hover",
        "QCheckBox::indicator:checked",
        "QCheckBox::indicator:disabled",
        "QSlider::groove:horizontal",
        "QSlider::handle:horizontal",
        "QSlider::handle:horizontal:hover",
        "QSlider::groove:vertical",
        "QSlider::handle:vertical",
        "QTabBar::tab:hover",
        "QTabBar::tab:selected",
        "QTabBar#panelTabBar::tab",
        "QTabBar#documentTabBar::tab",
        "QMenu::item:selected",
        "QMenu::item:disabled",
        "QMenu::icon",
        "QMenu::indicator",
        "QMenu::separator",
        "QPushButton#colorSwatch",
        "QLineEdit QToolButton",
        "QComboBox QLineEdit",
        "QToolButton#workspaceSwitcher",
        "QWidget#percentField",
        "QWidget#panelHeaderBand",
        "QWidget#panelColumnHeader",
        "QGroupBox::title",
        "QRadioButton::indicator",
        "QRadioButton::indicator:checked",
        "QProgressBar::chunk",
        "QHeaderView::section",
        "QSplitter::handle",
    };
    for (const char* selector : selectors) {
        QVERIFY2(qss.contains(QLatin1String(selector)), selector);
    }
}

// Menu popups cut their corners and inset icons so the left edge is not cramped.
void DesignSystemTest::menuPopupChrome()
{
    QMenu menu;
    QPixmap swatch(16, 16);
    swatch.fill(Qt::red);
    QAction* first = menu.addAction(QIcon(swatch), QStringLiteral("With icon"));
    QVERIFY(first != nullptr);
    menu.addAction(QStringLiteral("No icon"));
    menu.setActiveAction(first);
    menu.ensurePolished();
    menu.show();
    QCoreApplication::processEvents();
    const QImage image = menu.grab().toImage().convertToFormat(QImage::Format_ARGB32);
    menu.hide();

    QVERIFY2(!image.isNull(), "menu rendered");
    QVERIFY2(image.pixelColor(0, 0).alpha() < 255,
             "the rounded outline leaves the corner transparent");
    const QColor selection =
        tokenColor(Theme::kDefaultLevel, QStringLiteral("selection"));
    QVERIFY2(image.pixelColor(1, 1) != selection && image.pixelColor(2, 2) != selection,
             "the inset keeps the selected row out of the rounded corner");

    int leftmost = image.width();
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            const QColor pixel = image.pixelColor(x, y);
            if (pixel.red() > 200 && pixel.green() < 80 && pixel.blue() < 80) {
                leftmost = qMin(leftmost, x);
            }
        }
    }
    QVERIFY2(leftmost >= Theme::scaled(8), qPrintable(QString::number(leftmost)));
}

// The synchronous loading banner is gone; the loading tab and its spinner are
// the open indication now.
void DesignSystemTest::loadingBannerRuleIsGone()
{
    const QString qss = Theme::styleSheet(Theme::kDefaultLevel);
    QVERIFY(!qss.contains(QStringLiteral("documentOpenBanner")));
}

// An object-scoped fill would paint an unchecked pressure toggle like a pressed
// one; both belong to the shared icon-button states instead.
void DesignSystemTest::brushPressureTogglesAreFlatAtRest()
{
    const QString qss = Theme::styleSheet(Theme::kDefaultLevel);
    for (const char* name : {"optionsBrushPressureOpacity", "optionsBrushPressureSize"}) {
        QVERIFY2(!qss.contains(QStringLiteral("QToolButton#%1").arg(QLatin1String(name))), name);
    }
}

void DesignSystemTest::primitivesCarryTheirContract()
{
    QPushButton button(QStringLiteral("OK"));
    QVERIFY(button.objectName().isEmpty());
    button.setCheckable(true);
    button.setChecked(true);
    QVERIFY(button.isChecked());

    QToolButton iconButton;
    iconButton.setAutoRaise(true);
    iconButton.setCheckable(true);
    QVERIFY(iconButton.autoRaise());
    QVERIFY(iconButton.isCheckable());

    QLineEdit edit;
    edit.setDisabled(true);
    QVERIFY(!edit.isEnabled());
    edit.setEnabled(true);
    QVERIFY(edit.focusPolicy() != Qt::NoFocus);

    pictura::NumericFieldConfig config;
    config.objectName = QStringLiteral("numericField");
    pictura::NumericField field(QStringLiteral("Size:"), config);
    QCOMPARE(field.objectName(), QStringLiteral("numericField"));

    QComboBox combo;
    combo.addItems({QStringLiteral("Normal"), QStringLiteral("Dissolve")});
    QCOMPARE(combo.count(), 2);

    QCheckBox box(QStringLiteral("Preview"));
    box.setChecked(true);
    QVERIFY(box.isChecked());
    box.setEnabled(false);
    QVERIFY(!box.isEnabled());

    QSlider slider(Qt::Horizontal);
    slider.setRange(0, 100);
    slider.setValue(40);
    QCOMPARE(slider.value(), 40);

    QTabBar panelTabs;
    panelTabs.setObjectName(QStringLiteral("panelTabBar"));
    panelTabs.addTab(QStringLiteral("Layers"));
    panelTabs.addTab(QStringLiteral("Channels"));
    QCOMPARE(panelTabs.objectName(), QStringLiteral("panelTabBar"));
    QCOMPARE(panelTabs.count(), 2);
    panelTabs.setCurrentIndex(1);
    QCOMPARE(panelTabs.currentIndex(), 1);

    QTabBar documentTabs;
    documentTabs.setObjectName(QStringLiteral("documentTabBar"));
    documentTabs.addTab(QStringLiteral("Untitled-1"));
    QCOMPARE(documentTabs.objectName(), QStringLiteral("documentTabBar"));

    QMenu menu;
    QAction* action = menu.addAction(QStringLiteral("Levels…"));
    QVERIFY(action != nullptr);
    QCOMPARE(menu.actions().size(), 1);

    pictura::ColorSwatchWidget swatch;
    QCOMPARE(swatch.objectName(), QStringLiteral("colorSwatch"));
    swatch.setColor(QColor(10, 20, 30));
    QCOMPARE(swatch.color(), QColor(10, 20, 30));
    swatch.setActive(true);
    QVERIFY(swatch.isActive());
    swatch.setActive(false);
    QVERIFY(!swatch.isActive());

    QWidget header;
    header.setObjectName(QStringLiteral("panelHeaderBand"));
    QCOMPARE(header.objectName(), QStringLiteral("panelHeaderBand"));

    QGroupBox group(QStringLiteral("Units"));
    group.setCheckable(true);
    group.setChecked(true);
    QVERIFY(group.isChecked());
    group.setEnabled(false);
    QVERIFY(!group.isEnabled());

    QRadioButton radio(QStringLiteral("PostScript"));
    radio.setChecked(true);
    QVERIFY(radio.isChecked());
    radio.setEnabled(false);
    QVERIFY(!radio.isEnabled());

    QProgressBar progress;
    progress.setRange(0, 100);
    progress.setValue(40);
    QCOMPARE(progress.value(), 40);
    progress.setEnabled(false);
    QVERIFY(!progress.isEnabled());

    QHeaderView tableHeader(Qt::Horizontal);
    QCOMPARE(tableHeader.orientation(), Qt::Horizontal);
    QCOMPARE(tableHeader.count(), 0);

    QSplitter splitter(Qt::Horizontal);
    splitter.addWidget(new QWidget);
    splitter.addWidget(new QWidget);
    QCOMPARE(splitter.count(), 2);
}

void DesignSystemTest::paletteMatchesTokens()
{
    const struct {
        QPalette::ColorRole role;
        const char* token;
    } roles[] = {
        {QPalette::Window, "surface-recessed"},
        {QPalette::WindowText, "content"},
        {QPalette::Base, "surface-field"},
        {QPalette::Text, "content-body"},
        {QPalette::Button, "surface-control"},
        {QPalette::ButtonText, "content-control"},
        {QPalette::Highlight, "selection"},
        {QPalette::HighlightedText, "content-on-selection"},
        {QPalette::ToolTipBase, "surface-tooltip"},
        {QPalette::ToolTipText, "content-tooltip"},
        {QPalette::Link, "content-link"},
        {QPalette::Mid, "border-control"},
        {QPalette::Dark, "border"},
    };
    for (int level = 0; level < Theme::kLevelCount; ++level) {
        Theme::apply(level);
        const QPalette palette = QApplication::palette();
        for (const auto& entry : roles) {
            // The palette carries 16-bit shade precision; the tokens are the
            // 8-bit contract, so compare the quantised values.
            QCOMPARE(palette.color(QPalette::Active, entry.role).rgba(),
                     tokenColor(level, QLatin1String(entry.token)).rgba());
        }
        QCOMPARE(palette.color(QPalette::Disabled, QPalette::Text).rgba(),
                 tokenColor(level, QStringLiteral("content-disabled")).rgba());
    }
    Theme::apply(Theme::kDefaultLevel);
}

void DesignSystemTest::swatchPaintsDataColour()
{
    pictura::ColorSwatchWidget swatch;
    swatch.resize(40, 24);

    QSignalSpy spy(&swatch, &QPushButton::clicked);
    QVERIFY(spy.isValid());
    QTest::mouseClick(&swatch, Qt::LeftButton, Qt::NoModifier, QPoint(20, 12));
    QCOMPARE(spy.count(), 1);

    swatch.setColor(QColor(255, 0, 0));
    QCOMPARE(swatch.property("color").value<QColor>(), QColor(255, 0, 0));
    const QImage painted = swatch.grab().toImage();
    QCOMPARE(painted.pixelColor(20, 12), QColor(255, 0, 0));

    // An invalid colour is the empty state: the data fill is gone.
    swatch.setColor(QColor());
    QVERIFY(!swatch.color().isValid());
    const QImage empty = swatch.grab().toImage();
    QVERIFY2(empty.pixelColor(20, 12) != QColor(255, 0, 0), "the fill cleared");
}

void DesignSystemTest::paintedWidgetsUseTokens()
{
    Theme::apply(Theme::kDefaultLevel);
    const QColor inputSurface = Theme::tokenColor(QStringLiteral("surface-input"));
    const QColor inputOutline = Theme::tokenColor(QStringLiteral("border-input"));
    const QColor graphFillColor = Theme::tokenColor(QStringLiteral("graph-fill"));
    QVERIFY(inputSurface.isValid());
    QVERIFY(inputOutline.isValid());
    QVERIFY(graphFillColor.isValid());

    pictura::CurveWidget curve;
    curve.resize(200, 120);
    std::array<int, 256> bins{};
    for (int i = 0; i < 128; ++i) {
        bins[static_cast<std::size_t>(i)] = 100;
    }
    curve.setBins(bins);
    const QImage curveImage = curve.grab().toImage();
    QVERIFY2(imageHasColor(curveImage, inputSurface), "curve plot background is the surface-input token");
    QVERIFY2(imageHasColor(curveImage, graphFillColor), "curve histogram uses the graph-fill token");

    pictura::SpectrumBar spectrum;
    spectrum.resize(120, 16);
    QVERIFY2(imageHasColor(spectrum.grab().toImage(), inputOutline),
             "spectrum border is the border-input token");

    pictura::HistogramView histogram;
    histogram.resize(200, 120);
    QVERIFY2(imageHasColor(histogram.grab().toImage(), inputSurface),
             "histogram background is the surface-input token");

    pictura::NavigatorThumbnail navigator;
    navigator.resize(160, 120);
    QVERIFY2(imageHasColor(navigator.grab().toImage(), inputSurface),
             "navigator thumbnail background is the surface-input token");
}

void DesignSystemTest::lightFamilyTokensAreConsistent()
{
    const auto tokenOf = [](const QVector<ThemeToken>& tokens, const QString& key) {
        for (const ThemeToken& token : tokens) {
            if (token.key == key) {
                return QColor(token.value);
            }
        }
        return QColor();
    };
    for (int level = 0; level < Theme::kLevelCount; ++level) {
        const QVector<ThemeToken> tokens = Theme::tokens(Theme::ThemeFamily::Light, level);
        QVERIFY2(!tokens.isEmpty(), "the light family exposes its tokens");
        // A light surface must be lighter than its text/icon roles.
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface")).lightness()
                     > tokenOf(tokens, QStringLiteral("content-body")).lightness(),
                 "the light panel is lighter than its text");
        // The derived alternate row must not clamp back onto the base surface.
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-field-alternate"))
                     != tokenOf(tokens, QStringLiteral("surface-field")),
                 "the light alternate row stays distinct");
    }
    QCOMPARE(Theme::familyName(Theme::ThemeFamily::Light), QStringLiteral("light"));
    QCOMPARE(Theme::familyFromName(QStringLiteral("light")), Theme::ThemeFamily::Light);
    QCOMPARE(Theme::familyFromName(QStringLiteral("nonsense")), Theme::ThemeFamily::Dark);

    // The baked select chevron (QSS cannot tint) is chosen per family.
    QVERIFY2(Theme::styleSheet(Theme::ThemeFamily::Dark, 1)
                 .contains(pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron"))),
             "the dark family uses the light-coloured chevron asset");
    QVERIFY2(Theme::styleSheet(Theme::ThemeFamily::Light, 1)
                 .contains(pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron-light"), true)),
             "the light family uses the dark-coloured chevron asset");
}

void DesignSystemTest::midnightFamilyTokensAreConsistent()
{
    const auto tokenOf = [](const QVector<ThemeToken>& tokens, const QString& key) {
        for (const ThemeToken& token : tokens) {
            if (token.key == key) {
                return QColor(token.value);
            }
        }
        return QColor();
    };
    using Family = Theme::ThemeFamily;
    QCOMPARE(Theme::familyName(Family::Midnight), QStringLiteral("midnight"));
    QCOMPARE(Theme::familyFromName(QStringLiteral("midnight")), Family::Midnight);
    QCOMPARE(Theme::familyFromName(QStringLiteral("Midnight")), Family::Midnight);
    QCOMPARE(Theme::familyFromIndex(2), Family::Midnight);
    QCOMPARE(Theme::familyIndex(Family::Midnight), 2);
    QCOMPARE(Theme::familyFromIndex(99), Family::Dark);
    QCOMPARE(Theme::kFamilyCount, 7);

    const QVector<ThemeToken> dark = Theme::tokens(Family::Dark, Theme::kDefaultLevel);
    const QVector<ThemeToken> midnight = Theme::tokens(Family::Midnight, Theme::kDefaultLevel);
    QCOMPARE(midnight.size(), dark.size());
    for (int i = 0; i < dark.size(); ++i) {
        QCOMPARE(midnight.at(i).key, dark.at(i).key);
        QCOMPARE(midnight.at(i).color, dark.at(i).color);
    }
    QCOMPARE(tokenOf(midnight, QStringLiteral("surface-canvas")), QColor(0x0f, 0x20, 0x33));
    QCOMPARE(tokenOf(midnight, QStringLiteral("surface")), QColor(0x17, 0x3a, 0x61));
    QCOMPARE(tokenOf(midnight, QStringLiteral("surface-header")), QColor(0x14, 0x2f, 0x4c));
    QCOMPARE(tokenOf(midnight, QStringLiteral("surface-field")), QColor(0x17, 0x33, 0x55));
    QCOMPARE(tokenOf(midnight, QStringLiteral("selection")), QColor(0x24, 0x58, 0x92));
    const QColor midnightBar = tokenOf(midnight, QStringLiteral("surface-options-bar"));
    const QColor midnightEdge = tokenOf(midnight, QStringLiteral("border-options-bar"));
    QCOMPARE(midnightBar, QColor(0x14, 0x2f, 0x4c));
    QCOMPARE(midnightEdge, QColor(0xff, 0x3d, 0x9a));
    QVERIFY2(midnightBar.lightness()
                 < tokenOf(midnight, QStringLiteral("surface")).lightness(),
             "the midnight options bar is darker than the panel surface");
    QVERIFY2(midnightEdge.red() > midnightEdge.green()
                 && midnightEdge.blue() > midnightEdge.green(),
             "the midnight options bar edge is hot pink");
    const QString midnightBarRule = declaration(
        Theme::styleSheet(Family::Midnight, Theme::kDefaultLevel),
        QStringLiteral("QToolBar#optionsBar { "));
    QVERIFY(midnightBarRule.contains(QStringLiteral("background: #142f4c")));
    QVERIFY(midnightBarRule.contains(QStringLiteral("border-bottom: 1px solid #ff3d9a")));

    for (int level = 0; level < Theme::kLevelCount; ++level) {
        const QVector<ThemeToken> tokens = Theme::tokens(Family::Midnight, level);
        QVERIFY2(!tokens.isEmpty(), "the midnight family exposes its tokens");
        const QColor surface = tokenOf(tokens, QStringLiteral("surface"));
        const QColor canvas = tokenOf(tokens, QStringLiteral("surface-canvas"));
        const QColor content = tokenOf(tokens, QStringLiteral("content-body"));
        const QColor barSurface = tokenOf(tokens, QStringLiteral("surface-options-bar"));
        const QColor barEdge = tokenOf(tokens, QStringLiteral("border-options-bar"));
        QVERIFY2(barSurface.isValid() && barEdge.isValid(),
                 "the midnight options bar tokens resolve at every level");
        QVERIFY2(barSurface.lightness() < surface.lightness(),
                 "the midnight options bar stays darker than the panel surface");
        QVERIFY2(barSurface != barEdge, "the midnight options bar edge stays distinct");
        QVERIFY2(barEdge.red() > barEdge.green() && barEdge.blue() > barEdge.green(),
                 "the midnight options bar edge stays hot pink at every level");
        QVERIFY2(surface.blue() > surface.red() && surface.blue() > surface.green(),
                 "midnight surfaces are blue-tinted");
        QVERIFY2(canvas.blue() > canvas.red() && canvas.lightness() < surface.lightness(),
                 "midnight canvas is a deep navy below the panel");
        QVERIFY2(content.lightness() > surface.lightness(),
                 "midnight text and icons are lighter than the surface");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-field-alternate"))
                     != tokenOf(tokens, QStringLiteral("surface-field")),
                 "the midnight alternate row stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("content-disabled-menu"))
                     != tokenOf(tokens, QStringLiteral("content-disabled")),
                 "the midnight disabled menu text stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("border-subtle-alt"))
                     != tokenOf(tokens, QStringLiteral("border-subtle")),
                 "the midnight subtle border shade stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("border-header"))
                     != tokenOf(tokens, QStringLiteral("surface-header")),
                 "the midnight header border stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("scrollbar-thumb-hover"))
                     != tokenOf(tokens, QStringLiteral("scrollbar-thumb")),
                 "the midnight scrollbar hover stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-hover")) != surface,
                 "the midnight hover surface stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-pressed")) != surface,
                 "the midnight pressed surface stays distinct");

        const QString qss = Theme::styleSheet(Family::Midnight, level);
        QVERIFY2(!qss.contains(QStringLiteral("${")), "no placeholder survives substitution");
        const QString barRule =
            declaration(qss, QStringLiteral("QToolBar#optionsBar { "));
        QVERIFY2(barRule.contains(QStringLiteral("background: ") + barSurface.name()),
                 "the midnight options bar rule uses the level surface token");
        QVERIFY2(barRule.contains(QStringLiteral("border-bottom: 1px solid ") + barEdge.name()),
                 "the midnight options bar rule uses the level edge token");
        for (const ThemeToken& token : tokens) {
            if (!token.color || isPaintOnlyToken(token.key)) {
                continue;
            }
            QVERIFY2(qss.contains(token.value),
                     qPrintable(QStringLiteral("%1 (%2) is not used").arg(token.key, token.value)));
        }
    }

    QVERIFY(Theme::styleSheet(Family::Midnight, 1) != Theme::styleSheet(Family::Dark, 1));
    QVERIFY(Theme::styleSheet(Family::Midnight, 0) != Theme::styleSheet(Family::Midnight, 3));
    QVERIFY2(Theme::styleSheet(Family::Midnight, 1)
                 .contains(pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron"))),
             "midnight uses the dark-family light chevron");
    QVERIFY2(!Theme::styleSheet(Family::Midnight, 1)
                  .contains(pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron-light"), true)),
             "midnight does not use the light-family dark chevron");

    QCOMPARE(tokenOf(Theme::tokens(Family::Dark, 1), QStringLiteral("surface")),
             QColor(0x4d, 0x4d, 0x4d));
    QCOMPARE(tokenOf(Theme::tokens(Family::Light, 1), QStringLiteral("surface")),
             QColor(0xe4, 0xe4, 0xe4));
    QCOMPARE(tokenOf(Theme::tokens(Family::Dark, 1), QStringLiteral("surface-options-bar")),
             QColor(0x4d, 0x4d, 0x4d));
    QCOMPARE(tokenOf(Theme::tokens(Family::Dark, 1), QStringLiteral("border-options-bar")),
             QColor(0x2e, 0x2e, 0x2e));
    QCOMPARE(tokenOf(Theme::tokens(Family::Light, 1), QStringLiteral("surface-options-bar")),
             QColor(0xe4, 0xe4, 0xe4));
    QCOMPARE(tokenOf(Theme::tokens(Family::Light, 1), QStringLiteral("border-options-bar")),
             QColor(0xb0, 0xb0, 0xb0));
    const QString darkBarRule = declaration(
        Theme::styleSheet(Family::Dark, Theme::kDefaultLevel),
        QStringLiteral("QToolBar#optionsBar { "));
    QVERIFY(darkBarRule.contains(QStringLiteral("background: #4d4d4d")));
    QVERIFY(darkBarRule.contains(QStringLiteral("border-bottom: 1px solid #2e2e2e")));
}

void DesignSystemTest::sandFamilyTokensAreConsistent()
{
    const auto tokenOf = [](const QVector<ThemeToken>& tokens, const QString& key) {
        for (const ThemeToken& token : tokens) {
            if (token.key == key) {
                return QColor(token.value);
            }
        }
        return QColor();
    };
    using Family = Theme::ThemeFamily;
    QCOMPARE(Theme::familyName(Family::Sand), QStringLiteral("sand"));
    QCOMPARE(Theme::familyFromName(QStringLiteral("sand")), Family::Sand);
    QCOMPARE(Theme::familyFromName(QStringLiteral("Sand")), Family::Sand);
    QCOMPARE(Theme::familyFromIndex(3), Family::Sand);
    QCOMPARE(Theme::familyIndex(Family::Sand), 3);
    QVERIFY(Theme::isLightFamily(Family::Sand));
    QVERIFY(!Theme::isLightFamily(Family::Midnight));
    QCOMPARE(Theme::familyFromIndex(99), Family::Dark);
    QCOMPARE(Theme::kFamilyCount, 7);

    const QVector<ThemeToken> dark = Theme::tokens(Family::Dark, Theme::kDefaultLevel);
    const QVector<ThemeToken> sand = Theme::tokens(Family::Sand, Theme::kDefaultLevel);
    QCOMPARE(sand.size(), dark.size());
    for (int i = 0; i < dark.size(); ++i) {
        QCOMPARE(sand.at(i).key, dark.at(i).key);
        QCOMPARE(sand.at(i).color, dark.at(i).color);
    }
    QCOMPARE(tokenOf(sand, QStringLiteral("surface")), QColor(0xf1, 0xe3, 0xd3));
    QCOMPARE(tokenOf(sand, QStringLiteral("surface-menu-bar")), QColor(0xce, 0x9b, 0x78));
    QCOMPARE(tokenOf(sand, QStringLiteral("surface-header")), QColor(0xe2, 0xcf, 0xb7));
    QCOMPARE(tokenOf(sand, QStringLiteral("surface-canvas")), QColor(0xde, 0xcf, 0xbb));
    QCOMPARE(tokenOf(sand, QStringLiteral("surface-field")), QColor(0xd6, 0xc2, 0xa7));
    QCOMPARE(tokenOf(sand, QStringLiteral("surface-panel")), QColor(0xde, 0xcd, 0xb5));
    QCOMPARE(tokenOf(sand, QStringLiteral("surface-color-footer")), QColor(0xd4, 0xbb, 0x9f));
    QCOMPARE(tokenOf(sand, QStringLiteral("layer-selected")), QColor(0xe1, 0xc7, 0xae));
    QCOMPARE(tokenOf(sand, QStringLiteral("content-layer-selected")), QColor(0x3a, 0x2e, 0x22));
    QCOMPARE(tokenOf(sand, QStringLiteral("surface-options-bar")), QColor(0xf1, 0xe3, 0xd3));
    QCOMPARE(tokenOf(sand, QStringLiteral("surface-options-bar")),
             tokenOf(sand, QStringLiteral("surface")));
    QCOMPARE(tokenOf(sand, QStringLiteral("border-options-bar")), QColor(0xff, 0xa3, 0x48));
    QCOMPARE(tokenOf(sand, QStringLiteral("selection")), QColor(0xb9, 0x6a, 0x2b));

    const QString sandSheet = Theme::styleSheet(Family::Sand, Theme::kDefaultLevel);
    const QString menuRule = declaration(sandSheet, QStringLiteral("QMenuBar { "));
    QVERIFY(menuRule.contains(QStringLiteral("background: #ce9b78")));
    const QString barRule = declaration(sandSheet, QStringLiteral("QToolBar#optionsBar { "));
    QVERIFY(barRule.contains(QStringLiteral("background: #f1e3d3")));
    QVERIFY(barRule.contains(QStringLiteral("border-bottom: 1px solid #ffa348")));
    QVERIFY(declaration(sandSheet, QStringLiteral("QWidget#panelGroup_adjustmentsPanel { "))
                .contains(QStringLiteral("background: #decdb5")));
    QVERIFY(declaration(sandSheet, QStringLiteral("QWidget#colorPanelFields { "))
                .contains(QStringLiteral("background: #d4bb9f")));
    QVERIFY(declaration(sandSheet, QStringLiteral("QWidget#colorPanelFields QLineEdit, "))
                .contains(QStringLiteral("background: #d4bb9f")));

    for (int level = 0; level < Theme::kLevelCount; ++level) {
        const QVector<ThemeToken> tokens = Theme::tokens(Family::Sand, level);
        QVERIFY2(!tokens.isEmpty(), "the sand family exposes its tokens");
        const QColor surface = tokenOf(tokens, QStringLiteral("surface"));
        const QColor canvas = tokenOf(tokens, QStringLiteral("surface-canvas"));
        const QColor content = tokenOf(tokens, QStringLiteral("content-body"));
        const QColor barSurface = tokenOf(tokens, QStringLiteral("surface-options-bar"));
        const QColor barEdge = tokenOf(tokens, QStringLiteral("border-options-bar"));
        QVERIFY2(surface.red() >= surface.green() && surface.green() >= surface.blue(),
                 "sand surfaces stay neutral-to-warm beige");
        QVERIFY2(content.lightness() < surface.lightness(),
                 "sand text and icons are darker than the surface");
        QVERIFY2(canvas.lightness() < surface.lightness(),
                 "the sand workspace is a deeper beige than the panel");
        QVERIFY2(barSurface.isValid() && barEdge.isValid(),
                 "the sand options bar tokens resolve at every level");
        QVERIFY2(barEdge.red() > barEdge.green() && barEdge.green() > barEdge.blue(),
                 "the sand options bar edge stays orange at every level");
        QVERIFY2(barEdge != barSurface, "the sand options bar edge stays distinct");
        QVERIFY2(barSurface == surface, "the sand options bar matches the chrome surface");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-panel")).lightness() < surface.lightness(),
                 "the sand middle panel is darker than the chrome surface");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-color-footer"))
                     != tokenOf(tokens, QStringLiteral("surface-panel")),
                 "the sand color-panel footer stays distinct from the middle panel");
        QVERIFY2(tokenOf(tokens, QStringLiteral("layer-selected"))
                     != tokenOf(tokens, QStringLiteral("surface-field")),
                 "the sand selected layer row stays distinct from the layers panel");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-field-alternate"))
                     != tokenOf(tokens, QStringLiteral("surface-field")),
                 "the sand alternate row stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("content-disabled-menu"))
                     != tokenOf(tokens, QStringLiteral("content-disabled")),
                 "the sand disabled menu text stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("border-subtle-alt"))
                     != tokenOf(tokens, QStringLiteral("border-subtle")),
                 "the sand subtle border shade stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("border-header"))
                     != tokenOf(tokens, QStringLiteral("surface-header")),
                 "the sand header border stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("scrollbar-thumb-hover"))
                     != tokenOf(tokens, QStringLiteral("scrollbar-thumb")),
                 "the sand scrollbar hover stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-hover")) != surface,
                 "the sand hover surface stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-pressed")) != surface,
                 "the sand pressed surface stays distinct");

        const QString qss = Theme::styleSheet(Family::Sand, level);
        QVERIFY2(!qss.contains(QStringLiteral("${")), "no placeholder survives substitution");
        const QString levelBar = declaration(qss, QStringLiteral("QToolBar#optionsBar { "));
        QVERIFY2(levelBar.contains(QStringLiteral("background: ") + barSurface.name()),
                 "the sand options bar rule uses the level surface token");
        QVERIFY2(levelBar.contains(QStringLiteral("border-bottom: 1px solid ") + barEdge.name()),
                 "the sand options bar rule uses the level orange edge token");
    }

    QVERIFY(Theme::styleSheet(Family::Sand, 0) != Theme::styleSheet(Family::Sand, 3));
    QVERIFY(Theme::styleSheet(Family::Sand, 1) != Theme::styleSheet(Family::Light, 1));
    QVERIFY2(sandSheet.contains(
                 pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron-light"), true)),
             "sand uses the light-family dark chevron");
    QVERIFY2(!sandSheet.contains(
                 pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron"))),
             "sand does not use the dark-family light chevron");

    QCOMPARE(tokenOf(Theme::tokens(Family::Dark, 1), QStringLiteral("surface")),
             QColor(0x4d, 0x4d, 0x4d));
    QCOMPARE(tokenOf(Theme::tokens(Family::Dark, 1), QStringLiteral("surface-menu-bar")),
             QColor(0x4d, 0x4d, 0x4d));
    QCOMPARE(tokenOf(Theme::tokens(Family::Light, 1), QStringLiteral("surface")),
             QColor(0xe4, 0xe4, 0xe4));
    QCOMPARE(tokenOf(Theme::tokens(Family::Light, 1), QStringLiteral("surface-menu-bar")),
             QColor(0xe4, 0xe4, 0xe4));
    QCOMPARE(tokenOf(Theme::tokens(Family::Midnight, 1), QStringLiteral("surface-menu-bar")),
             QColor(0x17, 0x3a, 0x61));
    QCOMPARE(tokenOf(Theme::tokens(Family::Midnight, 1), QStringLiteral("border-options-bar")),
             QColor(0xff, 0x3d, 0x9a));
    QCOMPARE(tokenOf(Theme::tokens(Family::Light, 1), QStringLiteral("border-options-bar")),
             QColor(0xb0, 0xb0, 0xb0));
}

void DesignSystemTest::businessClassFamilyTokensAreConsistent()
{
    const auto tokenOf = [](const QVector<ThemeToken>& tokens, const QString& key) {
        for (const ThemeToken& token : tokens) {
            if (token.key == key) {
                return QColor(token.value);
            }
        }
        return QColor();
    };
    const auto isYellowGold = [](const QColor& color) {
        return color.red() > color.blue() && color.green() > color.blue()
               && qAbs(color.red() - color.green()) <= 32 && color.red() >= 90
               && color.green() >= 80;
    };
    const auto isNeutral = [](const QColor& color) {
        return qAbs(color.red() - color.green()) <= 8
               && qAbs(color.green() - color.blue()) <= 8;
    };
    using Family = Theme::ThemeFamily;
    QCOMPARE(Theme::familyName(Family::BusinessClass), QStringLiteral("business-class"));
    QCOMPARE(Theme::familyFromName(QStringLiteral("business-class")), Family::BusinessClass);
    QCOMPARE(Theme::familyFromName(QStringLiteral("Business-Class")), Family::BusinessClass);
    QCOMPARE(Theme::familyFromIndex(4), Family::BusinessClass);
    QCOMPARE(Theme::familyIndex(Family::BusinessClass), 4);
    QVERIFY(!Theme::isLightFamily(Family::BusinessClass));
    QCOMPARE(Theme::familyFromIndex(99), Family::Dark);
    QCOMPARE(Theme::kFamilyCount, 7);

    const QVector<ThemeToken> dark = Theme::tokens(Family::Dark, Theme::kDefaultLevel);
    const QVector<ThemeToken> business =
        Theme::tokens(Family::BusinessClass, Theme::kDefaultLevel);
    QCOMPARE(business.size(), dark.size());
    for (int i = 0; i < dark.size(); ++i) {
        QCOMPARE(business.at(i).key, dark.at(i).key);
        QCOMPARE(business.at(i).color, dark.at(i).color);
    }
    QCOMPARE(tokenOf(business, QStringLiteral("surface-canvas")), QColor(0x1f, 0x21, 0x25));
    QCOMPARE(tokenOf(business, QStringLiteral("surface")), QColor(0x2e, 0x30, 0x34));
    QCOMPARE(tokenOf(business, QStringLiteral("surface-menu-bar")), QColor(0x2d, 0x2f, 0x33));
    QCOMPARE(tokenOf(business, QStringLiteral("surface-header")), QColor(0x25, 0x27, 0x28));
    QCOMPARE(tokenOf(business, QStringLiteral("surface-recessed")), QColor(0x25, 0x27, 0x2b));
    QCOMPARE(tokenOf(business, QStringLiteral("surface-field")), QColor(0x28, 0x2a, 0x2e));
    QCOMPARE(tokenOf(business, QStringLiteral("surface-panel")), QColor(0x2e, 0x30, 0x34));
    QCOMPARE(tokenOf(business, QStringLiteral("surface-color-footer")), QColor(0x29, 0x2b, 0x2f));
    QCOMPARE(tokenOf(business, QStringLiteral("selection")), QColor(0x4e, 0x4f, 0x53));
    QCOMPARE(tokenOf(business, QStringLiteral("layer-selected")), QColor(0x4e, 0x4f, 0x53));
    QCOMPARE(tokenOf(business, QStringLiteral("content-layer-selected")),
             QColor(0xf5, 0xf5, 0xf5));
    QCOMPARE(tokenOf(business, QStringLiteral("surface-options-bar")), QColor(0x2e, 0x30, 0x34));
    QCOMPARE(tokenOf(business, QStringLiteral("border")), QColor(0xbd, 0xac, 0x50));
    QCOMPARE(tokenOf(business, QStringLiteral("border-header")), QColor(0xbd, 0xac, 0x50));
    QCOMPARE(tokenOf(business, QStringLiteral("border-subtle")), QColor(0x7a, 0x72, 0x42));
    QCOMPARE(tokenOf(business, QStringLiteral("border-column")), QColor(0x3f, 0x42, 0x47));
    QCOMPARE(tokenOf(business, QStringLiteral("border-tab")), QColor(0x3f, 0x42, 0x47));
    QCOMPARE(tokenOf(business, QStringLiteral("border-disabled")), QColor(0x4a, 0x4d, 0x52));
    QCOMPARE(tokenOf(business, QStringLiteral("border-options-bar")), QColor(0xbd, 0xac, 0x50));
    QCOMPARE(tokenOf(business, QStringLiteral("icon")), QColor(0xf0, 0xf0, 0xf0));
    QCOMPARE(tokenOf(business, QStringLiteral("accent")), QColor(0xc9, 0xb4, 0x58));
    for (const char* key : {"border", "border-header", "border-subtle", "border-options-bar"}) {
        QVERIFY2(isYellowGold(tokenOf(business, QLatin1String(key))), key);
    }
    for (const char* key : {"border-column", "border-tab", "border-disabled"}) {
        QVERIFY2(isNeutral(tokenOf(business, QLatin1String(key))), key);
        QVERIFY2(!isYellowGold(tokenOf(business, QLatin1String(key))), key);
    }
    const QColor businessSurface = tokenOf(business, QStringLiteral("surface"));
    QVERIFY2(isNeutral(businessSurface), "the business-class chrome is neutral charcoal");

    const QString sheet = Theme::styleSheet(Family::BusinessClass, Theme::kDefaultLevel);
    const QString menuRule = declaration(sheet, QStringLiteral("QMenuBar { "));
    QVERIFY(menuRule.contains(QStringLiteral("background: #2d2f33")));
    QVERIFY(menuRule.contains(QStringLiteral("border-top: 1px solid #bdac50")));
    const QString statusRule = declaration(sheet, QStringLiteral("QStatusBar { "));
    QVERIFY(statusRule.contains(QStringLiteral("background: #2e3034")));
    QVERIFY(statusRule.contains(QStringLiteral("border-top: 1px solid #7a7242")));
    const QString barRule = declaration(sheet, QStringLiteral("QToolBar#optionsBar { "));
    QVERIFY(barRule.contains(QStringLiteral("background: #2e3034")));
    QVERIFY(barRule.contains(QStringLiteral("border-bottom: 1px solid #bdac50")));
    QVERIFY(declaration(sheet, QStringLiteral("QWidget#panelColumnContainer { "))
                .contains(QStringLiteral("border-left: 1px solid #3f4247")));
    QVERIFY(declaration(sheet, QStringLiteral("QWidget#toolsColumn { "))
                .contains(QStringLiteral("border-right: 1px solid #3f4247")));
    QVERIFY(declaration(sheet, QStringLiteral("QWidget#workspaceFrameLine { "))
                .contains(QStringLiteral("background: #bdac50")));
    QVERIFY(declaration(sheet, QStringLiteral("QTabBar#panelTabBar::tab { "))
                .contains(QStringLiteral("border: 1px solid #3f4247")));
    QVERIFY(declaration(sheet, QStringLiteral("QLineEdit:disabled, "))
                .contains(QStringLiteral("border-color: #4a4d52")));

    for (int level = 0; level < Theme::kLevelCount; ++level) {
        const QVector<ThemeToken> tokens = Theme::tokens(Family::BusinessClass, level);
        QVERIFY2(!tokens.isEmpty(), "the business-class family exposes its tokens");
        const QColor surface = tokenOf(tokens, QStringLiteral("surface"));
        const QColor canvas = tokenOf(tokens, QStringLiteral("surface-canvas"));
        const QColor content = tokenOf(tokens, QStringLiteral("content-body"));
        const QColor barSurface = tokenOf(tokens, QStringLiteral("surface-options-bar"));
        const QColor barEdge = tokenOf(tokens, QStringLiteral("border-options-bar"));
        const QColor border = tokenOf(tokens, QStringLiteral("border"));
        const QColor headerBorder = tokenOf(tokens, QStringLiteral("border-header"));
        const QColor subtleBorder = tokenOf(tokens, QStringLiteral("border-subtle"));
        const QColor columnBorder = tokenOf(tokens, QStringLiteral("border-column"));
        const QColor tabBorder = tokenOf(tokens, QStringLiteral("border-tab"));
        const QColor disabledBorder = tokenOf(tokens, QStringLiteral("border-disabled"));
        QVERIFY2(isNeutral(surface), "business-class surfaces stay neutral charcoal");
        QVERIFY2(content.lightness() > surface.lightness(),
                 "business-class text and icons are lighter than the surface");
        QVERIFY2(canvas.lightness() < surface.lightness(),
                 "the business-class workspace is darker than the panel");
        QVERIFY2(isYellowGold(border), "the primary border stays yellow/gold");
        QVERIFY2(isYellowGold(headerBorder), "the header border stays yellow/gold");
        QVERIFY2(isYellowGold(subtleBorder), "the subtle border stays yellow/gold");
        QVERIFY2(isYellowGold(barEdge), "the options-bar edge stays yellow/gold");
        QVERIFY2(isNeutral(columnBorder) && !isYellowGold(columnBorder),
                 "the column border stays neutral at every level");
        QVERIFY2(isNeutral(tabBorder) && !isYellowGold(tabBorder),
                 "the panel-tab border stays neutral at every level");
        QVERIFY2(isNeutral(disabledBorder) && !isYellowGold(disabledBorder),
                 "the disabled-control border stays neutral at every level");
        QVERIFY2(border != surface && headerBorder != surface && subtleBorder != surface
                     && columnBorder != surface && tabBorder != surface
                     && disabledBorder != surface && barEdge != surface,
                 "every business-class border stays distinct from the panel surface");
        QVERIFY2(barSurface != barEdge, "the business-class options-bar edge stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-field-alternate"))
                     != tokenOf(tokens, QStringLiteral("surface-field")),
                 "the business-class alternate row stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("content-disabled-menu"))
                     != tokenOf(tokens, QStringLiteral("content-disabled")),
                 "the business-class disabled menu text stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("border-subtle-alt")) != subtleBorder,
                 "the business-class subtle border shade stays distinct");
        QVERIFY2(headerBorder != tokenOf(tokens, QStringLiteral("surface-header")),
                 "the business-class header border stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("scrollbar-thumb-hover"))
                     != tokenOf(tokens, QStringLiteral("scrollbar-thumb")),
                 "the business-class scrollbar hover stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-hover")) != surface,
                 "the business-class hover surface stays distinct");
        QVERIFY2(tokenOf(tokens, QStringLiteral("surface-pressed")) != surface,
                 "the business-class pressed surface stays distinct");

        const QString qss = Theme::styleSheet(Family::BusinessClass, level);
        QVERIFY2(!qss.contains(QStringLiteral("${")), "no placeholder survives substitution");
        const QString levelMenu = declaration(qss, QStringLiteral("QMenuBar { "));
        QVERIFY2(levelMenu.contains(QStringLiteral("border-top: 1px solid ") + headerBorder.name()),
                 "the business-class menu rule uses the level header border");
        const QString levelStatus = declaration(qss, QStringLiteral("QStatusBar { "));
        QVERIFY2(levelStatus.contains(QStringLiteral("border-top: 1px solid ") + subtleBorder.name()),
                 "the business-class status rule uses the level subtle border");
        const QString levelBar = declaration(qss, QStringLiteral("QToolBar#optionsBar { "));
        QVERIFY2(levelBar.contains(QStringLiteral("background: ") + barSurface.name()),
                 "the business-class options bar rule uses the level surface token");
        QVERIFY2(levelBar.contains(QStringLiteral("border-bottom: 1px solid ") + barEdge.name()),
                 "the business-class options bar rule uses the level edge token");
        QVERIFY2(declaration(qss, QStringLiteral("QWidget#panelColumnContainer { "))
                     .contains(QStringLiteral("border-left: 1px solid ") + columnBorder.name()),
                 "the business-class panel column uses the level neutral column border");
        QVERIFY2(declaration(qss, QStringLiteral("QWidget#toolsColumn { "))
                     .contains(QStringLiteral("border-right: 1px solid ") + columnBorder.name()),
                 "the business-class tools column uses the level neutral column border");
        QVERIFY2(declaration(qss, QStringLiteral("QWidget#workspaceFrameLine { "))
                     .contains(QStringLiteral("background: ") + border.name()),
                 "the business-class workspace frame uses the level border");
        QVERIFY2(declaration(qss, QStringLiteral("QTabBar#panelTabBar::tab { "))
                     .contains(QStringLiteral("border: 1px solid ") + tabBorder.name()),
                 "the business-class panel tabs use the level neutral tab border");
        QVERIFY2(declaration(qss, QStringLiteral("QLineEdit:disabled, "))
                     .contains(QStringLiteral("border-color: ") + disabledBorder.name()),
                 "the business-class disabled inputs use the level neutral border");
        for (const ThemeToken& token : tokens) {
            if (!token.color || isPaintOnlyToken(token.key)) {
                continue;
            }
            QVERIFY2(qss.contains(token.value),
                     qPrintable(QStringLiteral("%1 (%2) is not used").arg(token.key, token.value)));
        }
    }

    QVERIFY(Theme::styleSheet(Family::BusinessClass, 0)
            != Theme::styleSheet(Family::BusinessClass, 3));
    QVERIFY(Theme::styleSheet(Family::BusinessClass, 1) != Theme::styleSheet(Family::Dark, 1));
    QVERIFY2(sheet.contains(pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron"))),
             "business class uses the dark-family light chevron");
    QVERIFY2(!sheet.contains(
                 pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron-light"), true)),
             "business class does not use the light-family dark chevron");

    QCOMPARE(tokenOf(Theme::tokens(Family::Dark, 1), QStringLiteral("surface")),
             QColor(0x4d, 0x4d, 0x4d));
    QCOMPARE(tokenOf(Theme::tokens(Family::Dark, 1), QStringLiteral("border")),
             QColor(0x2e, 0x2e, 0x2e));
    QCOMPARE(tokenOf(Theme::tokens(Family::Dark, 1), QStringLiteral("border-subtle")),
             QColor(0x40, 0x40, 0x40));
    QCOMPARE(tokenOf(Theme::tokens(Family::Dark, 1), QStringLiteral("border-header")),
             QColor(0x30, 0x30, 0x30));
    QCOMPARE(tokenOf(Theme::tokens(Family::Dark, 1), QStringLiteral("border-column")),
             QColor(0x40, 0x40, 0x40));
    QCOMPARE(tokenOf(Theme::tokens(Family::Dark, 1), QStringLiteral("border-tab")),
             QColor(0x2e, 0x2e, 0x2e));
    QCOMPARE(tokenOf(Theme::tokens(Family::Dark, 1), QStringLiteral("border-disabled")),
             QColor(0x2e, 0x2e, 0x2e));
    QCOMPARE(tokenOf(Theme::tokens(Family::Light, 1), QStringLiteral("surface")),
             QColor(0xe4, 0xe4, 0xe4));
    QCOMPARE(tokenOf(Theme::tokens(Family::Light, 1), QStringLiteral("border-options-bar")),
             QColor(0xb0, 0xb0, 0xb0));
    QCOMPARE(tokenOf(Theme::tokens(Family::Midnight, 1), QStringLiteral("surface-menu-bar")),
             QColor(0x17, 0x3a, 0x61));
    QCOMPARE(tokenOf(Theme::tokens(Family::Midnight, 1), QStringLiteral("border-options-bar")),
             QColor(0xff, 0x3d, 0x9a));
    QCOMPARE(tokenOf(Theme::tokens(Family::Sand, 1), QStringLiteral("surface-menu-bar")),
             QColor(0xce, 0x9b, 0x78));
    QCOMPARE(tokenOf(Theme::tokens(Family::Sand, 1), QStringLiteral("border-options-bar")),
             QColor(0xff, 0xa3, 0x48));
}

void DesignSystemTest::flamingoFamilyTokensAreConsistent()
{
    const auto tokenOf = [](const QVector<ThemeToken>& tokens, const QString& key) {
        for (const ThemeToken& token : tokens) {
            if (token.key == key) {
                return QColor(token.value);
            }
        }
        return QColor();
    };
    const auto metricOf = [](const QVector<ThemeToken>& tokens, const QString& key) {
        for (const ThemeToken& token : tokens) {
            if (token.key == key) {
                return token.value;
            }
        }
        return QString();
    };
    const auto isLavender = [](const QColor& color) {
        return color.blue() > color.green() && color.red() > color.green()
               && qAbs(color.blue() - color.red()) <= 48;
    };
    using Family = Theme::ThemeFamily;
    QCOMPARE(Theme::familyName(Family::Flamingo), QStringLiteral("flamingo"));
    QCOMPARE(Theme::familyFromName(QStringLiteral("flamingo")), Family::Flamingo);
    QCOMPARE(Theme::familyFromName(QStringLiteral("Flamingo")), Family::Flamingo);
    QCOMPARE(Theme::familyFromIndex(5), Family::Flamingo);
    QCOMPARE(Theme::familyIndex(Family::Flamingo), 5);
    QVERIFY(Theme::isLightFamily(Family::Flamingo));
    QCOMPARE(Theme::kFamilyCount, 7);

    const QVector<ThemeToken> dark = Theme::tokens(Family::Dark, Theme::kDefaultLevel);
    const QVector<ThemeToken> flamingo = Theme::tokens(Family::Flamingo, Theme::kDefaultLevel);
    QCOMPARE(flamingo.size(), dark.size());
    for (int i = 0; i < dark.size(); ++i) {
        QCOMPARE(flamingo.at(i).key, dark.at(i).key);
        QCOMPARE(flamingo.at(i).color, dark.at(i).color);
    }
    QCOMPARE(tokenOf(flamingo, QStringLiteral("surface")), QColor(0xe4, 0xe4, 0xe4));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("surface-canvas")), QColor(0xd9, 0xd9, 0xd9));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("surface-header")), QColor(0xdc, 0xd9, 0xe1));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("surface-panel")), QColor(0xdc, 0xd9, 0xe1));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("surface-menu-bar")), QColor(0xd9, 0xd2, 0xe1));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("surface-color-footer")), QColor(0xd8, 0xce, 0xdf));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("layer-selected")), QColor(0xd8, 0xce, 0xdf));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("content-layer-selected")),
             QColor(0x2b, 0x2b, 0x2b));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("selection")), QColor(0x8e, 0x5f, 0xae));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("accent")), QColor(0xd9, 0x6a, 0xa0));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("content-link")), QColor(0x7d, 0x4f, 0x9c));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("border")), QColor(0xc3, 0xb2, 0xd6));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("border-header")), QColor(0xc3, 0xb2, 0xd6));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("border-subtle")), QColor(0xd4, 0xc7, 0xdf));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("border-column")), QColor(0xcb, 0xc0, 0xd8));
    QCOMPARE(tokenOf(flamingo, QStringLiteral("border-options-bar")), QColor(0xc3, 0xb2, 0xd6));
    QCOMPARE(metricOf(flamingo, QStringLiteral("border-width-tab")), QStringLiteral("0"));
    QCOMPARE(metricOf(flamingo, QStringLiteral("border-width-input")), QStringLiteral("0"));
    QCOMPARE(metricOf(dark, QStringLiteral("border-width-tab")), QStringLiteral("1"));
    QCOMPARE(metricOf(dark, QStringLiteral("border-width-input")), QStringLiteral("1"));

    const QColor surface = tokenOf(flamingo, QStringLiteral("surface"));
    const QColor content = tokenOf(flamingo, QStringLiteral("content-body"));
    const QColor selection = tokenOf(flamingo, QStringLiteral("selection"));
    const QColor accent = tokenOf(flamingo, QStringLiteral("accent"));
    QVERIFY2(surface.lightness() > content.lightness(), "flamingo text is darker than its surface");
    QVERIFY2(selection.blue() > selection.red() && selection.red() > selection.green(),
             "flamingo selection is purple");
    QVERIFY2(accent.red() > accent.blue() && accent.blue() > accent.green(),
             "flamingo accent is pink");

    const QString sheet = Theme::styleSheet(Family::Flamingo, Theme::kDefaultLevel);
    QVERIFY(declaration(sheet, QStringLiteral("QTabBar::tab { "))
                .contains(QStringLiteral("border: 0px solid #cbc0d8")));
    QVERIFY(declaration(sheet, QStringLiteral("QTabBar#panelTabBar::tab { "))
                .contains(QStringLiteral("border: 0px solid #cbc0d8")));
    QVERIFY(declaration(sheet, QStringLiteral("QTabBar#acrTabBar::tab { "))
                .contains(QStringLiteral("border: 0px solid transparent")));
    const QString inputs = declaration(
        sheet, QStringLiteral("QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit, QTextEdit { "));
    QVERIFY(inputs.contains(QStringLiteral("border: 0px solid #bcaacf")));
    QVERIFY(declaration(sheet, QStringLiteral("QToolButton#workspaceSwitcher { "))
                .contains(QStringLiteral("border: 0px solid #bcaacf")));
    QVERIFY(declaration(sheet, QStringLiteral("QWidget#layersFilterBar QComboBox, "))
                .contains(QStringLiteral("border: 0px solid #bcaacf")));
    QVERIFY(declaration(sheet, QStringLiteral("QLineEdit QToolButton { "))
                .contains(QStringLiteral("border-left: 0px solid #c3b2d6")));
    QVERIFY(declaration(sheet, QStringLiteral("QMenuBar { "))
                .contains(QStringLiteral("border-top: 1px solid #c3b2d6")));
    QVERIFY(declaration(sheet, QStringLiteral("QStatusBar { "))
                .contains(QStringLiteral("border-top: 1px solid #d4c7df")));
    QVERIFY(declaration(sheet, QStringLiteral("QToolBar#optionsBar { "))
                .contains(QStringLiteral("border-bottom: 1px solid #c3b2d6")));
    QVERIFY(declaration(sheet, QStringLiteral("QWidget#workspaceFrameLine { "))
                .contains(QStringLiteral("background: #c3b2d6")));
    QVERIFY(declaration(sheet, QStringLiteral("QWidget#panelColumnContainer { "))
                .contains(QStringLiteral("border-left: 1px solid #cbc0d8")));
    QVERIFY(declaration(sheet, QStringLiteral("QWidget#toolsColumn { "))
                .contains(QStringLiteral("border-right: 1px solid #cbc0d8")));
    QVERIFY(declaration(sheet, QStringLiteral("QTabWidget#panelGroupTabs { "))
                .contains(QStringLiteral("border: 1px solid #c3b2d6")));

    for (int level = 0; level < Theme::kLevelCount; ++level) {
        const QVector<ThemeToken> tokens = Theme::tokens(Family::Flamingo, level);
        QVERIFY2(!tokens.isEmpty(), "the flamingo family exposes its tokens");
        const QColor levelSurface = tokenOf(tokens, QStringLiteral("surface"));
        const QColor canvas = tokenOf(tokens, QStringLiteral("surface-canvas"));
        const QColor body = tokenOf(tokens, QStringLiteral("content-body"));
        QVERIFY2(levelSurface.lightness() > body.lightness(),
                 "flamingo surfaces stay lighter than text");
        QVERIFY2(canvas.lightness() <= levelSurface.lightness(),
                 "the flamingo workspace stays light gray below the chrome");
        QVERIFY2(metricOf(tokens, QStringLiteral("border-width-tab")) == QStringLiteral("0"),
                 "flamingo tabs stay borderless at every level");
        QVERIFY2(metricOf(tokens, QStringLiteral("border-width-input")) == QStringLiteral("0"),
                 "flamingo fields stay borderless at every level");
        for (const char* key : {"border", "border-header", "border-subtle", "border-column",
                                "border-options-bar"}) {
            const QColor border = tokenOf(tokens, QLatin1String(key));
            QVERIFY2(isLavender(border), key);
            QVERIFY2(border != levelSurface, key);
        }
        QVERIFY(tokenOf(tokens, QStringLiteral("surface-field-alternate"))
                != tokenOf(tokens, QStringLiteral("surface-field")));
        QVERIFY(tokenOf(tokens, QStringLiteral("content-disabled-menu"))
                != tokenOf(tokens, QStringLiteral("content-disabled")));
        QVERIFY(tokenOf(tokens, QStringLiteral("border-subtle-alt"))
                != tokenOf(tokens, QStringLiteral("border-subtle")));
        QVERIFY(tokenOf(tokens, QStringLiteral("scrollbar-thumb-hover"))
                != tokenOf(tokens, QStringLiteral("scrollbar-thumb")));

        const QString qss = Theme::styleSheet(Family::Flamingo, level);
        QVERIFY2(!qss.contains(QStringLiteral("${")), "no placeholder survives substitution");
        QVERIFY(declaration(qss, QStringLiteral("QTabBar#panelTabBar::tab { "))
                    .contains(QStringLiteral("border: 0px solid ")));
        QVERIFY(declaration(qss, QStringLiteral(
            "QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit, QTextEdit { "))
                    .contains(QStringLiteral("border: 0px solid ")));
        QVERIFY(declaration(qss, QStringLiteral("QMenuBar { "))
                    .contains(QStringLiteral("border-top: 1px solid ")
                              + tokenOf(tokens, QStringLiteral("border-header")).name()));
        QVERIFY(declaration(qss, QStringLiteral("QStatusBar { "))
                    .contains(QStringLiteral("border-top: 1px solid ")
                              + tokenOf(tokens, QStringLiteral("border-subtle")).name()));
        QVERIFY(declaration(qss, QStringLiteral("QToolBar#optionsBar { "))
                    .contains(QStringLiteral("border-bottom: 1px solid ")
                              + tokenOf(tokens, QStringLiteral("border-options-bar")).name()));
        QVERIFY(declaration(qss, QStringLiteral("QWidget#panelColumnContainer { "))
                    .contains(QStringLiteral("border-left: 1px solid ")
                              + tokenOf(tokens, QStringLiteral("border-column")).name()));
        for (const ThemeToken& token : tokens) {
            if (!token.color || isPaintOnlyToken(token.key)) {
                continue;
            }
            QVERIFY2(qss.contains(token.value),
                     qPrintable(QStringLiteral("%1 (%2) is not used").arg(token.key, token.value)));
        }
    }

    QVERIFY(Theme::styleSheet(Family::Flamingo, 0) != Theme::styleSheet(Family::Flamingo, 3));
    QVERIFY(Theme::styleSheet(Family::Flamingo, 1) != Theme::styleSheet(Family::Light, 1));
    QVERIFY2(sheet.contains(
                 pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron-light"), true)),
             "flamingo uses the light-family dark chevron");
    QVERIFY2(!sheet.contains(
                 pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron"))),
             "flamingo does not use the dark-family light chevron");
}

void DesignSystemTest::contrastShadeFollowsFamily()
{
    const QColor base(128, 128, 128);
    Theme::apply(Theme::ThemeFamily::Dark, Theme::kDefaultLevel);
    QCOMPARE(Theme::contrastShade(base, 2), Theme::shade(base, 2));
    QVERIFY2(Theme::contrastShade(base, 2).lightness() > base.lightness(),
             "the dark family steps lighter");

    Theme::apply(Theme::ThemeFamily::Light, Theme::kDefaultLevel);
    QCOMPARE(Theme::contrastShade(base, 2), Theme::shade(base, -2));
    QVERIFY2(Theme::contrastShade(base, 2).lightness() < base.lightness(),
             "the light family steps darker");
    Theme::apply(Theme::kDefaultFamily, Theme::kDefaultLevel);
}

// The popup slider's arrow is an inset child of the value box (not a sibling
// outside its frame), carries the mapped chevron, and darkens while open.
void DesignSystemTest::numericFieldArrowIsInset()
{
    pictura::NumericFieldConfig config;
    config.minimum = 0.0;
    config.maximum = 100.0;
    config.suffix = QStringLiteral("%");
    config.popup = true;
    config.namePrefix = QStringLiteral("arrowTest");
    pictura::NumericField field(QStringLiteral("Opacity:"), config);
    field.setValue(50);
    field.show();
    QVERIFY(QTest::qWaitForWindowExposed(&field));

    auto* edit = field.findChild<QLineEdit*>(QStringLiteral("arrowTestEdit"));
    auto* arrow = field.findChild<QToolButton*>(QStringLiteral("arrowTestArrow"));
    QVERIFY(edit != nullptr);
    QVERIFY(arrow != nullptr);
    QCOMPARE(arrow->parentWidget(), static_cast<QWidget*>(edit));
    QVERIFY2(edit->rect().contains(arrow->geometry()), "the arrow sits inside the input");
    QVERIFY2(edit->textMargins().right() >= arrow->width(),
             "the value keeps clear of the arrow");
    QCOMPARE(arrow->arrowType(), Qt::NoArrow);
    QVERIFY2(!arrow->icon().isNull(), "the arrow carries the chevron icon");

    QVERIFY(!arrow->isChecked());
    arrow->click();
    QCoreApplication::processEvents();
    QVERIFY2(arrow->isChecked(), "the arrow is active while the slider popup is open");
    auto* popup = field.findChild<QWidget*>(QStringLiteral("arrowTestPopup"));
    QVERIFY(popup != nullptr);
    popup->hide();
    QCoreApplication::processEvents();
    QVERIFY2(!arrow->isChecked(), "the arrow rests when the slider closes");

    field.hide();
}

// The input family renders at one height: the spin box's button floor is carried
// to the line edit and the select. The size hint follows the platform font
// metrics, which can differ by a pixel between Qt builds, so assert that no
// member is visibly thinner rather than a pixel-exact match.
void DesignSystemTest::inputsShareOneHeight()
{
    QLineEdit edit;
    QComboBox combo;
    combo.addItem(QStringLiteral("A"));
    QDoubleSpinBox spin;
    for (QWidget* widget : {static_cast<QWidget*>(&edit), static_cast<QWidget*>(&combo),
                            static_cast<QWidget*>(&spin)}) {
        widget->ensurePolished();
    }
    const int lineEdit = edit.sizeHint().height();
    const int comboBox = combo.sizeHint().height();
    const int spinBox = spin.sizeHint().height();
    const int tallest = qMax(lineEdit, qMax(comboBox, spinBox));
    const int shortest = qMin(lineEdit, qMin(comboBox, spinBox));
    QVERIFY2(tallest - shortest <= 1,
             qPrintable(QStringLiteral("input heights %1/%2/%3")
                            .arg(lineEdit)
                            .arg(comboBox)
                            .arg(spinBox)));
}

void DesignSystemTest::inputFamilySharesSurfaceAndFont()
{
    const int level = Theme::kDefaultLevel;
    const QString sheet = Theme::styleSheet(Theme::ThemeFamily::Dark, level);
    const QString selector = QStringLiteral(
        "QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit, QTextEdit { ");
    const QString shared = declaration(sheet, selector);
    QVERIFY(shared.contains(tokenColor(level, QStringLiteral("surface-input")).name()));
    QVERIFY(shared.contains(tokenColor(level, QStringLiteral("border-input")).name()));
    QVERIFY(sheet.contains(QStringLiteral("QLineEdit:hover, QSpinBox:hover")));
    QVERIFY(sheet.contains(QStringLiteral("QLineEdit:focus, QSpinBox:focus")));
    QVERIFY(sheet.contains(QStringLiteral("QLineEdit:disabled, QSpinBox:disabled")));
    const QString inner = declaration(sheet, QStringLiteral("QComboBox QLineEdit { "));
    QVERIFY(inner.contains(QStringLiteral("border: 0")));

    const int fontPixels = QApplication::font().pixelSize();
    const QString inputFont = QStringLiteral("font-size: %1px")
                                  .arg((fontPixels > 0 ? fontPixels : 12) - 1);
    QVERIFY(shared.contains(inputFont));
    QVERIFY(inner.contains(inputFont));
    QVERIFY(declaration(sheet, QStringLiteral("QToolButton#workspaceSwitcher { "))
                .contains(inputFont));
}

void DesignSystemTest::inputChevronsFollowTheme()
{
    const QString dark = pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron"));
    const QString light = pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron-light"), true);
    const QString disabled = pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron-disabled"));
    const QString lightDisabled = pictura::visual_assets::iconPath(QStringLiteral("ui.select-chevron-disabled"), true);
    for (const auto& [family, resource] : {std::pair{Theme::ThemeFamily::Dark, dark},
                                           std::pair{Theme::ThemeFamily::Light, light}}) {
        const QString sheet = Theme::styleSheet(family, Theme::kDefaultLevel);
        for (const QString& selector : {QStringLiteral("QComboBox::down-arrow { "),
                                        QStringLiteral("QToolButton#workspaceSwitcher::menu-indicator { ")}) {
            QVERIFY(declaration(sheet, selector).contains(resource));
        }
        QVERIFY(declaration(sheet, QStringLiteral("QComboBox::down-arrow:disabled { "))
                    .contains(Theme::isLightFamily(family) ? lightDisabled : disabled));
        const QString cell = declaration(sheet, QStringLiteral("QComboBox::drop-down { "));
        QVERIFY(cell.contains(QStringLiteral("background: transparent")));
        QVERIFY(cell.contains(QStringLiteral("width: 18px")));
    }

    QImage mask;
    QImage toolbarMask;
    for (const auto& [resource, color] : {
             std::pair{dark, QColor(QStringLiteral("#e0e0e0"))},
             std::pair{light, QColor(QStringLiteral("#2b2b2b"))},
             std::pair{disabled, QColor(QStringLiteral("#808080"))},
             std::pair{lightDisabled, QColor(QStringLiteral("#575961"))},
         }) {
        QSvgRenderer renderer(resource);
        QVERIFY(renderer.isValid());
        QPixmap pixmap(48, 48);
        pixmap.fill(Qt::transparent);
        QPainter painter(&pixmap);
        renderer.render(&painter);
        painter.end();
        const QImage image = pixmap.toImage();
        bool hasTint = false;
        for (int y = 0; y < image.height(); ++y) {
            for (int x = 0; x < image.width(); ++x) {
                hasTint |= image.pixelColor(x, y) == color;
            }
        }
        QVERIFY2(hasTint, qPrintable(resource));
        const QImage alpha = image.convertToFormat(QImage::Format_Alpha8);
        if (mask.isNull()) {
            mask = alpha;
            // Toolbar icons apply a uniform tint at 80% opacity.
            QPainter tint(&pixmap);
            tint.setCompositionMode(QPainter::CompositionMode_SourceIn);
            tint.setOpacity(0.8);
            tint.fillRect(pixmap.rect(), Qt::white);
            tint.end();
            toolbarMask = pixmap.toImage().convertToFormat(QImage::Format_Alpha8);
        } else {
            QCOMPARE(alpha, mask);
        }
    }
    const QImage up = pictura::icon(QStringLiteral("chevron.up")).pixmap(24, 24).toImage();
    const QImage down = pictura::icon(QStringLiteral("chevron.down")).pixmap(24, 24).toImage();
    QVERIFY(!up.isNull() && !down.isNull() && up != down);
    const QIcon toolbarDown = pictura::icon(QStringLiteral("chevron.down"), QColor(Qt::white));
    QCOMPARE(toolbarDown.pixmap(48, 48).toImage().convertToFormat(QImage::Format_Alpha8),
             toolbarMask);
}

#include "qt_test_support.h"

PICTURA_QT_TEST_MAIN(DesignSystemTest)
#include "tst_design_system.moc"
