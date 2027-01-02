// The Pictura Raw dialog's look and numeric controls (#1988, #1987): tab and
// panel colours, the settings column, value fields, sliders and track colours.

#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtCore/QScopeGuard>
#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtGui/QImage>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QFrame>
#include <QtWidgets/QLabel>
#include <QtWidgets/QLayout>
#include <QtWidgets/QLineEdit>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QScrollArea>
#include <QtWidgets/QStackedWidget>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QToolButton>

#include "acr/acr_controls.h"
#include "acr/acr_histogram.h"
#include "acr/acr_panels.h"
#include "acr/acr_library_panels.h"
#include "acr/acr_preview_pane.h"
#include "acr/acr_settings.h"
#include "acr/acr_toolbar.h"
#include "api/view_bridge.h"
#include "color_contrast.h"
#include "frame.h"
#include "panels/histogram_view.h"
#include "pictura_raw_dialog.h"
#include "theme.h"

#include "qt_test_support.h"

using namespace pictura;

namespace {

void dragOn(QWidget* widget, const QPoint& from, const QPoint& to)
{
    QMouseEvent press(QEvent::MouseButtonPress, QPointF(from), QPointF(widget->mapToGlobal(from)),
                      Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(widget, &press);
    QMouseEvent move(QEvent::MouseMove, QPointF(to), QPointF(widget->mapToGlobal(to)),
                     Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(widget, &move);
    QMouseEvent release(QEvent::MouseButtonRelease, QPointF(to),
                        QPointF(widget->mapToGlobal(to)), Qt::LeftButton, Qt::NoButton,
                        Qt::NoModifier);
    QApplication::sendEvent(widget, &release);
}

// The middle row of a slider's track, with the pointer parked at one end. The
// first pixel is the track's left edge.
QList<QColor> trackRow(AcrSlider* slider, bool pointerAtEnd)
{
    slider->setValue(pointerAtEnd ? slider->maximum() : slider->minimum());
    const QImage image = slider->grab().toImage();
    QList<QColor> row;
    for (int x = 6; x < image.width() - 6; ++x) {
        row.append(image.pixelColor(x, 27));
    }
    return row;
}

QColor trackStart(AcrSlider* slider)
{
    return trackRow(slider, true).at(3);
}

QColor trackEnd(AcrSlider* slider)
{
    const QList<QColor> row = trackRow(slider, false);
    return row.at(row.size() - 4);
}

int channelDistance(const QColor& a, const QColor& b)
{
    return qMax(qAbs(a.red() - b.red()),
                qMax(qAbs(a.green() - b.green()), qAbs(a.blue() - b.blue())));
}

AcrSlider* sliderFor(const QWidget& panel, const QByteArray& key)
{
    return panel.findChild<AcrSlider*>(QString::fromLatin1(key));
}

void showPanel(QWidget& panel)
{
    panel.resize(320, 700);
    panel.show();
    QCoreApplication::processEvents();
}

} // namespace

class AcrControlsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void selectedTabStandsOutInEveryTheme();
    void histogramStandsOutInEveryTheme();
    void settingsPanelUsesWorkspaceColours();
    void autoAndDefaultAreCentred();
    void settingsColumnWidth();
    void clickSelectsNumericValue();
    void signedFieldsShowPlus();
    void sliderTrackAndPointerGeometry();
    void sliderDragActivatesField();
    void columnGrowsForWidePanels();
    void nameScrubActivatesField();
    void tabIconsFollowUiScale();
    void basicTrackColours();
    void contrastTracksEndInDashes();
    void saturationTracksEndInSpectrum();
    void basicTracksIgnoreValue();
    void editHueRanges();
    void sliderFeedback();
    void rawPanelIcons();
    void panelDefaultsAndReset();
    void presetFiles();
    void fitAndCompare();

private:
    QString makeRasterLayer();

    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void AcrControlsTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    window_->show();
    QCoreApplication::processEvents();
}

void AcrControlsTest::cleanup()
{
    if (window_) {
        while (window_->activeDocumentIndex() >= 0) {
            window_->closeDocument(window_->activeDocumentIndex(), false);
        }
    }
}

QString AcrControlsTest::makeRasterLayer()
{
    if (!window_->newDocument(QStringLiteral("AcrDialog"), 16, 16, QStringLiteral("rgb"), 8,
                              QStringLiteral("white"))) {
        return {};
    }
    PictureView* view = window_->activeView();
    if (!view) {
        return {};
    }
    const QString path = view->add_solid_fill(0xff808080u);
    view->rasterize_fill_content(path);
    return path;
}

void AcrControlsTest::selectedTabStandsOutInEveryTheme()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    const int original = window_->themeFamily();
    const auto restore = qScopeGuard([&] { window_->setThemeFamily(original); });
    for (int family = 0; family < Theme::kFamilyCount; ++family) {
        window_->setThemeFamily(family);
        PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
        dialog.show();
        QCoreApplication::processEvents();
        QTabBar* tabs = dialog.tabBarForTest();
        const QImage strip = tabs->grab().toImage();
        const QRect selected = tabs->tabRect(0);
        const QRect inactive = tabs->tabRect(3);
        const QColor on = strip.pixelColor(selected.left() + 2, selected.center().y());
        const QColor off = strip.pixelColor(inactive.left() + 2, inactive.center().y());
        QCOMPARE(on, Theme::tokenColor(QStringLiteral("surface-tab-active")));
        const QString name = Theme::familyName(Theme::familyFromIndex(family));
        QVERIFY2(on != off, qPrintable(name));

        auto* basic = dialog.findChild<AcrBasicPanel*>();
        QVERIFY(basic);
        const QColor background = Theme::tokenColor(QStringLiteral("surface-recessed"));
        const auto sliders = basic->findChildren<AcrSlider*>();
        QCOMPARE(sliders.size(), 14);
        for (AcrSlider* slider : sliders) {
            const QString track = name + QLatin1Char(' ') + slider->objectName();
            QVERIFY2(channelDistance(trackStart(slider), background) >= 16, qPrintable(track));
            QVERIFY2(channelDistance(trackEnd(slider), background) >= 16, qPrintable(track));
        }
    }
}

