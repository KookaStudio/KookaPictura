// Liquify's Advanced workspace: mesh files, mask sources, guides, Pin Edges,
// the live Reconstruct prompt, and the canvas gestures (#883).

#include <QtTest/QtTest>

#include <QtCore/QFile>
#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtGui/QMouseEvent>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>

#include "commands.h"
#include "dialogs.h"
#include "frame.h"
#include "liquify_canvas.h"
#include "liquify_dialog.h"
#include "preferences.h"
#include "api/document_bridge.h"
#include "api/filters_bridge.h"
#include "api/layers_bridge.h"

#include "qt_test_support.h"

using pictura::LiquifyCanvas;
using pictura::LiquifyDialog;

namespace {

enum Combine { Replace, AddTo, SubtractFrom, IntersectWith, Invert };
enum Source { SelectionSource, LayerMaskSource, TransparencySource, QuickMaskSource };

// A drag across the stripes, in layer pixels.
const QList<QPointF> kDrag = {QPointF(50, 60), QPointF(70, 60), QPointF(90, 62)};

void open(LiquifyDialog& dialog)
{
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.setAdvanced(true);
    dialog.canvas()->setFocus();
}

// The rendered preview once every queued render has landed.
QImage settled(LiquifyDialog& dialog)
{
    LiquifyCanvas* canvas = dialog.canvas();
    QCoreApplication::processEvents();
    if (!QTest::qWaitFor([canvas] { return !canvas->previewPendingForTest(); })) {
        return QImage();
    }
    return canvas->previewImage();
}

QAction* maskAction(const LiquifyDialog& dialog, int combine, int source)
{
    auto* button =
        dialog.findChild<QToolButton*>(QStringLiteral("liquifyMaskCombine%1").arg(combine));
    return button && button->menu() ? button->menu()->actions().value(source) : nullptr;
}

QCheckBox* check(const LiquifyDialog& dialog, const char* name)
{
    return dialog.findChild<QCheckBox*>(QString::fromLatin1(name));
}

QColor previewAt(const LiquifyDialog& dialog, const QImage& image, const QPointF& layer)
{
    return image.pixelColor((dialog.canvas()->toWidget(layer) * image.devicePixelRatio()).toPoint());
}

void mouse(QWidget* widget, QEvent::Type type, const QPointF& at, Qt::MouseButton button,
           Qt::MouseButtons buttons, Qt::KeyboardModifiers modifiers)
{
    QMouseEvent event(type, at, widget->mapToGlobal(at), button, buttons, modifiers);
    QApplication::sendEvent(widget, &event);
}

// Offscreen has no window manager to hand focus back when a prompt closes.
void pressUndo(LiquifyDialog& dialog)
{
    dialog.activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(&dialog));
    dialog.canvas()->setFocus();
    QTest::keyClick(&dialog, Qt::Key_Z, Qt::ControlModifier);
}

QDialog* reconstructPrompt()
{
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        if (widget->isVisible() && widget->windowTitle() == QStringLiteral("Revert Reconstruction")) {
            return qobject_cast<QDialog*>(widget);
        }
    }
    return nullptr;
}

} // namespace

class LiquifyWorkspaceTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void init();
    void advancedControlsStayOutOfBasicMode();
    void advancedModeFitsAShortScreen();
    void aSavedMeshLoadsBack();
    void aForeignMeshFileIsRefused();
    void aSelectionFreezesItsShape();
    void missingMaskSourcesAreDisabled();
    void meshLoadsAndMaskCombinesUndoSeparately();
    void undoWorksOverTheVisibleMainWindow();
    void quickMaskIsASourceAndSurvivesTheCommit();
    void showGuidesDrawsTheDocumentsGuides();
    void pinEdgesReachesTheBrush();
    void reconstructPreviewsItsAmount();
    void cancellingReconstructRestoresTheMesh();
    void altRightDragSizesTheBrush();
    void ctrlIsATemporaryZoomTool();

private:
    pictura::test::ScopedStateHome stateHome_;
    QTemporaryDir dir_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
    pictura::PictureView* view_ = nullptr;
};

void LiquifyWorkspaceTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(dir_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
}

