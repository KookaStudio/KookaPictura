#include <QtTest/QtTest>

#include <QtCore/QTimer>
#include <QtCore/QScopeGuard>
#include <QtCore/QJsonArray>
#include <QtCore/QJsonObject>
#include <QtGui/QPainter>
#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDialogButtonBox>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QSpinBox>

#include "api/document_bridge.h"
#include "api/history_api.h"
#include "api/paint_bridge.h"
#include "api/layers_bridge.h"
#include "api/transform_bridge.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include "commands.h"
#include "frame.h"
#include "image_view.h"
#include "tools.h"
#include "dialogs.h"
#include "qt_test_support.h"

namespace {
constexpr auto kCommand = "edit.puppet.warp";

QPoint point(pictura::ImageView* canvas, double x, double y)
{
    return canvas->imageToWidget(QPointF(x, y)).toPoint();
}

void drag(QWidget* canvas, QPoint from, QPoint to, Qt::KeyboardModifiers mods = Qt::NoModifier)
{
    QTest::mousePress(canvas, Qt::LeftButton, mods, from);
    QTest::mouseMove(canvas, to, 20);
    QTest::mouseRelease(canvas, Qt::LeftButton, mods, to);
}

void deform(pictura::ImageView* canvas)
{
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, point(canvas, 40, 60));
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, point(canvas, 110, 60));
    drag(canvas, point(canvas, 110, 60), point(canvas, 125, 75));
}

// An Action step for the active target: pins are document rest/target
// points, stored relative to the target's frame as the recorder does.
QJsonObject stepParams(pictura::PictureView* view, const QList<std::array<double, 4>>& pins,
                       int mode = 1, int density = 1)
{
    auto probe = pictura::puppet_warp_begin(*view);
    const auto frame = pictura::puppet_warp_frame(*probe);
    const auto size = pictura::puppet_warp_size(*probe);
    if (frame.size() != 4 || size.size() != 2)
        return {};
    QJsonArray packed;
    unsigned ordinal = 0;
    for (const auto& pin : pins) {
        packed.append(QJsonArray{(pin[0] - frame[0]) / size[0], (pin[1] - frame[1]) / size[1],
                                 (pin[2] - frame[0]) / size[0], (pin[3] - frame[1]) / size[1],
                                 QJsonValue(), int(ordinal++)});
    }
    return QJsonObject{{QStringLiteral("version"), 1}, {QStringLiteral("mode"), mode},
                       {QStringLiteral("density"), density}, {QStringLiteral("expansion"), 0},
                       {QStringLiteral("pins"), packed}};
}

int maxChannelDiff(const QImage& a, const QImage& b)
{
    if (a.size() != b.size())
        return 256;
    const QImage x = a.convertToFormat(QImage::Format_ARGB32);
    const QImage y = b.convertToFormat(QImage::Format_ARGB32);
    int worst = 0;
    for (int row = 0; row < x.height(); ++row) {
        const auto* p = reinterpret_cast<const uchar*>(x.constScanLine(row));
        const auto* q = reinterpret_cast<const uchar*>(y.constScanLine(row));
        for (int i = 0; i < x.width() * 4; ++i)
            worst = std::max(worst, std::abs(int(p[i]) - int(q[i])));
    }
    return worst;
}
} // namespace

class PuppetWarpTest : public QObject {
    Q_OBJECT
private slots:
    void initTestCase();
    void init();
    void cleanup();
    void targetEligibility();
    void workspaceEntry();
    void meshControls();
    void workspaceReset();
    void viewportMapping();
    void nearLimitDefaults();
    void previewFootprintCleared();
    void refusedPinRecovery();
    void maskAndEffectPreview();
    void workspaceLeave();
    void applyCancelUndo();
    void refusedOrIdentityAddsNoHistory();
    void staleTargetRefused();
    void maskApplyUndo();
    void linkedMaskApplyUndo();
    void autoRotationGesture();
    void foldPreviewCommit();
    void samplingPreviewCommit();
    void nativeDepthTarget();
    void vectorMaskTarget();
    void smartObjectTarget();
    void actionRecord();
    void actionReplay();
    void actionModalReplay();
    void actionReplayRefused();
private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void PuppetWarpTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_);
    window_->show();
    QCoreApplication::processEvents();
}