void AcrControlsTest::histogramStandsOutInEveryTheme()
{
    const int original = window_->themeFamily();
    const auto restore = qScopeGuard([&] { window_->setThemeFamily(original); });
    QVector<quint32> bins(1024,0);
    for (int family = 0; family < Theme::kFamilyCount; ++family) {
        window_->setThemeFamily(family);
        const QString name = Theme::familyName(Theme::familyFromIndex(family));
        const QColor background = Theme::tokenColor(QStringLiteral("surface-input"));
        AcrHistogram histogram;
        histogram.resize(258, 160);
        auto* plot = histogram.findChild<HistogramView*>();
        QVERIFY(plot);
        // 256 levels across a 258-pixel plot (one-pixel frame): x = level + 1.
        const auto bar = [&](int level) {
            const QImage image = plot->grab().toImage();
            return image.pixelColor(level + 1, image.height() - 5);
        };

        bins.fill(0);
        bins[100]=bins[356]=bins[612]=64;
        histogram.setBins(bins);
        const double overlap = relativeLuminance(bar(100));

        bins.fill(0);
        bins[64]=bins[384]=bins[704]=64;
        histogram.setBins(bins);
        QCOMPARE(plot->width(), 258);
        const bool light = background.lightness() > 127;
        for (int level : {64, 128, 192}) {
            const QColor channel = bar(level);
            QVERIFY2(contrastRatio(channel, background) >= 3.0, qPrintable(name));
            const double single = relativeLuminance(channel);
            QVERIFY2(light ? overlap < single : overlap > single, qPrintable(name));
        }
    }
}

void AcrControlsTest::settingsPanelUsesWorkspaceColours()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    dialog.resize(1100, 700);
    dialog.show();
    QCoreApplication::processEvents();
    auto* basic = dialog.findChild<AcrBasicPanel*>();
    QVERIFY(basic);
    const QImage image = dialog.grab().toImage();
    const QColor panel = Theme::tokenColor(QStringLiteral("surface-recessed"));
    const QColor rule = Theme::shade(panel, -1);
    QVERIFY(rule.lightness() < panel.lightness());
    const auto separators = basic->findChildren<QFrame*>(QStringLiteral("acrSeparator"));
    QCOMPARE(separators.size(), 2);
    QCOMPARE(separators.first()->height(), 1);
    const QPoint line = separators.first()->mapTo(&dialog, QPoint(20, 0));
    // QSS serializes the computed shade to 8-bit channels before painting.
    QCOMPARE(image.pixelColor(line).rgba(), rule.rgba());
    QCOMPARE(image.pixelColor(line - QPoint(0, 2)), panel);
    QCOMPARE(image.pixelColor(basic->mapTo(&dialog, QPoint(4, 60))), panel);
}