// Every function gets its own document of vertical stripes.
void LiquifyWorkspaceTest::init()
{
    QImage stripes(160, 120, QImage::Format_RGB32);
    for (int y = 0; y < stripes.height(); ++y) {
        for (int x = 0; x < stripes.width(); ++x) {
            stripes.setPixelColor(x, y, (x / 6) % 2 ? QColor(230, 40, 60) : QColor(20, 90, 200));
        }
    }
    const QString path =
        dir_.filePath(QStringLiteral("%1.png").arg(QLatin1String(QTest::currentTestFunction())));
    QVERIFY(stripes.save(path) && window_->openDocumentAtPath(path));
    view_ = window_->activeView();
    QVERIFY(view_ != nullptr);
}

void LiquifyWorkspaceTest::advancedControlsStayOutOfBasicMode()
{
    pictura::add_guide(*view_, true, 40.0);
    LiquifyDialog dialog(view_, QStringLiteral("stripes"));
    open(dialog);
    const char* names[] = {"liquifySaveMesh", "liquifyLoadMesh", "liquifyMaskCombine0",
                           "liquifyShowGuides", "liquifyPinEdges"};
    for (const char* name : names) {
        QVERIFY2(dialog.findChild<QWidget*>(QString::fromLatin1(name))->isVisible(), name);
    }
    QVERIFY(!check(dialog, "liquifyShowGuides")->isChecked());
    QVERIFY(!check(dialog, "liquifyPinEdges")->isChecked());
    check(dialog, "liquifyShowGuides")->setChecked(true);
    check(dialog, "liquifyPinEdges")->setChecked(true);
    dialog.setAdvanced(false);
    for (const char* name : names) {
        QVERIFY2(!dialog.findChild<QWidget*>(QString::fromLatin1(name))->isVisible(), name);
    }
    // Nothing hidden stays in force.
    QVERIFY(!check(dialog, "liquifyShowGuides")->isChecked());
    QVERIFY(!check(dialog, "liquifyPinEdges")->isChecked());
    dialog.reject();
}

void LiquifyWorkspaceTest::advancedModeFitsAShortScreen()
{
    LiquifyDialog dialog(view_, QStringLiteral("stripes"));
    open(dialog);
    QCoreApplication::processEvents();
    QVERIFY2(dialog.minimumSizeHint().height() <= 700,
             qPrintable(QString::number(dialog.minimumSizeHint().height())));
    dialog.reject();
}

void LiquifyWorkspaceTest::aSavedMeshLoadsBack()
{
    LiquifyDialog dialog(view_, QStringLiteral("stripes"));
    open(dialog);
    const QImage plain = settled(dialog);
    dialog.canvas()->strokeForTest(kDrag);
    const QImage warped = settled(dialog);
    QVERIFY(warped != plain);

    const QString path = dir_.filePath(QStringLiteral("warp.msh"));
    const auto choose = [path](QWidget*, const QString&, const QString&, const QStringList&,
                               QString*) { return path; };
    pictura::setSaveFileNameProviderForTest(choose);
    pictura::setOpenFileNameProviderForTest(choose);
    dialog.findChild<QPushButton*>(QStringLiteral("liquifySaveMesh"))->click();
    QVERIFY(QFile::exists(path));
    dialog.findChild<QPushButton*>(QStringLiteral("liquifyRestoreAll"))->click();
    QCOMPARE(settled(dialog), plain);
    dialog.findChild<QPushButton*>(QStringLiteral("liquifyLoadMesh"))->click();
    QCOMPARE(settled(dialog), warped);
    pictura::setSaveFileNameProviderForTest({});
    pictura::setOpenFileNameProviderForTest({});
    QVERIFY(!dialog.saveMeshFile(dir_.filePath(QStringLiteral("missing/warp.msh"))));
    dialog.reject();
}

void LiquifyWorkspaceTest::aForeignMeshFileIsRefused()
{
    LiquifyDialog dialog(view_, QStringLiteral("stripes"));
    open(dialog);
    dialog.canvas()->strokeForTest(kDrag);
    const QImage warped = settled(dialog);
    const QString foreign = dir_.filePath(QStringLiteral("foreign.msh"));
    const auto write = [&foreign](const QByteArray& bytes) {
        QFile file(foreign);
        return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
    };
    QVERIFY(write("another program's mesh"));
    QVERIFY(dialog.loadMeshFile(foreign).contains(QStringLiteral("not a Kooka Pictura")));
    QVERIFY(write(QByteArray("KPLQMESH\x02\0\0\0", 12)));
    QVERIFY(dialog.loadMeshFile(foreign).contains(QStringLiteral("newer version")));
    QVERIFY(write(QByteArray("KPLQMESH\x01\0\0\0", 12)));
    QVERIFY(dialog.loadMeshFile(foreign).contains(QStringLiteral("damaged")));
    QVERIFY(dialog.loadMeshFile(dir_.filePath(QStringLiteral("absent.msh")))
                .contains(QStringLiteral("could not be read")));
    QCOMPARE(settled(dialog), warped);

    // The button reports it too.
    pictura::setOpenFileNameProviderForTest(
        [foreign](QWidget*, const QString&, const QString&, const QStringList&, QString*) {
            return foreign;
        });
    QString shown;
    QTimer::singleShot(0, [&shown] {
        if (auto* box = qobject_cast<QMessageBox*>(QApplication::activeModalWidget())) {
            shown = box->text();
            box->accept();
        }
    });
    dialog.findChild<QPushButton*>(QStringLiteral("liquifyLoadMesh"))->click();
    pictura::setOpenFileNameProviderForTest({});
    QVERIFY2(shown.contains(QStringLiteral("damaged")), qPrintable(shown));
    dialog.reject();
}