void PuppetWarpTest::init()
{
    QVERIFY(window_->newDocument(QStringLiteral("Puppet"), 160, 120, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    auto* view = window_->activeView();
    QVERIFY(view);
    const int layer = view->add_layer(0);
    QVERIFY(layer > 0);
    window_->selectLayerPath(QString::number(layer));
    for (int x = 0; x < 160; x += 20) {
        QVERIFY(view->select_rect(x, 0, 10, 120, QStringLiteral("new"), 0.0));
        QVERIFY(pictura::edit_fill(*view, qRgba(30, 80, 220, 255), -1,
                                   QStringLiteral("normal"), 100, false));
    }
    view->deselect();
    QVERIFY(pictura::history_api::purgeUndo(*view));
}

void PuppetWarpTest::cleanup()
{
    while (window_ && window_->activeDocumentIndex() >= 0)
        window_->closeDocument(window_->activeDocumentIndex(), false);
}

void PuppetWarpTest::targetEligibility()
{
    auto* action = window_->registry()->action(QString::fromLatin1(kCommand));
    QVERIFY(action);
    QVERIFY(action->isEnabled());
    auto* view = window_->activeView();
    QVERIFY(view->set_layer_lock(1, QStringLiteral("all"), true));
    QCoreApplication::processEvents();
    QVERIFY(!action->isEnabled());
    QVERIFY(view->set_layer_lock(1, QStringLiteral("all"), false));
    view->set_layer_visible(1, false);
    QCoreApplication::processEvents();
    QVERIFY(!action->isEnabled());
    view->set_layer_visible(1, true);
    QCoreApplication::processEvents();
    QVERIFY(view->select_rect(10, 10, 30, 30, QStringLiteral("new"), 0.0));
    QCoreApplication::processEvents();
    QVERIFY(!action->isEnabled());
    view->deselect();
    QCoreApplication::processEvents();
    QVERIFY(action->isEnabled());
}

void PuppetWarpTest::workspaceEntry()
{
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    auto* page = window_->findChild<QWidget*>(QStringLiteral("puppetWarpOptions"));
    QVERIFY(page && page->isVisible());
    for (const char* name : {"puppetWarpMode", "puppetWarpDensity", "puppetWarpExpansion",
                             "puppetWarpShowMesh", "puppetWarpRotateMode", "puppetWarpAngle",
                             "puppetWarpForward", "puppetWarpBackward", "puppetWarpApply",
                             "puppetWarpCancel", "puppetWarpReset"})
        QVERIFY(page->findChild<QWidget*>(QString::fromLatin1(name)));
    for (QWidget* widget : QApplication::topLevelWidgets())
        QVERIFY(widget->objectName() != QStringLiteral("puppetWarpDialog") || !widget->isVisible());
    QTest::keyClick(window_->imageView(), Qt::Key_Escape);
}

void PuppetWarpTest::meshControls()
{
    auto* view = window_->activeView();
    const QImage before = view->image();
    const int history = view->history_count();
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    auto* canvas = window_->imageView();
    auto* mode = window_->findChild<QComboBox*>(QStringLiteral("puppetWarpMode"));
    auto* density = window_->findChild<QComboBox*>(QStringLiteral("puppetWarpDensity"));
    auto* mesh = window_->findChild<QCheckBox*>(QStringLiteral("puppetWarpShowMesh"));
    auto* forward = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpForward"));
    auto* backward = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpBackward"));
    QVERIFY(canvas && mode && density && mesh && forward && backward);
    QCOMPARE(mode->currentIndex(), 1);
    QCOMPARE(density->currentIndex(), 1);
    mode->setCurrentIndex(0);
    density->setCurrentIndex(2);
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, point(canvas, 40, 60));
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::ShiftModifier, point(canvas, 110, 60));
    const QImage pins = canvas->grab().toImage();
    QTest::keyPress(canvas, Qt::Key_H);
    QVERIFY(canvas->grab().toImage() != pins);
    QTest::keyRelease(canvas, Qt::Key_H);
    QCOMPARE(canvas->grab().toImage(), pins);
    mode->setFocus();
    QTest::keyPress(mode, Qt::Key_H);
    QVERIFY(canvas->grab().toImage() != pins);
    QTest::keyRelease(mode, Qt::Key_H);
    QCOMPARE(canvas->grab().toImage(), pins);
    mesh->setChecked(!mesh->isChecked());
    QVERIFY(canvas->grab().toImage() != pins);
    const QImage beforeMove = canvas->grab().toImage();
    drag(canvas, point(canvas, 110, 60), point(canvas, 120, 70), Qt::ShiftModifier);
    QVERIFY(canvas->grab().toImage() != beforeMove);
    QTest::keyClick(canvas, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(canvas->grab().toImage(), beforeMove);
    forward->click();
    backward->click();
    const QPoint ring = point(canvas, 110, 60) + QPoint(20, 0);
    drag(canvas, ring, ring + QPoint(-5, 15), Qt::AltModifier);
    QTest::keyClick(canvas, Qt::Key_A, Qt::ControlModifier);
    QTest::keyClick(canvas, Qt::Key_D, Qt::ControlModifier);
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::AltModifier, point(canvas, 40, 60));
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_count(), history);
    QTest::keyClick(canvas, Qt::Key_Escape);
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_count(), history);
}