void AcrControlsTest::autoAndDefaultAreCentred()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    dialog.resize(1100, 700);
    dialog.show();
    const QList<QPair<int, int>> tabsAndButtons = {{0, 2}, {3, 1}};
    for (const auto& [tab, expected] : tabsAndButtons) {
        dialog.tabBarForTest()->setCurrentIndex(tab);
        QCoreApplication::processEvents();
        QWidget* panel =
            dialog.findChild<QStackedWidget*>(QStringLiteral("acrPanelStack"))->currentWidget();
        const auto buttons = panel->findChildren<QPushButton*>(Qt::FindDirectChildrenOnly);
        QCOMPARE(buttons.size(), expected);
        QRect all;
        for (const QPushButton* button : buttons) {
            all |= button->geometry();
        }
        QVERIFY(all.width() < panel->width() * 3 / 4);
        const QRect content = panel->rect().marginsRemoved(panel->layout()->contentsMargins());
        const int offset = all.center().x() - content.center().x();
        QVERIFY2(qAbs(offset) <= 1, qPrintable(QStringLiteral("tab %1: %2").arg(tab).arg(offset)));
    }
}

void AcrControlsTest::settingsColumnWidth()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog filter(window_->activeView(), path, QString(), nullptr);
    PicturaRawDialog raw(nullptr, AcrAsShot{5500, 10}, QString(), nullptr,
                         QStringLiteral("IMG_6328.DNG"), QStringLiteral("Background"));
    for (PicturaRawDialog* dialog : {&filter, &raw}) {
        dialog->resize(1100, 700);
        dialog->show();
        QCoreApplication::processEvents();
        auto* column = dialog->findChild<QWidget*>(QStringLiteral("acrSettingsColumn"));
        QVERIFY(column);
        QVERIFY2(column->width() >= 310 && column->width() <= 340,
                 qPrintable(QString::number(column->width())));
        auto* scroll = dialog->findChild<QScrollArea*>(QStringLiteral("acrPanelScroll"));
        auto* stack = dialog->findChild<QStackedWidget*>(QStringLiteral("acrPanelStack"));
        for (int tab = 0; tab < 11; ++tab) {
            dialog->tabBarForTest()->setCurrentIndex(tab);
            QCoreApplication::processEvents();
            const int needed = stack->currentWidget()->minimumSizeHint().width();
            QVERIFY2(needed <= scroll->viewport()->width(),
                     qPrintable(QStringLiteral("tab %1: %2 > %3")
                                    .arg(tab)
                                    .arg(needed)
                                    .arg(scroll->viewport()->width())));
        }
        dialog->hide();
    }
}

void AcrControlsTest::clickSelectsNumericValue()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    dialog.resize(1100, 700);
    dialog.show();
    QCoreApplication::processEvents();

    auto* contrast = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Contrast));
    QVERIFY(contrast);
    contrast->setValue(100.0);
    auto* field = contrast->findChild<QDoubleSpinBox*>();
    auto* edit = field->findChild<QLineEdit*>();
    QVERIFY(edit);
    dragOn(edit, QPoint(edit->width() - 2, edit->height() / 2),
           QPoint(edit->width() - 12, edit->height() / 2));
    QVERIFY(edit->hasSelectedText());
    QVERIFY2(edit->selectedText().size() < edit->text().size(), qPrintable(edit->selectedText()));

    QTest::mouseClick(edit, Qt::LeftButton);
    QCOMPARE(edit->selectedText(), QStringLiteral("+100"));
    QTest::mouseClick(edit, Qt::LeftButton);
    QCOMPARE(edit->selectedText(), QStringLiteral("+100"));
    QTest::keyClicks(edit, QStringLiteral("7"));
    QCOMPARE(contrast->value(), 7.0);

    QTest::mouseClick(dialog.toolbarForTest()->buttonForTest(AcrTool::AdjustmentBrush),
                      Qt::LeftButton);
    auto* exposure = dialog.findChild<QDoubleSpinBox*>(QStringLiteral("acrLocalExposure"));
    QVERIFY(exposure);
    exposure->setValue(1.0);
    edit = exposure->findChild<QLineEdit*>();
    QTest::mouseClick(edit, Qt::LeftButton);
    QCOMPARE(edit->selectedText(), QStringLiteral("+1.00"));

    auto* zoom = dialog.findChild<QLineEdit*>(QStringLiteral("acrZoomEdit"));
    QVERIFY(zoom);
    QTest::mouseClick(zoom, Qt::LeftButton);
    QVERIFY(!zoom->text().isEmpty());
    QCOMPARE(zoom->selectedText(), zoom->text());
}

