#include "pictura_raw_dialog.h"
#include "acr/acr_preview_pane.h"
#include "acr/acr_toolbar.h"
#include "acr/acr_tool_options.h"
#include "acr/acr_controls.h"
#include "qt_test_support.h"
#include <QtTest/QtTest>
#include <QAction>
#include <QLineEdit>
#include <QMenu>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QTabBar>
#include <QtWidgets/QTabWidget>
#include <QtWidgets/QToolButton>

using namespace pictura;

namespace
{
void fixture(PicturaRawDialog& dialog)
{
    dialog.resize(1080, 830);
    dialog.show();
    QImage image(480, 320, QImage::Format_RGB32);
    image.fill(QColor(160, 90, 50));
    dialog.previewPaneForTest()->setPreviewImageForTest(image);
    QCoreApplication::processEvents();
}

void stroke(AcrPreviewPane* pane, QPoint delta)
{
    const auto center = pane->imageRectForTest().center();
    QTest::mousePress(pane, Qt::LeftButton, { }, center);
    QTest::mouseMove(pane, center + delta);
    QTest::mouseRelease(pane, Qt::LeftButton, { }, center + delta);
}

AcrToolState state(const PicturaRawDialog& dialog)
{
    return AcrToolState::decode(AcrSettings::decode(dialog.settingsText()).raw(acr::Tools));
}
}

class AcrToolsTest : public QObject
{
    Q_OBJECT
private slots:
    void whiteBalanceCasts();
    void samplerLifecycle();
    void sampleFormats();
    void targetedDrag();
    void pinSelection();
    void contextualOptions();
    void brushMask();
    void gradientDirection();
    void filterRefinement();
    void spotSource();
    void eyeControls();
    void rangeControls();
    void navigationKeys();
    void toolKeys();
    void toolReplay();
    void rawGeometry();
    void guideAndFringe();
};

void AcrToolsTest::whiteBalanceCasts()
{
    for (QColor color :
        { QColor(240, 90, 30), QColor(30, 90, 240), QColor(50, 255, 50), QColor(80, 80, 80) }) {
        PicturaRawDialog dialog(nullptr, QString(), QString());
        auto* temp = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Temp));
        auto* tint = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::Tint));
        QVERIFY(temp && tint);
        const auto t = temp->value();
        const auto g = tint->value();
        emit dialog.previewPaneForTest()->whiteBalancePicked(
            color.red(), color.green(), color.blue());
        if (color.red() > color.blue())
            QVERIFY(temp->value() < t);
        else if (color.red() < color.blue())
            QVERIFY(temp->value() > t);
        else if (color.green() == 255)
            QVERIFY(tint->value() > g);
        else {
            QCOMPARE(temp->value(), t);
            QCOMPARE(tint->value(), g);
        }
    }
}

void AcrToolsTest::samplerLifecycle()
{
    PicturaRawDialog dialog(nullptr, QString(), QString());
    fixture(dialog);
    auto* pane = dialog.previewPaneForTest();
    dialog.toolbarForTest()->buttonForTest(AcrTool::ColorSampler)->click();
    const auto center = pane->imageRectForTest().center();
    for (int i = 0; i < 10; ++i)
        QTest::mouseClick(pane, Qt::LeftButton, { }, center + QPoint(20 * i, 0));
    QCOMPARE(pane->colorSampleCountForTest(), 9);
    stroke(pane, QPoint(-35, 20));
    QImage blue(480, 320, QImage::Format_RGB32);
    blue.fill(Qt::blue);
    pane->setPreviewImageForTest(blue);
    pane->repaint();
    QCOMPARE(pane->colorSampleForTest(0), QColor(Qt::blue));
    QTest::mouseClick(pane, Qt::LeftButton, Qt::AltModifier, center + QPoint(-35, 20));
    QCOMPARE(pane->colorSampleCountForTest(), 8);
    pane->clearColorSamples();
    QCOMPARE(pane->colorSampleCountForTest(), 0);
}