void PuppetWarpTest::workspaceReset()
{
    auto* view = window_->activeView();
    const QImage before = view->image();
    const int history = view->history_count();
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    auto* canvas = window_->imageView();
    auto* mode = window_->findChild<QComboBox*>(QStringLiteral("puppetWarpMode"));
    auto* density = window_->findChild<QComboBox*>(QStringLiteral("puppetWarpDensity"));
    auto* expansion = window_->findChild<QSpinBox*>(QStringLiteral("puppetWarpExpansion"));
    auto* mesh = window_->findChild<QCheckBox*>(QStringLiteral("puppetWarpShowMesh"));
    auto* reset = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpReset"));
    QVERIFY(canvas && mode && density && expansion && mesh && reset);
    const QImage initial = canvas->grab().toImage();
    mode->setCurrentIndex(0);
    density->setCurrentIndex(2);
    expansion->setValue(7);
    mesh->setChecked(false);
    deform(canvas);
    reset->click();
    QCOMPARE(mode->currentIndex(), 1);
    QCOMPARE(density->currentIndex(), 1);
    QCOMPARE(expansion->value(), 2);
    QVERIFY(mesh->isChecked());
    QTRY_COMPARE(canvas->grab().toImage(), initial);
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_count(), history);
    QTest::keyClick(canvas, Qt::Key_Escape);
}

void PuppetWarpTest::viewportMapping()
{
    window_->closeDocument(window_->activeDocumentIndex(), false);
    QVERIFY(window_->newDocument(QStringLiteral("Transparent"), 160, 120,
                                 QStringLiteral("rgb"), 8, QStringLiteral("transparent")));
    auto* view = window_->activeView();
    const int layer = view->add_layer(0);
    QVERIFY(layer > 0);
    const QString path = QString::number(layer);
    window_->selectLayerPath(path);
    for (int x = 0; x < 160; x += 20) {
        QVERIFY(view->select_rect(x, 0, 10, 120, QStringLiteral("new"), 0.0));
        QVERIFY(pictura::edit_fill(*view, qRgba(30, 80, 220, 180), -1,
                                   QStringLiteral("normal"), 100, false));
    }
    QVERIFY(view->select_rect(20, 20, 110, 80, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::layer_mask_add_path(*view, path, QStringLiteral("reveal-selection")));
    view->deselect();
    window_->selectLayerPath(path);
    QVERIFY(pictura::mask_edit_target_set(*view, QString()));
    const QImage before = view->image();
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    auto* canvas = window_->imageView();
    QVERIFY(canvas);
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, point(canvas, 40, 60));
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, point(canvas, 110, 60));
    canvas->setZoom(1.25, canvas->rect().center());
    canvas->panBy(QPointF(8, -6));
    canvas->setRotation(25);
    drag(canvas, point(canvas, 110, 60), point(canvas, 125, 75));
    QTRY_VERIFY(!canvas->puppetWarpPreviewForTest().isNull());
    const QImage preview = canvas->puppetWarpPreviewForTest();
    const QRect area = canvas->puppetWarpPreviewAreaForTest();
    auto* apply = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpApply"));
    QVERIFY(apply);
    apply->click();
    QVERIFY(view->image() != before);
    QCOMPARE(preview.convertToFormat(QImage::Format_ARGB32_Premultiplied),
             view->image().copy(area).convertToFormat(QImage::Format_ARGB32_Premultiplied));
    QVERIFY(view->undo());
    QCOMPARE(view->image(), before);
    canvas->setRotation(0);
}

void PuppetWarpTest::nearLimitDefaults()
{
    window_->closeDocument(window_->activeDocumentIndex(), false);
    QVERIFY(window_->newDocument(QStringLiteral("Limit"), 2048, 2048,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window_->activeView();
    const int layer = view->add_layer(0);
    QVERIFY(layer > 0);
    window_->selectLayerPath(QString::number(layer));
    QVERIFY(view->select_rect(0, 0, 2048, 2048, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*view, qRgba(30, 80, 220, 255), -1,
                               QStringLiteral("normal"), 100, false));
    view->deselect();
    const int history = view->history_count();
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    auto* expansion = window_->findChild<QSpinBox*>(QStringLiteral("puppetWarpExpansion"));
    auto* mode = window_->findChild<QComboBox*>(QStringLiteral("puppetWarpMode"));
    auto* reset = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpReset"));
    auto* apply = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpApply"));
    QVERIFY(expansion && mode && reset && apply);
    QCOMPARE(expansion->value(), 0);
    expansion->setValue(1);
    QTRY_VERIFY(!apply->isEnabled());
    reset->click();
    QCOMPARE(expansion->value(), 0);
    mode->setCurrentIndex(0);
    reset->click();
    QCOMPARE(expansion->value(), 0);
    QCOMPARE(mode->currentIndex(), 1);
    QCOMPARE(view->history_count(), history);
    QTest::keyClick(window_->imageView(), Qt::Key_Escape);
}

void PuppetWarpTest::previewFootprintCleared()
{
    auto* view = window_->activeView();
    const QImage before = view->image();
    const int history = view->history_count();
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    auto* canvas = window_->imageView();
    canvas->setZoom(1.0, canvas->rect().center());
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, point(canvas, 40, 60));
    drag(canvas, point(canvas, 40, 60), point(canvas, 55, 60));
    QTRY_VERIFY(!canvas->puppetWarpPreviewForTest().isNull());
    const QImage first = canvas->puppetWarpPreviewForTest();
    const QRect firstArea = canvas->puppetWarpPreviewAreaForTest();
    drag(canvas, point(canvas, 55, 60), point(canvas, 75, 60));
    QTRY_VERIFY(canvas->puppetWarpPreviewForTest() != first);
    const QImage second = canvas->puppetWarpPreviewForTest();
    const QRect secondArea = canvas->puppetWarpPreviewAreaForTest();
    const QRect common = firstArea.intersected(secondArea).intersected(before.rect());
    bool restoredOldPixel = false;
    for (int y = common.top(); y <= common.bottom() && !restoredOldPixel; ++y) {
        for (int x = common.left(); x <= common.right(); ++x) {
            const QPoint document(x, y);
            if (first.pixel(document - firstArea.topLeft()) != before.pixel(document)
                && second.pixel(document - secondArea.topLeft()) == before.pixel(document)) {
                restoredOldPixel = true;
                break;
            }
        }
    }
    QVERIFY(restoredOldPixel);
    auto* apply = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpApply"));
    QVERIFY(apply && apply->isEnabled());
    apply->click();
    QCOMPARE(second.convertToFormat(QImage::Format_ARGB32_Premultiplied),
             view->image().copy(secondArea).convertToFormat(QImage::Format_ARGB32_Premultiplied));
    QVERIFY(view->undo());
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_count(), history + 1);
}