void AcrControlsTest::signedFieldsShowPlus()
{
    AcrSlider contrast(QStringLiteral("Contrast"), -100.0, 100.0, 0.0);
    auto* field = contrast.findChild<QDoubleSpinBox*>();
    QVERIFY(field);
    QCOMPARE(field->text(), QStringLiteral("0"));
    contrast.setValue(12.0);
    QCOMPARE(field->text(), QStringLiteral("+12"));
    contrast.setValue(-12.0);
    QCOMPARE(field->text(), QStringLiteral("-12"));

    for (const auto& [typed, value] : {std::pair{"12", 12.0}, std::pair{"+7", 7.0}}) {
        field->selectAll();
        QTest::keyClicks(field, QString::fromLatin1(typed));
        QCOMPARE(contrast.value(), value);
        field->interpretText();
        QCOMPARE(field->text(), QStringLiteral("+%1").arg(value));
    }

    AcrSlider exposure(QStringLiteral("Exposure"), -5.0, 5.0, 0.5, 2);
    QCOMPARE(exposure.findChild<QDoubleSpinBox*>()->text(), QStringLiteral("+0.50"));
    AcrSlider amount(QStringLiteral("Amount"), 0.0, 150.0, 25.0);
    QCOMPARE(amount.findChild<QDoubleSpinBox*>()->text(), QStringLiteral("25"));
}

void AcrControlsTest::sliderTrackAndPointerGeometry()
{
    const QColor red(255, 0, 0);
    AcrSlider slider(QStringLiteral("One"), -100.0, 100.0, 0.0);
    slider.setRamp({red, red});
    AcrRangeSlider range(QStringLiteral("Two"), 0.0, 100.0, 25.0, 75.0);
    range.setRamp({red, red});
    const QList<QPair<QWidget*, QList<int>>> cases = {{&slider, {100}}, {&range, {53, 147}}};
    for (const auto& [widget, pointers] : cases) {
        widget->resize(200, 40);
        const QImage image = widget->grab().toImage();
        const QColor background = image.pixelColor(1, 38);
        int top = -1;
        int painted = 0;
        int interior = 0;
        for (int y = 20; y < image.height(); ++y) {
            const QColor pixel = image.pixelColor(30, y);
            if (pixel == background) {
                continue;
            }
            top = top < 0 ? y : top;
            ++painted;
            interior += pixel == red ? 1 : 0;
        }
        QCOMPARE(painted, 6);
        QCOMPARE(interior, 4);
        for (int x : pointers) {
            for (int y = 20; y < top; ++y) {
                for (int dx = -7; dx <= 7; ++dx) {
                    QCOMPARE(image.pixelColor(x + dx, y), background);
                }
            }
            QVERIFY(image.pixelColor(x, top) != image.pixelColor(30, top));
            QCOMPARE(image.pixelColor(x, top + 8),
                     Theme::tokenColor(QStringLiteral("content-control")));
            QCOMPARE(image.pixelColor(x, top + 13), background);
        }
    }
}

void AcrControlsTest::sliderDragActivatesField()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    dialog.resize(1100, 700);
    dialog.show();
    QCoreApplication::processEvents();
    auto* contrast = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Contrast));
    QVERIFY(contrast);
    auto* field = contrast->findChild<QDoubleSpinBox*>();
    auto* edit = field->findChild<QLineEdit*>();
    const QPoint pointer(contrast->width() / 2, contrast->height() - 10);
    const QPoint target(contrast->width() * 3 / 4, pointer.y());

    QTest::mousePress(contrast, Qt::LeftButton, Qt::NoModifier, pointer);
    QCOMPARE(dialog.focusWidget(), field);
    QCOMPARE(edit->selectedText(), edit->text());
    QMouseEvent move(QEvent::MouseMove, QPointF(target), QPointF(contrast->mapToGlobal(target)),
                     Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(contrast, &move);
    QVERIFY(contrast->value() > 40.0);
    QCOMPARE(edit->text(), QStringLiteral("+%1").arg(contrast->value()));
    QCOMPARE(edit->selectedText(), edit->text());
    QTest::mouseRelease(contrast, Qt::LeftButton, Qt::NoModifier, target);
    QCOMPARE(dialog.focusWidget(), field);
    QCOMPARE(edit->selectedText(), edit->text());

    QTest::keyClicks(field, QStringLiteral("8"));
    QCOMPARE(contrast->value(), 8.0);
    QVERIFY2(dialog.settingsText().contains(QString::fromLatin1(acr::Contrast)
                                            + QStringLiteral("=8")),
             qPrintable(dialog.settingsText()));
}