void LiquifyWorkspaceTest::aSelectionFreezesItsShape()
{
    QVERIFY(view_->select_ellipse(20, 20, 80, 80, QStringLiteral("new"), 0.0));
    LiquifyDialog dialog(view_, QStringLiteral("stripes"));
    open(dialog);
    const QImage plain = settled(dialog);
    check(dialog, "liquifyShowMask")->setChecked(true);
    QCOMPARE(settled(dialog), plain);
    QAction* replace = maskAction(dialog, Replace, SelectionSource);
    QVERIFY(replace && replace->isEnabled());
    replace->trigger();
    const QImage frozen = settled(dialog);
    const QPointF centre(60, 60);
    const QPointF corner(23, 23);
    QVERIFY(previewAt(dialog, frozen, centre) != previewAt(dialog, plain, centre));
    QCOMPARE(previewAt(dialog, frozen, corner), previewAt(dialog, plain, corner));

    // Subtracting the same selection thaws it again.
    maskAction(dialog, SubtractFrom, SelectionSource)->trigger();
    QCOMPARE(settled(dialog), plain);
    dialog.reject();
}

void LiquifyWorkspaceTest::missingMaskSourcesAreDisabled()
{
    const auto offered = [this](const QList<bool>& expected) {
        LiquifyDialog dialog(view_, QStringLiteral("stripes"));
        QVERIFY(dialog.ready());
        for (int combine = Replace; combine <= Invert; ++combine) {
            for (int source = SelectionSource; source <= QuickMaskSource; ++source) {
                QAction* action = maskAction(dialog, combine, source);
                QVERIFY(action != nullptr);
                QVERIFY2(action->isEnabled() == expected.at(source), qPrintable(action->text()));
            }
        }
    };
    // The Background has no transparency, and nothing else exists yet.
    offered({false, false, false, false});
    QVERIFY(!QTest::currentTestFailed());
    // A layer over it carries transparency.
    QVERIFY(view_->duplicate_layer(0) >= 0);
    offered({false, false, true, false});
    QVERIFY(!QTest::currentTestFailed());
    QVERIFY(pictura::layer_mask_add(*view_, QStringLiteral("reveal-all")));
    // Edit the layer, not the mask just added.
    QVERIFY(pictura::mask_edit_target_set(*view_, QString()));
    offered({false, true, true, false});
}