void PuppetWarpTest::refusedPinRecovery()
{
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    auto* canvas = window_->imageView();
    auto* apply = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpApply"));
    QVERIFY(canvas && apply);
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, point(canvas, 40, 60));
    QTest::mouseClick(canvas, Qt::LeftButton, Qt::NoModifier, point(canvas, 110, 60));
    canvas->setZoom(0.02, canvas->rect().center());
    const QPoint start = point(canvas, 110, 60);
    const QPoint refused = start + QPoint(150, 150);
    drag(canvas, start, refused);
    QTRY_VERIFY(!apply->isEnabled());
    QCOMPARE(canvas->puppetWarpPinCountForTest(), qsizetype(2));
    drag(canvas, refused, start);
    QTRY_VERIFY(apply->isEnabled());
    QCOMPARE(canvas->puppetWarpPinCountForTest(), qsizetype(2));
    QTest::keyClick(canvas, Qt::Key_Escape);
}

void PuppetWarpTest::maskAndEffectPreview()
{
    auto* view = window_->activeView();
    const QString layer = QStringLiteral("1");
    QVERIFY(view->select_rect(20, 20, 70, 70, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::layer_mask_add_path(*view, layer, QStringLiteral("reveal-selection")));
    view->deselect();
    QVERIFY(pictura::mask_edit_target_set(*view, layer));
    QVERIFY(pictura::layer_mask_set_feather(*view, 5.0, true));
    QVERIFY(pictura::layer_style_set(*view, layer, QStringLiteral("dropShadow.on"), 1.0));
    QVERIFY(pictura::layer_style_set(*view, layer, QStringLiteral("dropShadow.size"), 8.0));
    pictura::layer_style_commit(*view, QStringLiteral("Layer Style"));
    for (bool maskOnly : {true, false}) {
        window_->selectLayerPath(layer);
        QVERIFY(pictura::mask_edit_target_set(*view, maskOnly ? layer : QString()));
        const QImage before = view->image();
        QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
        auto* canvas = window_->imageView();
        canvas->setZoom(1.0, canvas->rect().center());
        deform(canvas);
        QTRY_VERIFY(!canvas->puppetWarpPreviewForTest().isNull());
        const QImage preview = canvas->puppetWarpPreviewForTest();
        const QRect area = canvas->puppetWarpPreviewAreaForTest();
        auto* apply = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpApply"));
        QVERIFY(apply && apply->isEnabled());
        apply->click();
        QVERIFY(view->image() != before);
        QCOMPARE(preview.convertToFormat(QImage::Format_ARGB32_Premultiplied),
                 view->image().copy(area).convertToFormat(QImage::Format_ARGB32_Premultiplied));
        QVERIFY(view->undo());
        QCOMPARE(view->image(), before);
    }
}

void PuppetWarpTest::workspaceLeave()
{
    auto* view = window_->activeView();
    const QImage before = view->image();
    auto* tools = window_->findChild<pictura::ToolController*>();
    QVERIFY(tools);
    const auto restorePrompt = qScopeGuard([this, tools] {
        tools->setTransformDecisionPrompt([this]() { return pictura::askApplyTransform(window_.get()); });
    });
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    deform(window_->imageView());
    int asked = 0;
    tools->setTransformDecisionPrompt([&asked]() {
        ++asked;
        return pictura::TransformDecision::Cancel;
    });
    window_->setActiveTool(pictura::ToolId::Brush);
    QCOMPARE(asked, 1);
    QVERIFY(tools->puppetWarpActive());
    auto* page = window_->findChild<QWidget*>(QStringLiteral("puppetWarpOptions"));
    QVERIFY(page && page->isVisible());
    tools->setTransformDecisionPrompt([&asked]() {
        ++asked;
        return pictura::TransformDecision::DontApply;
    });
    window_->setActiveTool(pictura::ToolId::Brush);
    QCOMPARE(asked, 2);
    QVERIFY(!tools->puppetWarpActive());
    QCOMPARE(view->image(), before);
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    deform(window_->imageView());
    QVERIFY(window_->newDocument(QStringLiteral("Other"), 160, 120,
                                 QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* other = window_->activeView();
    QVERIFY(other && other != view);
    const QImage otherBefore = other->image();
    QTest::keyClick(window_->imageView(), Qt::Key_Return);
    QCOMPARE(other->image(), otherBefore);
}

void PuppetWarpTest::applyCancelUndo()
{
    auto* view = window_->activeView();
    const QImage before = view->image();
    const int history = view->history_count();
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    deform(window_->imageView());
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_count(), history);
    QTest::keyClick(window_->imageView(), Qt::Key_Escape);
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_count(), history);
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    deform(window_->imageView());
    QTest::keyClick(window_->imageView(), Qt::Key_Return);
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(view->image() != before);
    QVERIFY(view->undo());
    QCOMPARE(view->image(), before);
}

void PuppetWarpTest::refusedOrIdentityAddsNoHistory()
{
    auto* view = window_->activeView();
    const QImage before = view->image();
    const int history = view->history_count();
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    QTest::keyClick(window_->imageView(), Qt::Key_Return);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->image(), before);
    auto session = pictura::puppet_warp_begin(*view);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double pins[] = {40, 60, 40, 60, nan, 0, 110, 60, 100000, 100000, nan, 1};
    QCOMPARE(pictura::puppet_warp_configure(*session, ::rust::Slice<const double>(pins, 12),
                                            1, 1, 0), 0);
    QVERIFY(!pictura::puppet_warp_commit(*view, *session));
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->image(), before);
}