void AcrControlsTest::columnGrowsForWidePanels()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    dialog.resize(1100, 700);
    dialog.show();
    QCoreApplication::processEvents();
    auto* column = dialog.findChild<QWidget*>(QStringLiteral("acrSettingsColumn"));
    auto* scroll = dialog.findChild<QScrollArea*>(QStringLiteral("acrPanelScroll"));
    auto* basic = dialog.findChild<AcrBasicPanel*>();
    QVERIFY(column && scroll && basic);
    const int normal = column->width();

    auto* wide = new QWidget(basic);
    wide->setMinimumWidth(460);
    basic->layout()->addWidget(wide);
    QTRY_VERIFY(column->width() > normal);
    QVERIFY2(basic->width() >= 460 && basic->width() <= scroll->viewport()->width(),
             qPrintable(QStringLiteral("%1 in %2").arg(basic->width()).arg(scroll->viewport()->width())));

    delete wide;
    QTRY_COMPARE(column->width(), normal);
}

void AcrControlsTest::nameScrubActivatesField()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
    dialog.show();
    QCoreApplication::processEvents();
    auto* contrast = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Contrast));
    auto* shadows = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Shadows));
    QVERIFY(contrast && shadows);
    QTest::mouseClick(contrast, Qt::LeftButton, Qt::NoModifier,
                      QPoint(contrast->width() / 2, contrast->height() - 10));
    const double before = contrast->value();

    dragOn(shadows->findChild<QLabel*>(), QPoint(5, 5), QPoint(35, 5));
    QVERIFY(shadows->value() > 0.0);
    auto* field = shadows->findChild<QDoubleSpinBox*>();
    QCOMPARE(dialog.focusWidget(), field);
    QCOMPARE(field->findChild<QLineEdit*>()->selectedText(), field->text());
    QTest::keyClicks(dialog.focusWidget(), QStringLiteral("9"));
    QCOMPARE(shadows->value(), 9.0);
    QCOMPARE(contrast->value(), before);
}

void AcrControlsTest::tabIconsFollowUiScale()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    const int original = Theme::uiScalePercent();
    const auto apply = [](int percent) {
        Theme::setUiScalePercent(percent);
        Theme::apply(Theme::currentFamily(), Theme::currentLevel());
    };
    const auto restore = qScopeGuard([&] { apply(original); });
    for (int percent : {75, 100, 150}) {
        apply(percent);
        PicturaRawDialog dialog(window_->activeView(), path, QString(), nullptr);
        dialog.show();
        QCoreApplication::processEvents();
        QTabBar* tabs = dialog.tabBarForTest();
        const int icon = Theme::scaled(16);
        QCOMPARE(tabs->iconSize(), QSize(icon, icon));
        QCOMPARE(tabs->tabRect(0).width(), icon + 2 * (Theme::scaled(5) + Theme::scaled(1)));
    }
}

void AcrControlsTest::basicTrackColours()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrBasicPanel filter(&settings);
    AcrBasicPanel raw(&settings, nullptr, AcrAsShot{5500, 10});
    const QColor gray(0x80, 0x80, 0x80);
    for (AcrBasicPanel* panel : {&filter, &raw}) {
        showPanel(*panel);
        const auto near = [panel](const QByteArray& key, const QColor& start, const QColor& end) {
            AcrSlider* slider = sliderFor(*panel, key);
            return slider && channelDistance(trackStart(slider), start) <= 8
                && channelDistance(trackEnd(slider), end) <= 8;
        };
        QVERIFY(near(acr::Temp, QColor(0x0f, 0x3d, 0x8c), QColor(0xf2, 0xd0, 0x6b)));
        QVERIFY(near(acr::Tint, QColor(0x00, 0xc0, 0x30), QColor(0xff, 0x1f, 0xb0)));
        for (const QByteArray& key : {acr::Exposure, acr::Shadows, acr::Blacks}) {
            QVERIFY2(near(key, Qt::black, Qt::white), key.constData());
        }
        for (const QByteArray& key : {acr::Highlights, acr::Whites}) {
            QVERIFY2(near(key, gray, Qt::white), key.constData());
        }
    }
}