void LiquifyWorkspaceTest::meshLoadsAndMaskCombinesUndoSeparately()
{
    QVERIFY(view_->select_ellipse(20, 20, 80, 80, QStringLiteral("new"), 0.0));
    LiquifyDialog dialog(view_, QStringLiteral("stripes"));
    open(dialog);
    check(dialog, "liquifyShowMask")->setChecked(true);
    const QString path = dir_.filePath(QStringLiteral("undo.msh"));
    dialog.canvas()->strokeForTest(kDrag);
    QVERIFY(dialog.saveMeshFile(path));
    QTest::keyClick(&dialog, Qt::Key_Z, Qt::ControlModifier);
    QVERIFY(!pictura::liquify_distorted());
    const QImage plain = settled(dialog);

    QCOMPARE(dialog.loadMeshFile(path), QString());
    const QImage loaded = settled(dialog);
    maskAction(dialog, AddTo, SelectionSource)->trigger();
    QVERIFY(settled(dialog) != loaded);
    QTest::keyClick(&dialog, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(settled(dialog), loaded);
    QTest::keyClick(&dialog, Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(settled(dialog), plain);
    dialog.reject();
}

// Edit > Undo is an application-wide shortcut, live while its window shows and
// the document has something to undo.
void LiquifyWorkspaceTest::undoWorksOverTheVisibleMainWindow()
{
    window_->show();
    QVERIFY(QTest::qWaitForWindowExposed(window_.get()));
    QVERIFY(view_->select_rect(0, 0, 80, 120, QStringLiteral("new"), 0.0));
    view_->deselect();
    window_->refresh();
    const QAction* undo =
        window_->registry()->action(QLatin1String(pictura::command_ids::EditUndo));
    QVERIFY(undo && undo->isEnabled());
    bool stroked = false;
    bool undone = false;
    bool redone = false;
    QTimer::singleShot(0, [&] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<LiquifyDialog*>(widget);
            if (!dialog || !dialog->isVisible()) {
                continue;
            }
            dialog->canvas()->strokeForTest(kDrag);
            stroked = pictura::liquify_distorted();
            // Shortcuts follow the active window, which the main window still is.
            QVERIFY(QTest::qWaitFor([dialog] {
                dialog->activateWindow();
                return QApplication::activeWindow() == dialog;
            }));
            pressUndo(*dialog);
            undone = !pictura::liquify_distorted();
            QTest::keyClick(dialog, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
            redone = pictura::liquify_distorted();
            dialog->accept();
        }
    });
    const QImage before = view_->image();
    QVERIFY(window_->registry()->dispatch(pictura::commandIdForPath(
        {QStringLiteral("Filter"), QStringLiteral("Liquify…")})));
    QVERIFY(stroked);
    QVERIFY(undone);
    QVERIFY(redone);
    QVERIFY(view_->image() != before);
    // The main window has its own Ctrl+Z back.
    window_->activateWindow();
    QVERIFY(QTest::qWaitForWindowActive(window_.get()));
    QTest::keyClick(window_.get(), Qt::Key_Z, Qt::ControlModifier);
    QCOMPARE(view_->image(), before);
    window_->hide();
}

void LiquifyWorkspaceTest::quickMaskIsASourceAndSurvivesTheCommit()
{
    // The left half is the Quick Mask's selected area.
    QVERIFY(view_->select_rect(0, 0, 80, 120, QStringLiteral("new"), 0.0));
    QVERIFY(pictura::quick_mask_set(*view_, true));
    const auto maskIntact = [this] {
        return pictura::quick_mask_active(*view_) &&
               pictura::quick_mask_coverage(*view_, 20, 60) == 255 &&
               pictura::quick_mask_coverage(*view_, 140, 60) == 0;
    };
    QVERIFY(maskIntact());
    const int history = view_->history_count();
    const QImage before = view_->image();

    bool offered = false;
    QTimer::singleShot(0, [&offered] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            auto* dialog = qobject_cast<LiquifyDialog*>(widget);
            if (!dialog || !dialog->isVisible()) {
                continue;
            }
            dialog->setAdvanced(true);
            QAction* replace = maskAction(*dialog, Replace, QuickMaskSource);
            offered = replace && replace->isEnabled();
            if (offered) {
                replace->trigger();
            }
            dialog->canvas()->strokeForTest({QPointF(40, 60), QPointF(130, 60)});
            dialog->accept();
        }
    });
    QVERIFY(window_->registry()->dispatch(pictura::commandIdForPath(
        {QStringLiteral("Filter"), QStringLiteral("Liquify…")})));
    QVERIFY(offered);
    QCOMPARE(view_->history_count(), history + 1);
    QVERIFY(maskIntact());
    const QImage after = view_->image();
    bool freeMoved = false;
    for (int y = 0; y < after.height(); ++y) {
        for (int x = 0; x < after.width(); ++x) {
            if (after.pixel(x, y) == before.pixel(x, y)) {
                continue;
            }
            // The mesh eases across its last nodes before the frozen border.
            QVERIFY2(x >= 76, qPrintable(QStringLiteral("frozen pixel %1,%2 moved").arg(x).arg(y)));
            freeMoved = true;
        }
    }
    QVERIFY(freeMoved);
    view_->undo();
    QCOMPARE(view_->image(), before);
    QVERIFY(maskIntact());
    view_->redo();
    QCOMPARE(view_->image(), after);
    QVERIFY(maskIntact());
}