void AcrToolsTest::sampleFormats()
{
    PicturaRawDialog dialog(nullptr, QString(), QString());
    fixture(dialog);
    auto* pane = dialog.previewPaneForTest();
    dialog.toolbarForTest()->buttonForTest(AcrTool::ColorSampler)->click();
    QTest::mouseClick(pane, Qt::LeftButton, { }, pane->imageRectForTest().center());
    auto* label = pane->findChild<QLabel*>(QStringLiteral("acrSamples"));
    auto* format = pane->findChild<QComboBox*>(QStringLiteral("acrSampleFormat"));
    QVERIFY(label && format && label->text().contains(QStringLiteral("1:")));
    const QString rgb = label->text();
    format->setCurrentIndex(1);
    QVERIFY(label->text() != rgb);
    QCOMPARE(pane->colorSampleCountForTest(), 1);
}

void AcrToolsTest::targetedDrag()
{
    PicturaRawDialog dialog(nullptr, QString(), QString());
    dialog.tabBarForTest()->setCurrentIndex(1);
    auto* slider = dialog.findChild<AcrSlider*>(QString::fromLatin1(acr::ParamDarks));
    QVERIFY(slider);
    const auto initial = slider->value();
    emit dialog.previewPaneForTest()->targetedDragged(30, 0, 100, 100, 100);
    QVERIFY(slider->value() > initial);
    emit dialog.previewPaneForTest()->targetedDragged(-30, 0, 100, 100, 100);
    QCOMPARE(slider->value(), initial);
    auto* target = dialog.toolbarForTest()->buttonForTest(AcrTool::TargetedAdjustment);
    QVERIFY(target && target->menu());
    target->menu()->actions().last()->trigger();
    auto* blue = dialog.findChild<AcrSlider*>("GM_B");
    auto* red = dialog.findChild<AcrSlider*>("GM_R");
    QVERIFY(blue && red);
    const auto blueStart = blue->value();
    const auto redStart = red->value();
    emit dialog.previewPaneForTest()->targetedDragged(0, -20, 0, 0, 255);
    QVERIFY(blue->value() > blueStart);
    QCOMPARE(red->value(), redStart);
}

void AcrToolsTest::pinSelection()
{
    PicturaRawDialog dialog(nullptr, QString(), QString());
    fixture(dialog);
    dialog.toolbarForTest()->buttonForTest(AcrTool::AdjustmentBrush)->click();
    auto* pane = dialog.previewPaneForTest();
    emit pane->brushStrokePicked({ QPointF(.25, .25) });
    auto* exposure = dialog.findChild<QDoubleSpinBox*>(QStringLiteral("acrLocalExposure"));
    QVERIFY(exposure);
    exposure->setValue(1.0);
    QCOMPARE(state(dialog).locals.size(), 1);
    QCOMPARE(state(dialog).locals.first().effects.exposure, 1.0);
    QTest::keyClick(pane, Qt::Key_N);
    emit pane->brushStrokePicked({ QPointF(.6, .65) });
    QCOMPARE(state(dialog).locals.size(), 2);
    QTest::keyClick(pane, Qt::Key_Delete);
    QCOMPARE(state(dialog).locals.size(), 1);
    QCOMPARE(state(dialog).locals.first().points.first(), QPointF(.25, .25));
    emit pane->pinMoved(1, 0, QPointF(.1, .2));
    QCOMPARE(state(dialog).locals.first().points.first(), QPointF(.25, .25));
}

void AcrToolsTest::contextualOptions()
{
    AcrToolOptions options;
    auto* pupil = options.spinForTest(QStringLiteral("acrRedPupil"));
    auto* feather = options.spinForTest(QStringLiteral("acrToolFeather"));
    QVERIFY(pupil && feather);
    options.setActiveTool(AcrTool::RedEye);
    QVERIFY(pupil->isVisibleTo(&options));
    for (auto tool :
        { AcrTool::AdjustmentBrush, AcrTool::GraduatedFilter, AcrTool::RadialFilter }) {
        options.setActiveTool(tool);
        QVERIFY(!pupil->isVisibleTo(&options));
        QVERIFY(options.findChild<QTabWidget*>()->isTabVisible(3));
    }
}