void AcrControlsTest::contrastTracksEndInDashes()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrBasicPanel panel(&settings);
    showPanel(panel);
    for (const QByteArray& key : {acr::Contrast, acr::Clarity}) {
        AcrSlider* slider = sliderFor(panel, key);
        QVERIFY(slider);
        const QList<QColor> right = trackRow(slider, false);
        const auto range = [&right](int from, int to) {
            int low = 255;
            int high = 0;
            for (int x = from; x < to; ++x) {
                low = qMin(low, right.at(x).lightness());
                high = qMax(high, right.at(x).lightness());
            }
            return std::pair{low, high};
        };
        const int size = int(right.size());
        const auto [faintLow, faintHigh] = range(12, 24);
        const auto [fullLow, fullHigh] = range(size - 16, size - 3);
        QVERIFY2(fullLow <= 8 && fullHigh >= 235,
                 qPrintable(QStringLiteral("%1..%2").arg(fullLow).arg(fullHigh)));
        QVERIFY(faintHigh > faintLow);
        QVERIFY(faintHigh - faintLow < (fullHigh - fullLow) / 2);
        int edges = 0;
        for (int x = size - 24; x < size - 3; ++x) {
            edges += qAbs(right.at(x).lightness() - right.at(x - 1).lightness()) > 128 ? 1 : 0;
        }
        QVERIFY2(edges >= 6, qPrintable(QString::number(edges)));
    }
}

void AcrControlsTest::saturationTracksEndInSpectrum()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrBasicPanel panel(&settings);
    showPanel(panel);
    for (const QByteArray& key : {acr::Vibrance, acr::Saturation}) {
        AcrSlider* slider = sliderFor(panel, key);
        QVERIFY(slider);
        const QList<QColor> right = trackRow(slider, true);
        QVERIFY(right.at(right.size() / 4).saturation() > 200);
        qsizetype from = 3;
        for (const QColor& hue : {QColor(Qt::red), QColor(Qt::yellow), QColor(Qt::green),
                                  QColor(Qt::cyan), QColor(Qt::blue), QColor(Qt::magenta)}) {
            while (from < right.size() && channelDistance(right.at(from), hue) > 24) {
                ++from;
            }
            QVERIFY2(from < right.size(), qPrintable(hue.name()));
        }
    }
}

void AcrControlsTest::basicTracksIgnoreValue()
{
    AcrSettings settings = AcrSettings::decode(QString());
    AcrBasicPanel panel(&settings);
    showPanel(panel);
    const auto unchanged = [](AcrSlider* slider) {
        const QList<QColor> low = trackRow(slider, false);
        const QList<QColor> high = trackRow(slider, true);
        return low.mid(10, low.size() - 20) == high.mid(10, high.size() - 20);
    };
    const auto sliders = panel.findChildren<AcrSlider*>();
    QCOMPARE(sliders.size(), 14);
    for (AcrSlider* slider : sliders) {
        QVERIFY2(unchanged(slider), qPrintable(slider->objectName()));
    }
    AcrSlider other(QStringLiteral("Other"), -100.0, 100.0, 0.0);
    other.resize(300, 40);
    QVERIFY(!unchanged(&other));
}

void AcrControlsTest::editHueRanges()
{
    AcrSettings settings;
    AcrLensPanel panel(&settings);
    showPanel(panel);
    const auto ranges = panel.findChildren<AcrRangeSlider*>();
    QCOMPARE(ranges.size(), 2);
    for (auto* range : ranges) {
        auto* low = range->findChild<QDoubleSpinBox*>(QStringLiteral("acrLowerLimit"));
        auto* high = range->findChild<QDoubleSpinBox*>(QStringLiteral("acrUpperLimit"));
        QVERIFY(low && high);
        range->setValues(40, 42);
        QCOMPARE(range->high(), 42.0);
        QVERIFY(settings.raw(range->highKey()).isEmpty());
        low->selectAll();
        QTest::keyClicks(low, QStringLiteral("21"));
        low->interpretText();
        QTest::keyClick(low, Qt::Key_Up);
        QCOMPARE(range->low(), 22.0);
        high->setValue(10);
        QCOMPARE(range->high(), 32.0);
        QCOMPARE(high->value(), 32.0);
        const int pointer = 6 + qRound(0.32 * (range->width() - 12));
        dragOn(range, QPoint(pointer, 28), QPoint(range->width(), 28));
        QCOMPARE(high->value(), 100.0);
        QCOMPARE(settings.intValue(range->highKey()), 100);
        QCOMPARE(settings.intValue(range->objectName().toLatin1()), 22);
    }
}