void LiquifyWorkspaceTest::showGuidesDrawsTheDocumentsGuides()
{
    {
        LiquifyDialog dialog(view_, QStringLiteral("stripes"));
        QVERIFY(!check(dialog, "liquifyShowGuides")->isEnabled());
    }
    QVERIFY(pictura::add_guide(*view_, true, 40.0) >= 0);
    LiquifyDialog dialog(view_, QStringLiteral("stripes"));
    open(dialog);
    settled(dialog);
    LiquifyCanvas* canvas = dialog.canvas();
    const QImage plain = canvas->grab().toImage();
    const QColor colour(pictura::loadPreferences().guideColor);
    QVERIFY(colour.isValid());
    const auto guideAt = [&](double layerX) {
        const QImage shot = canvas->grab().toImage();
        const QPointF at = canvas->toWidget(QPointF(layerX, 60));
        const double dpr = shot.devicePixelRatio();
        return shot.pixelColor(int((std::floor(at.x()) + 0.5) * dpr), int(at.y() * dpr)).rgb() ==
               colour.rgb();
    };
    QVERIFY(!guideAt(40.0));
    check(dialog, "liquifyShowGuides")->setChecked(true);
    QVERIFY(guideAt(40.0));
    QVERIFY(!guideAt(50.0));
    canvas->setZoom(4.0);
    settled(dialog);
    QVERIFY(guideAt(40.0));
    canvas->setZoom(1.0);
    settled(dialog);
    check(dialog, "liquifyShowGuides")->setChecked(false);
    QCOMPARE(canvas->grab().toImage(), plain);
    dialog.reject();
}

void LiquifyWorkspaceTest::pinEdgesReachesTheBrush()
{
    LiquifyDialog dialog(view_, QStringLiteral("stripes"));
    open(dialog);
    const QImage plain = settled(dialog);
    const QList<QPointF> acrossTheEdge = {QPointF(4, 60), QPointF(40, 60)};
    const auto borderMoved = [&](const QImage& image) {
        for (int y = 0; y < 120; ++y) {
            const QPointF at(0.5, y + 0.5);
            if (previewAt(dialog, image, at) != previewAt(dialog, plain, at)) {
                return true;
            }
        }
        return false;
    };
    // Turning it on leaves the unpinned stroke as it is.
    dialog.canvas()->strokeForTest(acrossTheEdge);
    const QImage free = settled(dialog);
    check(dialog, "liquifyPinEdges")->setChecked(true);
    QCOMPARE(settled(dialog), free);
    QVERIFY(free != plain);
    dialog.findChild<QPushButton*>(QStringLiteral("liquifyRestoreAll"))->click();
    dialog.canvas()->strokeForTest(acrossTheEdge);
    const QImage pinned = settled(dialog);
    QVERIFY(pinned != plain);
    QVERIFY(pinned != free);
    QVERIFY(!borderMoved(pinned));
    dialog.reject();
}

void LiquifyWorkspaceTest::reconstructPreviewsItsAmount()
{
    LiquifyDialog dialog(view_, QStringLiteral("stripes"));
    open(dialog);
    const QImage plain = settled(dialog);
    dialog.canvas()->strokeForTest(kDrag);
    const QImage warped = settled(dialog);
    QImage atHundred;
    QImage atHalf;
    QImage atZero;
    QTimer::singleShot(0, [&] {
        QDialog* prompt = reconstructPrompt();
        if (!prompt) {
            return;
        }
        auto* amount = prompt->findChild<QSpinBox*>(QStringLiteral("liquifyReconstructAmount"));
        atHundred = settled(dialog);
        amount->setValue(0);
        atZero = settled(dialog);
        amount->setValue(50);
        atHalf = settled(dialog);
        prompt->accept();
    });
    dialog.findChild<QPushButton*>(QStringLiteral("liquifyReconstruct"))->click();
    QCOMPARE(atHundred, plain);
    QCOMPARE(atZero, warped);
    QVERIFY(!atHalf.isNull() && atHalf != plain && atHalf != warped);
    QCOMPARE(settled(dialog), atHalf);
    // The whole prompt is one undo step.
    pressUndo(dialog);
    QCOMPARE(settled(dialog), warped);
    dialog.reject();
}

void LiquifyWorkspaceTest::cancellingReconstructRestoresTheMesh()
{
    LiquifyDialog dialog(view_, QStringLiteral("stripes"));
    open(dialog);
    const QImage plain = settled(dialog);
    dialog.canvas()->strokeForTest(kDrag);
    const QImage warped = settled(dialog);
    bool prompted = false;
    QTimer::singleShot(0, [&prompted] {
        if (QDialog* prompt = reconstructPrompt()) {
            prompted = true;
            prompt->findChild<QSpinBox*>(QStringLiteral("liquifyReconstructAmount"))->setValue(70);
            prompt->reject();
        }
    });
    dialog.findChild<QPushButton*>(QStringLiteral("liquifyReconstruct"))->click();
    QVERIFY(prompted);
    QCOMPARE(settled(dialog), warped);
    pressUndo(dialog);
    QCOMPARE(settled(dialog), plain);
    dialog.reject();
}