void AcrToolsTest::brushMask()
{
    PicturaRawDialog dialog(nullptr, QString(), QString());
    dialog.toolbarForTest()->buttonForTest(AcrTool::AdjustmentBrush)->click();
    QList<QPointF> points;
    for (int i = 0; i < 600; ++i)
        points.append(QPointF(i / 600.0, .5));
    emit dialog.previewPaneForTest()->brushStrokePicked(points);
    QCOMPARE(state(dialog).locals.first().points.size(), 600);
    emit dialog.previewPaneForTest()->brushStrokePicked({ QPointF(.5, .4) });
    QCOMPARE(state(dialog).locals.first().strokes.size(), 1);
    auto* mode = dialog.findChild<QComboBox*>("acrBrushMode");
    QVERIFY(mode);
    mode->setCurrentIndex(3);
    emit dialog.previewPaneForTest()->brushStrokePicked({ QPointF(.45, .5) });
    QVERIFY(state(dialog).locals.first().strokes.last().erase);
}

void AcrToolsTest::gradientDirection()
{
    PicturaRawDialog dialog(nullptr, QString(), QString());
    dialog.toolbarForTest()->buttonForTest(AcrTool::GraduatedFilter)->click();
    emit dialog.previewPaneForTest()->graduatedPicked(.2, .5, .8, .5);
    QCOMPARE(state(dialog).locals.first().points.last(), QPointF(.2, .5));
}

void AcrToolsTest::filterRefinement()
{
    PicturaRawDialog dialog(nullptr, QString(), QString());
    dialog.toolbarForTest()->buttonForTest(AcrTool::RadialFilter)->click();
    emit dialog.previewPaneForTest()->radialPicked(.5, .5, .8, .6);
    auto* inverse = dialog.findChild<QCheckBox*>(QStringLiteral("acrInvert"));
    QVERIFY(inverse);
    inverse->click();
    QVERIFY(state(dialog).locals.first().invert);
}

void AcrToolsTest::spotSource()
{
    PicturaRawDialog dialog(nullptr, QString(), QString());
    dialog.toolbarForTest()->buttonForTest(AcrTool::SpotRemoval)->click();
    emit dialog.previewPaneForTest()->spotPicked(.2, .5, .04);
    auto* clone = dialog.findChild<QCheckBox*>(QStringLiteral("acrClone"));
    QVERIFY(clone);
    clone->click();
    QCOMPARE(state(dialog).spots.first().mode, 1);
}

void AcrToolsTest::eyeControls()
{
    PicturaRawDialog dialog(nullptr, QString(), QString());
    dialog.toolbarForTest()->buttonForTest(AcrTool::RedEye)->click();
    emit dialog.previewPaneForTest()->redEyePicked(.2, .5, .04, .05);
    auto* pet = dialog.findChild<QCheckBox*>(QStringLiteral("acrPetEye"));
    QVERIFY(pet);
    pet->click();
    QVERIFY(state(dialog).redEyes.first().pet);
}

void AcrToolsTest::rangeControls()
{
    AcrToolOptions options;
    options.setActiveTool(AcrTool::AdjustmentBrush);
    auto* range = options.findChild<QComboBox*>(QStringLiteral("acrRangeMask"));
    QVERIFY(range);
    QCOMPARE(range->count(), 4);
    QVERIFY(!(range->model()->flags(range->model()->index(3, 0)) & Qt::ItemIsEnabled));
}

void AcrToolsTest::navigationKeys()
{
    PicturaRawDialog dialog(nullptr, QString(), QString());
    fixture(dialog);
    auto* pane = dialog.previewPaneForTest();
    auto* cycle = pane->findChild<QToolButton*>(QStringLiteral("acrCompareCycle"));
    QVERIFY(cycle);
    QTest::keyClick(pane, Qt::Key_Q);
    QVERIFY(cycle->isChecked());
    QTest::keyClick(pane, Qt::Key_Q, Qt::ShiftModifier);
    QVERIFY(!cycle->isChecked());
    QTest::keyClick(pane, Qt::Key_U);
    QTest::keyClick(pane, Qt::Key_O);
    QVERIFY(pane->shadowClipping() && pane->highlightClipping());
    QTest::keyClick(pane, Qt::Key_P);
    QVERIFY(!pane->previewEnabled());
    QTest::keyClick(pane, Qt::Key_P);
    QTest::keyClick(pane, Qt::Key_Y);
    QVERIFY(cycle->isChecked());
    auto* edit = pane->zoomEditForTest();
    edit->setFocus();
    QTest::keyClick(edit, Qt::Key_K);
    QCOMPARE(pane->activeToolForTest(), AcrTool::Zoom);
}