void AcrControlsTest::rawPanelIcons()
{
    const QString path = makeRasterLayer();
    QVERIFY(!path.isEmpty());
    PicturaRawDialog dialog(window_->activeView(), path, QString());
    auto* tabs = dialog.tabBarForTest();
    for (int i = 0; i < tabs->count(); ++i) {
        QVERIFY(!tabs->tabIcon(i).pixmap(16, 16).isNull());
    }
    dialog.resize(1160, 950);
    dialog.show();
    const QString directory = qEnvironmentVariable("PICTURA_RAW_SCREENSHOT_DIR");
    if (!directory.isEmpty()) {
        auto* curves = dialog.findChild<QTabWidget*>(QStringLiteral("acrToneCurveTabs"));
        QVERIFY(curves);
        const auto capture = [&](int tab, const QString& name) {
            tabs->setCurrentIndex(tab);
            QCoreApplication::processEvents();
            return dialog.grab().save(directory + QLatin1Char('/') + name);
        };
        QVERIFY(capture(0, QStringLiteral("basic.png")));
        QVERIFY(capture(5, QStringLiteral("lens.png")));
        QVERIFY(capture(1, QStringLiteral("parametric.png")));
        curves->setCurrentIndex(1);
        QVERIFY(capture(1, QStringLiteral("point.png")));
    }
    const auto* histogram = dialog.histogramForTest();
    auto* preview = dialog.previewPaneForTest();
    for (auto* toggle : {preview->shadowToggle(), preview->highlightToggle()}) {
        QVERIFY(histogram->isAncestorOf(toggle));
        QVERIFY(!toggle->icon().isNull());
        QVERIFY(!toggle->toolTip().isEmpty());
        toggle->click();
    }
    QVERIFY(preview->shadowClipping() && preview->highlightClipping());
    auto* detail = dialog.findChild<AcrDetailPanel*>();
    QVERIFY(detail);
    const auto sliders = detail->findChildren<AcrSlider*>();
    QCOMPARE(sliders.size(), 10);
    for (auto* slider : sliders) {
        const auto ramp = slider->rampForTest();
        QCOMPARE(ramp.size(), 2);
        QCOMPARE(ramp.first(), ramp.last());
        QCOMPARE(ramp.first().saturation(), 0);
    }
    auto* lens = dialog.findChild<AcrLensPanel*>();
    QVERIFY(lens);
    QVERIFY(lens->findChild<QLabel*>(QStringLiteral("acrBarrel")));
    QVERIFY(lens->findChild<QLabel*>(QStringLiteral("acrPincushion")));
    tabs->setCurrentIndex(5);
    QCoreApplication::processEvents();
    QVERIFY(lens->isVisible());
    QCOMPARE(lens->findChildren<AcrRangeSlider*>().size(), 2);
    auto* purpleRange = lens->findChild<AcrRangeSlider*>(QString::fromLatin1(acr::DefringePurpleHueLo));
    auto* greenRange = lens->findChild<AcrRangeSlider*>(QString::fromLatin1(acr::DefringeGreenHueLo));
    QVERIFY(purpleRange && greenRange);
    const auto grooveCentre = [](AcrRangeSlider* range) {
        const auto image = range->grab().toImage();
        return image.pixelColor(image.width() / 2, qRound(27 * image.devicePixelRatio()));
    };
    const auto purple = grooveCentre(purpleRange);
    const auto green = grooveCentre(greenRange);
    QVERIFY(purple.blue() > purple.green());
    QVERIFY(green.green() > green.blue());
    auto* midpoint = sliderFor(*lens, acr::LensVignetteMidpoint);
    QVERIFY(midpoint && !midpoint->isEnabled());
    auto* amount = sliderFor(*lens, acr::LensVignetteAmount);
    QVERIFY(amount);
    amount->setValue(10);
    emit amount->valueChanged();
    QVERIFY(midpoint->isEnabled());
}

void AcrControlsTest::sliderFeedback()
{
    AcrSettings settings;
    AcrBasicPanel panel(&settings);
    showPanel(panel);
    auto* slider = panel.findChild<AcrSlider*>(QString::fromLatin1(acr::Contrast));
    QVERIFY(slider);
    const QPoint pos(slider->width() * 3 / 4, 28);
    const QPoint extent(slider->width() * 5 / 8, 32);
    const auto neutral = slider->grab().toImage();
    QTest::mousePress(slider, Qt::LeftButton, Qt::NoModifier, pos);
    const auto pressed = slider->grab().toImage();
    QCOMPARE(pressed.pixelColor(extent), neutral.pixelColor(extent));
    QTest::mouseRelease(slider, Qt::LeftButton, Qt::NoModifier, pos);
    const QPoint body(pos.x(), 33);
    const QColor normal = slider->grab().toImage().pixelColor(body);
    QVERIFY(pressed.pixelColor(body) != normal);
    slider->setEnabled(false);
    QVERIFY(slider->grab().toImage().pixelColor(body) != normal);
}