void LiquifyWorkspaceTest::altRightDragSizesTheBrush()
{
    LiquifyDialog dialog(view_, QStringLiteral("stripes"));
    open(dialog);
    LiquifyCanvas* canvas = dialog.canvas();
    auto* size = dialog.findChild<QSpinBox*>(QStringLiteral("liquifySize"));
    QCOMPARE(size->value(), 100);
    const QPointF at = canvas->toWidget(QPointF(60, 60));
    const auto drag = [&](double dx) {
        mouse(canvas, QEvent::MouseButtonPress, at, Qt::RightButton, Qt::RightButton,
              Qt::AltModifier);
        mouse(canvas, QEvent::MouseMove, at + QPointF(dx, 0), Qt::NoButton, Qt::RightButton,
              Qt::AltModifier);
        mouse(canvas, QEvent::MouseButtonRelease, at + QPointF(dx, 0), Qt::RightButton,
              Qt::NoButton, Qt::AltModifier);
    };
    drag(20.0);
    QCOMPARE(size->value(), 140);
    // At 200% the same drag covers half the layer pixels.
    canvas->setZoom(2.0);
    drag(20.0);
    QCOMPARE(size->value(), 160);
    drag(-500.0);
    QCOMPARE(size->value(), 1);
    // The drag is over: a plain move sizes nothing.
    mouse(canvas, QEvent::MouseMove, at + QPointF(50, 0), Qt::NoButton, Qt::NoButton,
          Qt::NoModifier);
    QCOMPARE(size->value(), 1);
    QVERIFY(!pictura::liquify_distorted());

    // A release that never arrives ends the drag at the next event.
    const auto press = [&] {
        mouse(canvas, QEvent::MouseButtonPress, at, Qt::RightButton, Qt::RightButton,
              Qt::AltModifier);
    };
    press();
    mouse(canvas, QEvent::MouseMove, at + QPointF(50, 0), Qt::NoButton, Qt::NoButton,
          Qt::NoModifier);
    QCOMPARE(size->value(), 1);
    size->setValue(100);
    press();
    mouse(canvas, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
    mouse(canvas, QEvent::MouseMove, at + QPointF(20, 0), Qt::NoButton, Qt::LeftButton,
          Qt::NoModifier);
    mouse(canvas, QEvent::MouseButtonRelease, at + QPointF(20, 0), Qt::LeftButton, Qt::NoButton,
          Qt::NoModifier);
    QCOMPARE(size->value(), 100);
    QVERIFY(pictura::liquify_distorted());
    dialog.reject();
}

void LiquifyWorkspaceTest::ctrlIsATemporaryZoomTool()
{
    LiquifyDialog dialog(view_, QStringLiteral("stripes"));
    open(dialog);
    LiquifyCanvas* canvas = dialog.canvas();
    const auto click = [&](Qt::KeyboardModifiers modifiers) {
        const QPointF at = canvas->toWidget(QPointF(60, 60));
        mouse(canvas, QEvent::MouseButtonPress, at, Qt::LeftButton, Qt::LeftButton, modifiers);
        mouse(canvas, QEvent::MouseMove, at + QPointF(15, 0), Qt::NoButton, Qt::LeftButton,
              modifiers);
        mouse(canvas, QEvent::MouseButtonRelease, at + QPointF(15, 0), Qt::LeftButton,
              Qt::NoButton, modifiers);
    };
    click(Qt::ControlModifier);
    QCOMPARE(canvas->zoom(), 2.0);
    click(Qt::ControlModifier | Qt::AltModifier);
    QCOMPARE(canvas->zoom(), 1.0);
    QVERIFY(!pictura::liquify_distorted());
    QCOMPARE(dialog.tool(), int(LiquifyDialog::ForwardWarp));
    // Without Ctrl the same drag is a stroke again.
    click(Qt::NoModifier);
    QCOMPARE(canvas->zoom(), 1.0);
    QVERIFY(pictura::liquify_distorted());
    dialog.reject();
}

PICTURA_QT_TEST_MAIN(LiquifyWorkspaceTest)
#include "tst_liquify_workspace.moc"