void PuppetWarpTest::staleTargetRefused()
{
    auto* view = window_->activeView();
    auto session = pictura::puppet_warp_begin(*view);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double pins[] = {40, 60, 40, 60, nan, 0, 110, 60, 125, 75, nan, 1};
    QCOMPARE(pictura::puppet_warp_configure(*session, ::rust::Slice<const double>(pins, 12),
                                            1, 1, 0), 2);
    QVERIFY(view->select_rect(5, 5, 10, 10, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::edit_fill(*view, qRgba(255, 0, 0, 255), -1,
                               QStringLiteral("normal"), 100, false));
    view->deselect();
    const QImage changed = view->image();
    const int history = view->history_count();
    QVERIFY(!pictura::puppet_warp_commit(*view, *session));
    QCOMPARE(view->image(), changed);
    QCOMPARE(view->history_count(), history);
}


void PuppetWarpTest::maskApplyUndo()
{
    auto* view = window_->activeView();
    const QString layer = QStringLiteral("1");
    const QImage colors = view->image();
    QVERIFY(view->select_rect(20, 20, 70, 70, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::layer_mask_add_path(*view, layer, QStringLiteral("reveal-selection")));
    view->deselect();
    QVERIFY(pictura::mask_edit_target_set(*view, layer));
    const QImage before = view->image();
    const int history = view->history_count();
    auto session = pictura::puppet_warp_begin(*view);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double pins[] = {30, 50, 30, 50, nan, 0, 80, 50, 100, 65, nan, 1};
    QCOMPARE(pictura::puppet_warp_configure(*session, ::rust::Slice<const double>(pins, 12),
                                            1, 1, 0), 2);
    QVERIFY(pictura::puppet_warp_commit(*view, *session));
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(view->image() != before);
    QVERIFY(pictura::layer_mask_set_enabled_path(*view, layer, false));
    QCOMPARE(view->image(), colors);
    if (view->history_count() > history + 1) {
        QVERIFY(view->undo());
    } else {
        QVERIFY(pictura::layer_mask_set_enabled_path(*view, layer, true));
    }
    QVERIFY(view->undo());
    QCOMPARE(view->image(), before);
}


void PuppetWarpTest::linkedMaskApplyUndo()
{
    auto* view = window_->activeView();
    QVERIFY(view->select_rect(20, 20, 70, 70, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::layer_mask_add_path(*view, QStringLiteral("1"), QStringLiteral("reveal-selection")));
    view->deselect();
    QVERIFY(pictura::mask_edit_target_set(*view, QString()));
    window_->selectLayerPath(QStringLiteral("1"));
    const QImage before = view->image();
    const int history = view->history_count();
    auto session = pictura::puppet_warp_begin(*view);
    QCOMPARE(pictura::puppet_warp_size(*session).size(), size_t(2));
    const double unused = 0;
    QCOMPARE(pictura::puppet_warp_configure(*session, ::rust::Slice<const double>(&unused, 0), 1, 1, 0), 1);
    const QImage initialPreview = pictura::puppet_warp_render(*session, 0, 0, 1.0, 160, 120);
    QVERIFY(!initialPreview.isNull());
    QCOMPARE(qAlpha(initialPreview.pixel(5, 25)), 0);
    QVERIFY(qAlpha(initialPreview.pixel(25, 25)) > 0);
    const double pins[] = {30, 50, 30, 50, 0, 0, 80, 50, 100, 65, 0, 1};
    QCOMPARE(pictura::puppet_warp_configure(*session, ::rust::Slice<const double>(pins, 12),
                                            1, 1, 0), 2);
    QVERIFY(pictura::puppet_warp_commit(*view, *session));
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(view->image() != before);
    QVERIFY(view->undo());
    QCOMPARE(view->image(), before);
}

void PuppetWarpTest::autoRotationGesture()
{
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    auto* canvas = window_->imageView();
    auto* angle = window_->findChild<QDoubleSpinBox*>(QStringLiteral("puppetWarpAngle"));
    QVERIFY(canvas && angle);
    deform(canvas);
    const QPoint ring = point(canvas, 125, 75) + QPoint(21, 0);
    drag(canvas, ring, ring + QPoint(0, 1), Qt::AltModifier);
    QVERIFY(angle->isEnabled());
    QVERIFY(qAbs(angle->value()) > 5.0);
    QTest::keyClick(canvas, Qt::Key_Escape);
}

void PuppetWarpTest::foldPreviewCommit()
{
    auto* view = window_->activeView();
    auto session = pictura::puppet_warp_begin(*view);
    const double pins[] = {20, 30, 130, 30, 0, 0, 130, 30, 20, 30, 0, 1,
                           20, 100, 20, 100, 0, 2, 130, 100, 130, 100, 0, 3};
    const double reordered[] = {130, 30, 20, 30, 0, 1, 20, 30, 130, 30, 0, 0,
                                20, 100, 20, 100, 0, 2, 130, 100, 130, 100, 0, 3};
    QCOMPARE(pictura::puppet_warp_configure(*session, ::rust::Slice<const double>(pins, 24),
                                            1, 1, 0), 2);
    auto bounds = pictura::puppet_warp_bounds(*session);
    QCOMPARE(bounds.size(), size_t(4));
    const QImage first = pictura::puppet_warp_render(*session, bounds[0], bounds[1], 1.0,
                                                     bounds[2], bounds[3]);
    QVERIFY(!first.isNull());
    QCOMPARE(first, pictura::puppet_warp_render(*session, bounds[0], bounds[1], 1.0,
                                                bounds[2], bounds[3]));
    QCOMPARE(pictura::puppet_warp_configure(*session, ::rust::Slice<const double>(reordered, 24),
                                            1, 1, 0), 2);
    bounds = pictura::puppet_warp_bounds(*session);
    const QImage front = pictura::puppet_warp_render(*session, bounds[0], bounds[1], 1.0,
                                                     bounds[2], bounds[3]);
    QVERIFY(front != first);
    QVERIFY(pictura::puppet_warp_commit(*view, *session));
    QImage expected(160, 120, QImage::Format_ARGB32_Premultiplied);
    expected.fill(Qt::white);
    QPainter painter(&expected);
    painter.drawImage(QPoint(bounds[0], bounds[1]), front);
    painter.end();
    QCOMPARE(view->image().convertToFormat(expected.format()), expected);
}

void PuppetWarpTest::samplingPreviewCommit()
{
    auto* view = window_->activeView();
    auto session = pictura::puppet_warp_begin(*view);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double pins[] = {30, 30, 30, 30, nan, 0, 110, 80, 121, 87, nan, 1};
    QCOMPARE(pictura::puppet_warp_configure(*session, ::rust::Slice<const double>(pins, 12),
                                            1, 1, 10), 2);
    const auto bounds = pictura::puppet_warp_bounds(*session);
    QCOMPARE(bounds.size(), size_t(4));
    const QImage preview = pictura::puppet_warp_render(*session, bounds[0], bounds[1], 1.0,
                                                       bounds[2], bounds[3]);
    QVERIFY(!preview.isNull());
    QVERIFY(pictura::puppet_warp_commit(*view, *session));
    QImage expected(160, 120, QImage::Format_ARGB32_Premultiplied);
    expected.fill(Qt::white);
    QPainter painter(&expected);
    painter.drawImage(QPoint(bounds[0], bounds[1]), preview);
    painter.end();
    QCOMPARE(view->image().convertToFormat(expected.format()), expected);
}

void PuppetWarpTest::nativeDepthTarget()
{
    auto* view = window_->activeView();
    QVERIFY(pictura::convert_image_depth(*view, 16));
    window_->registry()->refresh();
    const int history = view->history_count();
    const QImage before = view->image();
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    auto* canvas = window_->imageView();
    QVERIFY(canvas);
    deform(canvas);
    auto* apply = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpApply"));
    QVERIFY(apply && apply->isEnabled());
    apply->click();
    QCOMPARE(pictura::image_depth_bits(*view), 16);
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(view->image() != before);
    QVERIFY(view->undo());
    QCOMPARE(view->image(), before);

    QVERIFY(pictura::convert_image_depth(*view, 32));
    window_->registry()->refresh();
    const int deepHistory = view->history_count();
    const QImage deepBefore = view->image();
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    deform(canvas);
    apply = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpApply"));
    QVERIFY(apply && apply->isEnabled());
    apply->click();
    QCOMPARE(pictura::image_depth_bits(*view), 32);
    QCOMPARE(view->history_count(), deepHistory + 1);
    QVERIFY(view->image() != deepBefore);
    QVERIFY(view->undo());
    QCOMPARE(view->image(), deepBefore);
}

void PuppetWarpTest::vectorMaskTarget()
{
    auto* view = window_->activeView();
    const QString path = pictura::layer_selection_anchor(*view);
    QVERIFY(!path.isEmpty());
    QVERIFY(pictura::vector_mask_add(*view, QStringLiteral("reveal-all")));
    QVERIFY(pictura::paths_set_active(*view, -4));
    window_->registry()->refresh();
    auto* action = window_->registry()->action(QString::fromLatin1(kCommand));
    QVERIFY(action && action->isEnabled());
    const int history = view->history_count();
    const QImage before = view->image();
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    auto* canvas = window_->imageView();
    QVERIFY(canvas);
    deform(canvas);
    auto* apply = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpApply"));
    QVERIFY(apply && apply->isEnabled());
    apply->click();
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(pictura::vector_mask_present(*view));
    QVERIFY(view->undo());
    QCOMPARE(view->image(), before);
}

void PuppetWarpTest::smartObjectTarget()
{
    auto* view = window_->activeView();
    const QString path = pictura::layer_selection_anchor(*view);
    QVERIFY(!path.isEmpty());
    QVERIFY(view->convert_to_smart_object(path));
    window_->registry()->refresh();
    auto* action = window_->registry()->action(QString::fromLatin1(kCommand));
    QVERIFY(action && action->isEnabled());
    const int history = view->history_count();
    const QImage before = view->image();
    QVERIFY(window_->registry()->dispatch(QString::fromLatin1(kCommand)));
    auto* canvas = window_->imageView();
    QVERIFY(canvas);
    deform(canvas);
    auto* apply = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpApply"));
    QVERIFY(apply && apply->isEnabled());
    apply->click();
    QCOMPARE(view->history_count(), history + 1);
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 1);
    QCOMPARE(pictura::layer_smart_filter_name(*view, path, 0), QStringLiteral("Puppet Warp"));
    QVERIFY(view->image() != before);
    QVERIFY(view->undo());
    QCOMPARE(pictura::layer_smart_filter_count(*view, path), 0);
    QCOMPARE(view->image(), before);
}

void PuppetWarpTest::actionRecord()
{
    auto* view = window_->activeView();
    auto* registry = window_->registry();
    auto probe = pictura::puppet_warp_begin(*view);
    const auto frame = pictura::puppet_warp_frame(*probe);
    const auto size = pictura::puppet_warp_size(*probe);
    QCOMPARE(int(frame.size()), 4);
    QCOMPARE(int(size.size()), 2);
    QList<QPair<QString, QJsonObject>> recorded;
    registry->setRecordingSink([&recorded](const QString& id, const pictura::CommandParams& params) {
        recorded.append({id, params.values});
    });
    const auto unset = qScopeGuard([registry] { registry->setRecordingSink({}); });
    QVERIFY(registry->dispatch(QString::fromLatin1(kCommand)));
    deform(window_->imageView());
    QTest::keyClick(window_->imageView(), Qt::Key_Return);
    QVERIFY(registry->dispatch(QString::fromLatin1(kCommand)));
    deform(window_->imageView());
    QTest::keyClick(window_->imageView(), Qt::Key_Escape);
    QCOMPARE(recorded.size(), 1);
    QCOMPARE(recorded[0].first, QString::fromLatin1(kCommand));
    const QJsonObject params = recorded[0].second;
    QCOMPARE(params.value(QStringLiteral("version")).toInt(), 1);
    QCOMPARE(params.value(QStringLiteral("mode")).toInt(), 1);
    QCOMPARE(params.value(QStringLiteral("density")).toInt(), 1);
    const QJsonArray pins = params.value(QStringLiteral("pins")).toArray();
    QCOMPARE(pins.size(), 2);
    // Clicks land on whole widget pixels, so allow one document pixel.
    const auto near = [&](const QJsonArray& pin, int index, double document, int axis) {
        const double actual = pin.at(index).toDouble() * size[axis] + frame[axis];
        return std::abs(actual - document) <= 1.0;
    };
    const QJsonArray fixed = pins.at(0).toArray(), moved = pins.at(1).toArray();
    QVERIFY(near(fixed, 0, 40, 0) && near(fixed, 1, 60, 1));
    QVERIFY(near(moved, 0, 110, 0) && near(moved, 1, 60, 1));
    QVERIFY(near(moved, 2, 125, 0) && near(moved, 3, 75, 1));
    QVERIFY(fixed.at(4).isNull());
}

void PuppetWarpTest::actionReplay()
{
    auto* view = window_->activeView();
    auto* registry = window_->registry();
    pictura::CommandParams step;
    registry->setRecordingSink([&step](const QString&, const pictura::CommandParams& params) {
        step = params;
    });
    const auto unset = qScopeGuard([registry] { registry->setRecordingSink({}); });
    QVERIFY(registry->dispatch(QString::fromLatin1(kCommand)));
    deform(window_->imageView());
    QTest::keyClick(window_->imageView(), Qt::Key_Return);
    QVERIFY(!step.values.isEmpty());
    const QImage applied = view->image();
    QVERIFY(view->undo());
    const QImage before = view->image();
    registry->setRecordingSink({});
    QVERIFY2(registry->executeRecorded(QString::fromLatin1(kCommand), step),
             qPrintable(registry->lastError()));
    QVERIFY(view->image() != before);
    QVERIFY(maxChannelDiff(view->image(), applied) <= 1);
    // The replay replaced the undone state; one undo restores the source.
    QVERIFY(view->undo());
    QCOMPARE(view->image(), before);
    QVERIFY(!window_->findChild<QWidget*>(QStringLiteral("puppetWarpOptions"))->isVisible());
}

void PuppetWarpTest::actionModalReplay()
{
    auto* view = window_->activeView();
    auto* registry = window_->registry();
    const QImage before = view->image();
    const int history = view->history_count();
    pictura::CommandParams step{stepParams(view, {{40, 60, 40, 60}, {110, 60, 125, 75}}, 0, 2)};
    QVERIFY(!step.values.isEmpty());

    pictura::CommandParams cancelled = step;
    QTimer::singleShot(0, this, [this] { QTest::keyClick(window_->imageView(), Qt::Key_Escape); });
    QVERIFY(!registry->executeRecorded(QString::fromLatin1(kCommand), &cancelled,
                                       pictura::CommandMode::Modal));
    QVERIFY(registry->lastError().contains(QStringLiteral("cancelled")));
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_count(), history);

    bool seeded = false;
    QTimer::singleShot(0, this, [this, &seeded] {
        auto* mode = window_->findChild<QComboBox*>(QStringLiteral("puppetWarpMode"));
        auto* density = window_->findChild<QComboBox*>(QStringLiteral("puppetWarpDensity"));
        auto* apply = window_->findChild<QAbstractButton*>(QStringLiteral("puppetWarpApply"));
        seeded = mode && density && apply && mode->currentIndex() == 0
            && density->currentIndex() == 2 && apply->isEnabled();
        if (apply) apply->click();
    });
    pictura::CommandParams confirmed = step;
    QVERIFY2(registry->executeRecorded(QString::fromLatin1(kCommand), &confirmed,
                                       pictura::CommandMode::Modal),
             qPrintable(registry->lastError()));
    QVERIFY(seeded);
    QCOMPARE(view->history_count(), history + 1);
    QVERIFY(view->image() != before);
    QCOMPARE(confirmed.values.value(QStringLiteral("mode")).toInt(), 0);
    QCOMPARE(confirmed.values.value(QStringLiteral("density")).toInt(), 2);
    QCOMPARE(confirmed.values.value(QStringLiteral("pins")).toArray().size(), 2);
}

void PuppetWarpTest::actionReplayRefused()
{
    auto* view = window_->activeView();
    auto* registry = window_->registry();
    const QImage before = view->image();
    const int history = view->history_count();
    const QJsonObject good = stepParams(view, {{40, 60, 40, 60}, {110, 60, 125, 75}});
    QVERIFY(!good.isEmpty());
    const auto refused = [&](const QJsonObject& values, const char* reason) {
        const bool ok = registry->executeRecorded(QString::fromLatin1(kCommand),
                                                  pictura::CommandParams{values});
        const bool named = registry->lastError().contains(QString::fromLatin1(reason));
        if (ok || !named)
            qWarning().noquote() << "unexpected replay result:" << registry->lastError();
        return !ok && named && view->image() == before && view->history_count() == history;
    };
    QJsonObject newer = good;
    newer.insert(QStringLiteral("version"), 2);
    QVERIFY(refused(newer, "newer"));
    QJsonObject malformed = good;
    malformed.remove(QStringLiteral("pins"));
    QVERIFY(refused(malformed, "pins"));
    QVERIFY(refused(stepParams(view, {{40, 60, 40, 60}, {110, 60, 100000, 100000}}),
                    "do not fit"));
    QVERIFY(refused(stepParams(view, {{40, 60, 40, 60}, {110, 60, 110, 60}}), "unchanged"));
    QVERIFY(view->select_rect(10, 10, 30, 30, QStringLiteral("new"), 0.0));
    const int selected = view->history_count();
    const QImage selectedImage = view->image();
    const bool ok = registry->executeRecorded(QString::fromLatin1(kCommand),
                                              pictura::CommandParams{good});
    QVERIFY(!ok);
    QVERIFY(registry->lastError().contains(QStringLiteral("no eligible")));
    QCOMPARE(view->history_count(), selected);
    QCOMPARE(view->image(), selectedImage);
    view->deselect();
}

PICTURA_QT_TEST_MAIN(PuppetWarpTest)
#include "tst_puppet_warp.moc"