void AcrControlsTest::panelDefaultsAndReset()
{
    const QString initial = QStringLiteral("DPHL=18;DPPH=81;Ex12=1");
    PicturaRawDialog dialog(nullptr, QString(), initial);
    auto* tabs = dialog.tabBarForTest();
    auto* caption = dialog.findChild<QLabel*>(QStringLiteral("acrPanelTitle"));
    auto* defaults = dialog.findChild<QToolButton*>(QStringLiteral("acrPanelDefault"));
    auto* reset = dialog.findChild<QToolButton*>(QStringLiteral("acrReset"));
    QVERIFY(caption && defaults && reset);
    for (int i = 0; i < tabs->count(); ++i) {
        tabs->setCurrentIndex(i);
        QCOMPARE(caption->text(), tabs->tabToolTip(i));
    }
    tabs->setCurrentIndex(5);
    defaults->click();
    QCOMPARE(dialog.settingsText(), QStringLiteral("Ex12=1"));
    reset->click();
    QCOMPARE(dialog.settingsText(), initial);
    auto* purple = dialog.findChild<AcrRangeSlider*>(QString::fromLatin1(acr::DefringePurpleHueLo));
    QVERIFY(purple);
    QCOMPARE(purple->low(), 18.0);
    QCOMPARE(purple->high(), 81.0);
}

void AcrControlsTest::presetFiles()
{
    QTemporaryDir directory;
    QVERIFY(directory.isValid());
    const QString path = directory.filePath(QStringLiteral("look.praw"));
    const QString initial = QStringLiteral("Ex12=1.5;STHH=240");
    PicturaRawDialog dialog(nullptr, QString(), initial);
    auto* presets = dialog.findChild<AcrPresetsPanel*>();
    auto* exposure = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Exposure));
    QVERIFY(presets && exposure);
    QVERIFY(presets->savePreset(path));
    QVERIFY(presets->applyPreset(QStringLiteral("Default")));
    QCOMPARE(exposure->value(), 0.0);
    QVERIFY(presets->loadPreset(path));
    QCOMPARE(exposure->value(), 1.5);
    QCOMPARE(dialog.settingsText(), initial);
    QFile file(path);
    for (const auto* invalid : {
             "bad preset",
             R"({"picturaRawVersion":1,"settings":"Ex12=oops"})",
             R"({"picturaRawVersion":1,"settings":"Ex12=nan"})",
             R"({"picturaRawVersion":1,"settings":"Crv =0,0,255"})",
             R"({"picturaRawVersion":1,"settings":"DPHL=90;DPPH=40"})",
         }) {
        QVERIFY(file.open(QIODevice::WriteOnly));
        QVERIFY(file.write(invalid) > 0);
        file.close();
        QVERIFY(!presets->loadPreset(path));
        QCOMPARE(dialog.settingsText(), initial);
        QCOMPARE(exposure->value(), 1.5);
    }
}

void AcrControlsTest::fitAndCompare()
{
    AcrPreviewPane pane(nullptr, QString());
    auto* fit = pane.findChild<QToolButton*>(QStringLiteral("acrZoomFit"));
    QVERIFY(fit);
    auto* level = pane.zoomEditForTest();
    level->setText(QStringLiteral("200%"));
    emit level->editingFinished();
    QCOMPARE(level->text(), QStringLiteral("200%"));
    fit->click();
    QCOMPARE(level->text(), QStringLiteral("Fit"));
    auto* compare = pane.previewToggleForTest();
    pane.setPreviewEnabled(false);
    QVERIFY(!compare->isChecked());
    pane.setPreviewEnabled(true);
    QVERIFY(compare->isChecked());
    compare->click();
    QVERIFY(!pane.previewEnabled());
    QCOMPARE(compare->text(), QStringLiteral("Before"));
    compare->click();
    QVERIFY(pane.previewEnabled());
    QCOMPARE(compare->text(), QStringLiteral("After"));
}

PICTURA_QT_TEST_MAIN(AcrControlsTest)
#include "tst_acr_controls.moc"