void AcrToolsTest::toolKeys()
{
    PicturaRawDialog dialog(nullptr, QString(), QString());
    fixture(dialog);
    auto* pane = dialog.previewPaneForTest();
    QTest::keyClick(pane, Qt::Key_K);
    QCOMPARE(pane->activeToolForTest(), AcrTool::AdjustmentBrush);
    auto* size = dialog.findChild<QDoubleSpinBox*>("acrToolSize");
    QVERIFY(size);
    const auto old = size->value();
    QTest::keyClick(pane, Qt::Key_BracketRight);
    QVERIFY(size->value() > old);
    QTest::keyClick(pane, Qt::Key_J);
    QCOMPARE(pane->activeToolForTest(), AcrTool::RadialFilter);
}

void AcrToolsTest::toolReplay()
{
    AcrToolState state;
    AcrRawLocal local;
    local.points = { QPointF(.5, .4) };
    local.texture = 42;
    local.invert = true;
    state.locals << local;
    auto again = AcrToolState::decode(state.encode().toUtf8());
    QCOMPARE(again.locals.first().texture, 42.0);
    QVERIFY(again.locals.first().invert);
}

void AcrToolsTest::rawGeometry()
{
    PicturaRawDialog raw(nullptr, AcrAsShot { 5500, 0 }, QString());
    PicturaRawDialog filter(nullptr, QString(), QString());
    QVERIFY(!raw.toolbarForTest()->buttonForTest(AcrTool::Crop)->isHidden());
    QVERIFY(filter.toolbarForTest()->buttonForTest(AcrTool::Crop)->isHidden());
    QVERIFY(filter.toolbarForTest()->rotateButtonForTest(1)->isHidden());
    auto* flip = raw.findChild<QToolButton*>(QStringLiteral("acrFlipHorizontal"));
    QVERIFY(flip);
    flip->click();
    QVERIFY(state(raw).flipX);
    fixture(raw);
    auto* pane = raw.previewPaneForTest();
    emit pane->cropPicked(.2, .2, .6, .6);
    auto* edit = raw.findChild<QAction*>("acrEditCrop");
    QVERIFY(edit);
    edit->trigger();
    QCoreApplication::processEvents();
    stroke(pane, QPoint(35, 0));
    QVERIFY(state(raw).cropX > .2);
    QCOMPARE(state(raw).cropWidth, .6);
}

void AcrToolsTest::guideAndFringe()
{
    AcrPreviewPane pane(nullptr, { });
    QImage image(480, 320, QImage::Format_RGB32);
    image.fill(Qt::red);
    pane.setPreviewImageForTest(image);
    pane.show();
    QCoreApplication::processEvents();
    QSignalSpy guides(&pane, &AcrPreviewPane::guidePicked);
    QSignalSpy fringe(&pane, &AcrPreviewPane::fringePicked);
    pane.pickGuide();
    stroke(&pane, QPoint(50, 20));
    QCOMPARE(guides.size(), 1);
    stroke(&pane, QPoint(45, -12));
    QCOMPARE(guides.size(), 2);
    pane.pickFringe();
    QTest::mouseClick(&pane, Qt::LeftButton, { }, pane.imageRectForTest().center());
    QCOMPARE(fringe.size(), 1);
    QCOMPARE(fringe.first().first().value<QColor>(), QColor(Qt::red));
}

PICTURA_QT_TEST_MAIN(AcrToolsTest)
#include "tst_acr_tools.moc"
