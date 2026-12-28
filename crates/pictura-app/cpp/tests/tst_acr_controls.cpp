// The Pictura Raw dialog's look and numeric controls (#1988): tab and panel
// colours, the settings column, value fields and sliders.

#include <QtTest/QtTest>

#include <QtCore/QCoreApplication>
#include <QtCore/QScopeGuard>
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
#include <QtWidgets/QToolButton>

#include "acr/acr_controls.h"
#include "acr/acr_panels.h"
#include "acr/acr_settings.h"
#include "acr/acr_toolbar.h"
#include "api/view_bridge.h"
#include "frame.h"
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

} // namespace

class AcrControlsTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanup();
    void selectedTabStandsOutInEveryTheme();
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
        QVERIFY2(on != off, qPrintable(Theme::familyName(Theme::familyFromIndex(family))));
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
    const QColor panel = Theme::tokenColor(QStringLiteral("surface-panel"));
    const QColor rule = Theme::tokenColor(QStringLiteral("border-panel"));
    QVERIFY(rule.lightness() < panel.lightness());
    const auto separators = basic->findChildren<QFrame*>(QStringLiteral("acrSeparator"));
    QCOMPARE(separators.size(), 2);
    QCOMPARE(separators.first()->height(), 1);
    const QPoint line = separators.first()->mapTo(&dialog, QPoint(20, 0));
    QCOMPARE(image.pixelColor(line), rule);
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

PICTURA_QT_TEST_MAIN(AcrControlsTest)
#include "tst_acr_controls.moc"
