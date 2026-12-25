#include <QtTest/QtTest>

#include <QtCore/QTemporaryDir>
#include <QtCore/QTimer>
#include <QtGui/QImage>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QToolButton>

#include "commands.h"
#include "filter_commands.h"
#include "frame.h"
#include "liquify_canvas.h"
#include "liquify_dialog.h"
#include "api/filters_bridge.h"

#include "qt_test_support.h"
#include "filter_preview_watchdog.h"

using pictura::LiquifyDialog;

namespace {

const QStringList kLiquifyPath = {QStringLiteral("Filter"), QStringLiteral("Liquify…")};

LiquifyDialog* openLiquifyDialog()
{
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        if (auto* dialog = qobject_cast<LiquifyDialog*>(widget); dialog && dialog->isVisible()) {
            return dialog;
        }
    }
    return nullptr;
}

QToolButton* toolButton(const LiquifyDialog& dialog, int tool)
{
    return dialog.findChild<QToolButton*>(QStringLiteral("liquifyTool%1").arg(tool));
}

// A drag across the stripes, in layer pixels.
const QList<QPointF> kDrag = {QPointF(50, 60), QPointF(70, 60), QPointF(90, 62)};

} // namespace

class LiquifyDialogTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void menuRowIsLiveWithItsShortcut();
    void basicModeShowsCs6sShortColumn();
    void advancedModeAddsTheRest();
    void opensAtActualPixels();
    void zoomMenuOffersCs6Levels();
    void aMagnifiedViewIsSmooth();
    void toolShortcutsFollowTheMode();
    void aDragDistortsThePreviewNotTheDocument();
    void undoAndRedoStepThroughStrokes();
    void undoRestoresTheFreezeMask();
    void emptyUndoAndRedoAreNoOps();
    void restoreAllAndReconstructUndoTheDistortion();
    void aFrozenLayerTakesNoDistortion();
    void cancelLeavesTheDocumentAndHistory();
    void anUndistortedOkRecordsNothing();
    void okCommitsOneFilterState();
    void loadLastMeshReappliesTheCommittedMesh();
    void lastFilterSettingsReopensWithTheMesh();
    void viewOptionsFollowCs6();
    void showMeshTracesTheDistortion();
    void showBackdropLaysOtherLayersOverOrUnder();
    void blendBackdropMultipliesTheLayer();
    void backdropDropsStaleAndClosedWork();
    void aSelectionConfinesThePreviewAndCommitToItsBounds();
    void aNonRectangularSelectionProcessesItsBoundingBox();
    void staleOrClosedOriginIsRefused();

private:
    pictura::test::ScopedStateHome stateHome_;
    QTemporaryDir dir_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void LiquifyDialogTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    QVERIFY(dir_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    // Vertical stripes: any sideways push shows.
    QImage stripes(160, 120, QImage::Format_RGB32);
    for (int y = 0; y < stripes.height(); ++y) {
        for (int x = 0; x < stripes.width(); ++x) {
            stripes.setPixelColor(x, y, (x / 6) % 2 ? QColor(230, 40, 60) : QColor(20, 90, 200));
        }
    }
    const QString path = dir_.filePath(QStringLiteral("stripes.png"));
    QVERIFY(stripes.save(path) && window_->openDocumentAtPath(path));
    QVERIFY(window_->activeView() != nullptr);
}

void LiquifyDialogTest::menuRowIsLiveWithItsShortcut()
{
    const pictura::FilterCommandSpec* spec = pictura::filterCommandForPath(kLiquifyPath);
    QVERIFY(spec != nullptr);
    QCOMPARE(spec->kind, QStringLiteral("liquify"));
    QVERIFY(pictura::filter_kind_supported(spec->kind));
    QCOMPARE(pictura::filter_param_arity(spec->kind), 1);
    const QString id = pictura::commandIdForPath(kLiquifyPath);
    QAction* action = window_->registry()->action(id);
    QVERIFY(action != nullptr);
    QVERIFY(action->isEnabled());
    QCOMPARE(action->shortcut(), QKeySequence(QStringLiteral("Shift+Ctrl+X")));
}

void LiquifyDialogTest::basicModeShowsCs6sShortColumn()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    QVERIFY(dialog.ready());
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    QVERIFY2(dialog.windowTitle().startsWith(QStringLiteral("Liquify (stripes.png @ ")),
             qPrintable(dialog.windowTitle()));
    QVERIFY(!dialog.advanced());
    for (int tool : {LiquifyDialog::ForwardWarp, LiquifyDialog::Reconstruct, LiquifyDialog::Pucker,
                     LiquifyDialog::Bloat, LiquifyDialog::PushLeft, LiquifyDialog::Hand,
                     LiquifyDialog::Zoom}) {
        QVERIFY2(toolButton(dialog, tool)->isVisible(), qPrintable(QString::number(tool)));
    }
    for (int tool : {LiquifyDialog::Twirl, LiquifyDialog::Mirror, LiquifyDialog::Turbulence,
                     LiquifyDialog::Freeze, LiquifyDialog::Thaw}) {
        QVERIFY2(!toolButton(dialog, tool)->isVisible(), qPrintable(QString::number(tool)));
    }
    QCOMPARE(toolButton(dialog, LiquifyDialog::Pucker)->toolTip(), QStringLiteral("Pucker Tool (S)"));
    QCOMPARE(dialog.tool(), int(LiquifyDialog::ForwardWarp));
    auto* size = dialog.findChild<QSpinBox*>(QStringLiteral("liquifySize"));
    auto* pressure = dialog.findChild<QSpinBox*>(QStringLiteral("liquifyPressure"));
    QVERIFY(size && pressure);
    QCOMPARE(size->value(), 100);
    QCOMPARE(size->maximum(), 15000);
    QCOMPARE(pressure->value(), 100);
    QVERIFY(size->isVisible() && pressure->isVisible());
    QVERIFY(!dialog.findChild<QSpinBox*>(QStringLiteral("liquifyDensity"))->isVisible());
    QCOMPARE(dialog.findChild<QGroupBox*>(QStringLiteral("liquifyToolOptions"))->title(),
             QStringLiteral("Brush Tool Options"));
    QVERIFY(dialog.findChild<QPushButton*>(QStringLiteral("liquifyRestoreAll"))->isVisible());
    QVERIFY(!dialog.findChild<QPushButton*>(QStringLiteral("liquifyReconstruct"))->isVisible());
    // No earlier OK has kept a mesh in this run yet.
    QVERIFY(!dialog.findChild<QPushButton*>(QStringLiteral("liquifyLoadLastMesh"))->isEnabled());
    dialog.reject();
}

void LiquifyDialogTest::advancedModeAddsTheRest()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.findChild<QCheckBox*>(QStringLiteral("liquifyAdvanced"))->setChecked(true);
    QVERIFY(dialog.advanced());
    for (int tool = LiquifyDialog::ForwardWarp; tool <= LiquifyDialog::Zoom; ++tool) {
        QVERIFY2(toolButton(dialog, tool)->isVisible(), qPrintable(QString::number(tool)));
    }
    for (const char* name : {"liquifyDensity", "liquifyRate", "liquifyJitter"}) {
        QVERIFY2(dialog.findChild<QSpinBox*>(QString::fromLatin1(name))->isVisible(), name);
    }
    QCOMPARE(dialog.findChild<QSpinBox*>(QStringLiteral("liquifyDensity"))->value(), 50);
    QCOMPARE(dialog.findChild<QSpinBox*>(QStringLiteral("liquifyRate"))->value(), 80);
    QVERIFY(dialog.findChild<QPushButton*>(QStringLiteral("liquifyReconstruct"))->isVisible());
    QVERIFY(dialog.findChild<QPushButton*>(QStringLiteral("liquifyMaskAll"))->isVisible());
    QVERIFY(dialog.findChild<QCheckBox*>(QStringLiteral("liquifyShowMask"))->isVisible());

    // Back to Basic with an Advanced-only tool picks Forward Warp.
    dialog.selectTool(LiquifyDialog::Mirror);
    dialog.setAdvanced(false);
    QCOMPARE(dialog.tool(), int(LiquifyDialog::ForwardWarp));
    dialog.reject();
}

void LiquifyDialogTest::opensAtActualPixels()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    QCOMPARE(dialog.canvas()->zoom(), 1.0);
    QCOMPARE(dialog.windowTitle(), QStringLiteral("Liquify (stripes.png @ 100%)"));
    dialog.reject();
}

void LiquifyDialogTest::zoomMenuOffersCs6Levels()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    QObject owner;
    const QList<QAction*> actions = dialog.canvas()->zoomMenuActions(&owner);
    QStringList labels;
    for (QAction* action : actions) {
        labels.append(action->isSeparator() ? QStringLiteral("-") : action->text());
    }
    QCOMPARE(labels, QStringList({"6%", "12%", "25%", "33%", "50%", "66%", "-", "100%", "-",
                                  "200%", "300%", "400%", "600%", "800%", "1000%", "1200%",
                                  "1600%", "-", "Actual Pixels", "Fit in View", "Fit on Screen"}));
    auto trigger = [&](const QString& text) {
        for (QAction* action : actions) {
            if (action->text() == text) {
                action->trigger();
            }
        }
    };
    trigger(QStringLiteral("400%"));
    QCOMPARE(dialog.canvas()->zoom(), 4.0);
    QVERIFY(dialog.windowTitle().endsWith(QStringLiteral("@ 400%)")));
    trigger(QStringLiteral("Actual Pixels"));
    QCOMPARE(dialog.canvas()->zoom(), 1.0);
    // The 160 px layer fits a larger frame: Fit on Screen magnifies it, Fit in
    // View stops at 100%.
    trigger(QStringLiteral("Fit on Screen"));
    QVERIFY(dialog.canvas()->zoom() > 1.0);
    trigger(QStringLiteral("Fit in View"));
    QCOMPARE(dialog.canvas()->zoom(), 1.0);
    dialog.reject();
}

void LiquifyDialogTest::aMagnifiedViewIsSmooth()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    pictura::LiquifyCanvas* canvas = dialog.canvas();
    canvas->setZoom(8.0);
    // Across a stripe edge at 800% the view blends, rather than jumping from
    // one colour to the other in 8 px blocks.
    QTRY_VERIFY(!canvas->previewPendingForTest());
    const QImage view = canvas->previewImage().convertToFormat(QImage::Format_RGB32);
    const double dpr = view.devicePixelRatio();
    // The stripe edge nearest the middle of the frame.
    const QPointF middle = canvas->toLayer(QPointF(canvas->width() / 2.0, canvas->height() / 2.0));
    const double edgeX = std::round(middle.x() / 6.0) * 6.0;
    const QPointF edge = canvas->toWidget(QPointF(edgeX, middle.y())) * dpr;
    QSet<QRgb> colours;
    for (int dx = -8; dx <= 8; ++dx) {
        colours.insert(view.pixel(static_cast<int>(edge.x()) + dx, static_cast<int>(edge.y())));
    }
    QVERIFY2(colours.size() >= 6, qPrintable(QString::number(colours.size())));
    dialog.reject();
}

void LiquifyDialogTest::toolShortcutsFollowTheMode()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.canvas()->setFocus();
    QTest::keyClick(&dialog, Qt::Key_S);
    QCOMPARE(dialog.tool(), int(LiquifyDialog::Pucker));
    QTest::keyClick(&dialog, Qt::Key_C); // Twirl is Advanced-only
    QCOMPARE(dialog.tool(), int(LiquifyDialog::Pucker));
    dialog.setAdvanced(true);
    QTest::keyClick(&dialog, Qt::Key_C);
    QCOMPARE(dialog.tool(), int(LiquifyDialog::Twirl));
    auto* size = dialog.findChild<QSpinBox*>(QStringLiteral("liquifySize"));
    QTest::keyClick(&dialog, Qt::Key_BracketRight);
    QCOMPARE(size->value(), 110);
    QTest::keyClick(&dialog, Qt::Key_BracketLeft);
    QCOMPARE(size->value(), 99);
    dialog.reject();
}

void LiquifyDialogTest::aDragDistortsThePreviewNotTheDocument()
{
    pictura::PictureView* view = window_->activeView();
    const QImage document = view->image();
    LiquifyDialog dialog(view, QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    QTRY_VERIFY(!dialog.canvas()->previewPendingForTest());
    const QImage before = dialog.canvas()->previewImage();
    QVERIFY(!before.isNull());
    QVERIFY(!pictura::liquify_distorted());
    dialog.canvas()->strokeForTest(kDrag);
    QVERIFY(pictura::liquify_distorted());
    QTRY_VERIFY(dialog.canvas()->previewImage() != before);
    QCOMPARE(view->image(), document);
    dialog.reject();
}

void LiquifyDialogTest::undoAndRedoStepThroughStrokes()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    pictura::LiquifyCanvas* canvas = dialog.canvas();
    canvas->setFocus();

    canvas->strokeForTest({QPointF(40, 40), QPointF(80, 40)});
    canvas->refreshAll();
    QTRY_VERIFY(!canvas->previewPendingForTest());
    const QImage afterA = canvas->previewImage();

    canvas->strokeForTest({QPointF(40, 80), QPointF(80, 80)});
    canvas->refreshAll();
    QTRY_VERIFY(!canvas->previewPendingForTest());
    const QImage afterB = canvas->previewImage();
    QVERIFY(afterA != afterB);

    QTest::keyClick(&dialog, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(canvas->previewImage(), afterA);
    QTest::keyClick(&dialog, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(canvas->previewImage(), afterB);

    // A new stroke after undo discards the redo path.
    QTest::keyClick(&dialog, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(canvas->previewImage(), afterA);
    canvas->strokeForTest({QPointF(40, 60), QPointF(80, 60)});
    canvas->refreshAll();
    QTRY_VERIFY(!canvas->previewPendingForTest());
    const QImage afterC = canvas->previewImage();
    QVERIFY(afterC != afterA);
    QTest::keyClick(&dialog, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(canvas->previewImage(), afterC);
    dialog.reject();
}

void LiquifyDialogTest::undoRestoresTheFreezeMask()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.setAdvanced(true);
    dialog.findChild<QCheckBox*>(QStringLiteral("liquifyShowMask"))->setChecked(true);
    pictura::LiquifyCanvas* canvas = dialog.canvas();
    canvas->setFocus();
    QTRY_VERIFY(!canvas->previewPendingForTest());
    const QImage plain = canvas->previewImage();

    dialog.findChild<QPushButton*>(QStringLiteral("liquifyMaskAll"))->click();
    QTRY_VERIFY(canvas->previewImage() != plain);
    QTest::keyClick(&dialog, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(canvas->previewImage(), plain);

    dialog.findChild<QPushButton*>(QStringLiteral("liquifyMaskInvert"))->click();
    QTRY_VERIFY(canvas->previewImage() != plain);
    QTest::keyClick(&dialog, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(canvas->previewImage(), plain);

    dialog.selectTool(LiquifyDialog::Freeze);
    canvas->strokeForTest(kDrag);
    QTRY_VERIFY(canvas->previewImage() != plain);
    QTest::keyClick(&dialog, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(canvas->previewImage(), plain);
    dialog.reject();
}

void LiquifyDialogTest::emptyUndoAndRedoAreNoOps()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    pictura::LiquifyCanvas* canvas = dialog.canvas();
    canvas->setFocus();
    QTRY_VERIFY(!canvas->previewPendingForTest());
    const QImage before = canvas->previewImage();

    QTest::keyClick(&dialog, Qt::Key_Z, Qt::ControlModifier);
    QTRY_COMPARE(canvas->previewImage(), before);
    QTest::keyClick(&dialog, Qt::Key_Z, Qt::ControlModifier | Qt::ShiftModifier);
    QTRY_COMPARE(canvas->previewImage(), before);
    QVERIFY(!pictura::liquify_distorted());
    dialog.reject();
}

void LiquifyDialogTest::restoreAllAndReconstructUndoTheDistortion()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    QTRY_VERIFY(!dialog.canvas()->previewPendingForTest());
    const QImage before = dialog.canvas()->previewImage();
    dialog.canvas()->strokeForTest(kDrag);
    dialog.findChild<QPushButton*>(QStringLiteral("liquifyRestoreAll"))->click();
    QVERIFY(!pictura::liquify_distorted());
    QTRY_COMPARE(dialog.canvas()->previewImage(), before);

    // Reconstruct at its default 100% restores an unfrozen layer too.
    dialog.setAdvanced(true);
    QCoreApplication::processEvents();
    QTRY_VERIFY(!dialog.canvas()->previewPendingForTest());
    const QImage advancedBefore = dialog.canvas()->previewImage();
    dialog.canvas()->strokeForTest(kDrag);
    QTimer::singleShot(0, [] {
        for (QWidget* widget : QApplication::topLevelWidgets()) {
            if (widget->windowTitle() == QStringLiteral("Revert Reconstruction") &&
                widget->isVisible()) {
                auto* amount = widget->findChild<QSpinBox*>(QStringLiteral("liquifyReconstructAmount"));
                QCOMPARE(amount->value(), 100);
                qobject_cast<QDialog*>(widget)->accept();
            }
        }
    });
    dialog.findChild<QPushButton*>(QStringLiteral("liquifyReconstruct"))->click();
    QVERIFY(!pictura::liquify_distorted());
    QTRY_COMPARE(dialog.canvas()->previewImage(), advancedBefore);
    dialog.reject();
}

void LiquifyDialogTest::aFrozenLayerTakesNoDistortion()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.setAdvanced(true);
    QTRY_VERIFY(!dialog.canvas()->previewPendingForTest());
    const QImage plain = dialog.canvas()->previewImage();
    dialog.findChild<QPushButton*>(QStringLiteral("liquifyMaskAll"))->click();
    dialog.canvas()->strokeForTest(kDrag);
    QVERIFY(!pictura::liquify_distorted());
    // Show Mask tints the frozen layer.
    dialog.findChild<QCheckBox*>(QStringLiteral("liquifyShowMask"))->setChecked(true);
    QTRY_VERIFY(dialog.canvas()->previewImage() != plain);
    dialog.findChild<QPushButton*>(QStringLiteral("liquifyMaskInvert"))->click();
    dialog.canvas()->strokeForTest(kDrag);
    QVERIFY(pictura::liquify_distorted());
    dialog.reject();
}

void LiquifyDialogTest::cancelLeavesTheDocumentAndHistory()
{
    pictura::PictureView* view = window_->activeView();
    const QImage document = view->image();
    const int history = view->history_count();
    bool opened = false;
    QTimer::singleShot(0, [&opened] {
        if (LiquifyDialog* dialog = openLiquifyDialog()) {
            opened = true;
            dialog->canvas()->strokeForTest(kDrag);
            dialog->reject();
        }
    });
    QVERIFY(window_->registry()->dispatch(pictura::commandIdForPath(kLiquifyPath)));
    QVERIFY(opened);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->image(), document);
}

void LiquifyDialogTest::anUndistortedOkRecordsNothing()
{
    pictura::PictureView* view = window_->activeView();
    const int history = view->history_count();
    QTimer::singleShot(0, [] {
        if (LiquifyDialog* dialog = openLiquifyDialog()) {
            dialog->accept();
        }
    });
    QVERIFY(window_->registry()->dispatch(pictura::commandIdForPath(kLiquifyPath)));
    QCOMPARE(view->history_count(), history);
}

void LiquifyDialogTest::okCommitsOneFilterState()
{
    pictura::PictureView* view = window_->activeView();
    const QImage document = view->image();
    const int history = view->history_count();
    QString title;
    QTimer::singleShot(0, [&title] {
        if (LiquifyDialog* dialog = openLiquifyDialog()) {
            title = dialog->windowTitle();
            dialog->canvas()->strokeForTest(kDrag);
            dialog->accept();
        }
    });
    QVERIFY(window_->registry()->dispatch(pictura::commandIdForPath(kLiquifyPath)));
    QVERIFY2(title.startsWith(QStringLiteral("Liquify (stripes.png @ ")), qPrintable(title));
    QCOMPARE(view->history_count(), history + 1);
    QCOMPARE(filter_last_kind(*view), QStringLiteral("liquify"));
    const QList<double> params = filter_last_params(*view);
    QCOMPARE(params.size(), 1);
    QVERIFY(params.first() > 0.0);
    const QImage after = view->image();
    QVERIFY(after != document);
    // Far from the drag nothing moved.
    QCOMPARE(after.pixelColor(150, 10), document.pixelColor(150, 10));
}

void LiquifyDialogTest::loadLastMeshReappliesTheCommittedMesh()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    auto* load = dialog.findChild<QPushButton*>(QStringLiteral("liquifyLoadLastMesh"));
    QVERIFY(load->isEnabled());
    QTRY_VERIFY(!dialog.canvas()->previewPendingForTest());
    const QImage before = dialog.canvas()->previewImage();
    QVERIFY(!pictura::liquify_distorted());
    load->click();
    QVERIFY(pictura::liquify_distorted());
    QTRY_VERIFY(dialog.canvas()->previewImage() != before);
    dialog.reject();
}

void LiquifyDialogTest::lastFilterSettingsReopensWithTheMesh()
{
    pictura::PictureView* view = window_->activeView();
    const int history = view->history_count();
    bool distorted = false;
    bool stillDistorted = false;
    QTimer::singleShot(0, [&distorted, &stillDistorted] {
        if (LiquifyDialog* dialog = openLiquifyDialog()) {
            distorted = pictura::liquify_distorted();
            // The initial mesh is the undo baseline, not an action.
            dialog->canvas()->setFocus();
            QTest::keyClick(dialog, Qt::Key_Z, Qt::ControlModifier);
            stillDistorted = pictura::liquify_distorted();
            dialog->reject();
        }
    });
    QVERIFY(window_->registry()->dispatch(
        QString::fromLatin1(pictura::command_ids::FilterLastFilterSettings)));
    QVERIFY(distorted);
    QVERIFY(stillDistorted);
    QCOMPARE(view->history_count(), history);
}

namespace {

QStringList comboItems(const QComboBox* combo)
{
    QStringList items;
    for (int i = 0; i < combo->count(); ++i) {
        items.append(combo->itemText(i));
    }
    return items;
}

} // namespace

void LiquifyDialogTest::viewOptionsFollowCs6()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.setAdvanced(true);
    auto check = [&](const char* name) {
        return dialog.findChild<QCheckBox*>(QString::fromLatin1(name));
    };
    auto combo = [&](const char* name) {
        return dialog.findChild<QComboBox*>(QString::fromLatin1(name));
    };
    QVERIFY(check("liquifyShowImage")->isChecked());
    QVERIFY(!check("liquifyShowMesh")->isChecked());
    QVERIFY(!check("liquifyShowBackdrop")->isChecked());
    const QStringList colours = {"Red", "Yellow", "Green", "Cyan", "Blue", "Magenta", "Gray"};
    QCOMPARE(comboItems(combo("liquifyMeshSize")), QStringList({"Small", "Medium", "Large"}));
    QCOMPARE(combo("liquifyMeshSize")->currentText(), QStringLiteral("Medium"));
    QCOMPARE(comboItems(combo("liquifyMeshColor")), colours);
    QCOMPARE(combo("liquifyMeshColor")->currentText(), QStringLiteral("Gray"));
    QCOMPARE(comboItems(combo("liquifyMaskColor")), colours);
    QCOMPARE(combo("liquifyMaskColor")->currentText(), QStringLiteral("Red"));
    QCOMPARE(comboItems(combo("liquifyBackdropMode")),
             QStringList({"In Front", "Behind", "Blend"}));
    QCOMPARE(combo("liquifyBackdropUse")->itemText(0), QStringLiteral("All Layers"));
    QVERIFY(comboItems(combo("liquifyBackdropUse")).contains(QStringLiteral("Background")));
    auto* opacity = dialog.findChild<QSpinBox*>(QStringLiteral("liquifyBackdropOpacity"));
    QCOMPARE(opacity->value(), 50);
    // Each group's controls wait for their checkbox.
    QVERIFY(!combo("liquifyMeshSize")->isEnabled());
    QVERIFY(!combo("liquifyBackdropUse")->isEnabled() && !opacity->isEnabled());
    check("liquifyShowMesh")->setChecked(true);
    check("liquifyShowBackdrop")->setChecked(true);
    QVERIFY(combo("liquifyMeshSize")->isEnabled() && combo("liquifyMeshColor")->isEnabled());
    QVERIFY(combo("liquifyBackdropMode")->isEnabled() && opacity->isEnabled());
    // Back to Basic turns them off again.
    dialog.setAdvanced(false);
    QVERIFY(!check("liquifyShowMesh")->isChecked() && !dialog.canvas()->meshShown());
    dialog.reject();
}

void LiquifyDialogTest::showMeshTracesTheDistortion()
{
    LiquifyDialog dialog(window_->activeView(), QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.setAdvanced(true);
    QTRY_VERIFY(!dialog.canvas()->previewPendingForTest());
    const QImage plain = dialog.canvas()->grab().toImage();
    dialog.findChild<QCheckBox*>(QStringLiteral("liquifyShowMesh"))->setChecked(true);
    QVERIFY(dialog.canvas()->meshShown());
    QTRY_VERIFY(!dialog.canvas()->meshPathForTest().isEmpty());
    const QPainterPath straight = dialog.canvas()->meshPathForTest();
    QVERIFY(!straight.isEmpty());
    QVERIFY(dialog.canvas()->grab().toImage() != plain);
    dialog.canvas()->strokeForTest(kDrag);
    QTRY_VERIFY(!dialog.canvas()->meshPathForTest().isEmpty()
                && dialog.canvas()->meshPathForTest() != straight);
    // Large cells trace fewer lines.
    auto* size = dialog.findChild<QComboBox*>(QStringLiteral("liquifyMeshSize"));
    size->setCurrentIndex(0);
    QTRY_VERIFY(!dialog.canvas()->meshPathForTest().isEmpty());
    const int small = dialog.canvas()->meshPathForTest().elementCount();
    size->setCurrentIndex(2);
    QTRY_VERIFY(!dialog.canvas()->meshPathForTest().isEmpty()
                && dialog.canvas()->meshPathForTest().elementCount() < small);
    // Show Image off leaves only the mesh on the checkerboard.
    dialog.findChild<QCheckBox*>(QStringLiteral("liquifyShowImage"))->setChecked(false);
    const QImage meshOnly = dialog.canvas()->grab().toImage();
    QVERIFY(meshOnly != plain);
    dialog.reject();
}

void LiquifyDialogTest::showBackdropLaysOtherLayersOverOrUnder()
{
    pictura::PictureView* view = window_->activeView();
    // A copy of the stripes to distort over the original Background.
    QVERIFY(view->duplicate_layer(0) >= 0);
    LiquifyDialog dialog(view, QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.setAdvanced(true);
    dialog.canvas()->strokeForTest(kDrag);
    QTRY_VERIFY(!dialog.canvas()->previewPendingForTest());
    const QImage distorted = dialog.canvas()->grab().toImage();

    auto* show = dialog.findChild<QCheckBox*>(QStringLiteral("liquifyShowBackdrop"));
    auto* mode = dialog.findChild<QComboBox*>(QStringLiteral("liquifyBackdropMode"));
    auto* opacity = dialog.findChild<QSpinBox*>(QStringLiteral("liquifyBackdropOpacity"));
    show->setChecked(true);
    opacity->setValue(100);
    // In Front at 100% shows the undistorted Background over the warp.
    QTRY_VERIFY(dialog.canvas()->grab().toImage() != distorted);
    // Behind an opaque layer it is hidden.
    mode->setCurrentIndex(1);
    QCOMPARE(dialog.canvas()->grab().toImage(), distorted);
    // Opacity 0 in front shows the full effect.
    mode->setCurrentIndex(0);
    opacity->setValue(0);
    QCOMPARE(dialog.canvas()->grab().toImage(), distorted);
    mode->setCurrentIndex(2);
    opacity->setValue(100);
    QVERIFY(dialog.canvas()->grab().toImage() != distorted);
    dialog.reject();
}

void LiquifyDialogTest::blendBackdropMultipliesTheLayer()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(window->openDocumentAtPath(dir_.filePath(QStringLiteral("stripes.png"))));
    auto* view = window->activeView();
    QVERIFY(view);
    QVERIFY(view->duplicate_layer(0) >= 0);
    LiquifyDialog dialog(view, QStringLiteral("stripes.png"));
    dialog.show();
    QVERIFY(QTest::qWaitForWindowExposed(&dialog));
    dialog.setAdvanced(true);
    QTRY_VERIFY(!dialog.canvas()->previewPendingForTest());

    // The middles of two neighbouring stripes.
    const QList<QPoint> points = {dialog.canvas()->toWidget(QPointF(81, 60)).toPoint(),
                                  dialog.canvas()->toWidget(QPointF(87, 60)).toPoint()};
    const QImage plain = dialog.canvas()->grab().toImage();
    QVERIFY(plain.pixelColor(points[0]) != plain.pixelColor(points[1]));
    const auto multiplied = [&](double opacity) {
        const QImage shown = dialog.canvas()->grab().toImage();
        const auto matches = [&](int layer, int actual) {
            const double product = layer * layer / 255.0;
            return std::abs(actual - (layer + (product - layer) * opacity)) <= 2.0;
        };
        return std::all_of(points.begin(), points.end(), [&](const QPoint& at) {
            const QColor layer = plain.pixelColor(at);
            const QColor actual = shown.pixelColor(at);
            return matches(layer.red(), actual.red()) && matches(layer.green(), actual.green())
                && matches(layer.blue(), actual.blue());
        });
    };

    auto* opacity = dialog.findChild<QSpinBox*>(QStringLiteral("liquifyBackdropOpacity"));
    dialog.findChild<QComboBox*>(QStringLiteral("liquifyBackdropMode"))
        ->setCurrentText(QStringLiteral("Blend"));
    opacity->setValue(100);
    dialog.findChild<QCheckBox*>(QStringLiteral("liquifyShowBackdrop"))->setChecked(true);
    QTRY_VERIFY(multiplied(1.0));
    opacity->setValue(50);
    QVERIFY(multiplied(0.5));
    dialog.reject();
}

void LiquifyDialogTest::backdropDropsStaleAndClosedWork()
{
    auto window = pictura::test::makeMainWindow();
    QVERIFY(window);
    QVERIFY(window->newDocument(QStringLiteral("Backdrop"), 144, 96, QStringLiteral("rgb"),
                                8, QStringLiteral("white")));
    auto* view = window->activeView();
    QVERIFY(view);
    QVERIFY(view->duplicate_layer(0) >= 0);
    LiquifyDialog dialog(view, QStringLiteral("Backdrop"));
    QVERIFY(dialog.ready());

    QImage delivered;
    const auto retired = [&] {
        QImage image = pictura::liquify_backdrop_take(*view);
        if (!image.isNull()) { delivered = image; }
        return !pictura::liquify_backdrop_busy();
    };
    pictura::filter_preview_hold_for_test(*view, true);
    const auto staleId = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog staleWatchdog([staleId] {
        pictura::filter_preview_release_from_any_thread_for_test(staleId);
    });
    QVERIFY(pictura::liquify_backdrop_start(*view, QString()));
    QTRY_VERIFY(pictura::filter_preview_checkpoint_reached(*view));
    QVERIFY(view->select_rect(12, 12, 30, 30, QStringLiteral("new"), 0.0));
    pictura::filter_preview_release_from_any_thread_for_test(staleId);
    QTRY_VERIFY(retired());
    QTRY_VERIFY(pictura::filter_preview_workers_stopped(*view));
    QVERIFY(delivered.isNull());
    staleWatchdog.stop();
    QVERIFY(!staleWatchdog.fired());

    pictura::filter_preview_hold_for_test(*view, true);
    const auto closedId = pictura::filter_preview_hold_id_for_test(*view);
    pictura::test::WorkerWatchdog closedWatchdog([closedId] {
        pictura::filter_preview_release_from_any_thread_for_test(closedId);
    });
    QVERIFY(pictura::liquify_backdrop_start(*view, QStringLiteral("0")));
    QTRY_VERIFY(pictura::filter_preview_checkpoint_reached(*view));
    dialog.reject();
    QTRY_VERIFY(pictura::filter_preview_workers_stopped(*view));
    QTRY_VERIFY(retired());
    QTRY_VERIFY(pictura::filter_preview_workers_stopped(*view));
    QVERIFY(delivered.isNull());
    closedWatchdog.stop();
    QVERIFY(!closedWatchdog.fired());
}

void LiquifyDialogTest::aSelectionConfinesThePreviewAndCommitToItsBounds()
{
    pictura::PictureView* view = window_->activeView();
    // The left half of the 160×120 document.
    QVERIFY(view->select_rect(0, 0, 80, 120, QStringLiteral("new"), 0.0));
    const QImage document = view->image();
    const int history = view->history_count();

    QList<int> dims;
    QList<int> origin;
    QImage previewBefore;
    QImage previewAfter;
    bool outsideClear = false;
    bool distorted = true;
    QTimer::singleShot(0, [&] {
        LiquifyDialog* dialog = openLiquifyDialog();
        if (!dialog) {
            return;
        }
        for (const int32_t value : pictura::liquify_geometry()) {
            dims.append(value);
        }
        for (const int32_t value : pictura::liquify_origin()) {
            origin.append(value);
        }
        auto* canvas = dialog->canvas();
        if (!QTest::qWaitFor([canvas] { return !canvas->previewPendingForTest(); })) {
            dialog->reject();
            return;
        }
        previewBefore = canvas->previewImage();
        // Layer point (120, 60) is outside the selection but inside the layer.
        const QPointF beyond = canvas->toWidget(QPointF(120, 60));
        outsideClear = previewBefore.pixelColor(beyond.toPoint()).alpha() == 0;
        // A drag wholly outside the rectangle moves nothing. The default
        // brush is 100 px wide, so its 50 px reach stays clear of x = 80.
        canvas->strokeForTest({QPointF(145, 60), QPointF(155, 60)});
        previewAfter = canvas->previewImage();
        distorted = pictura::liquify_distorted();
        dialog->accept();
    });
    QVERIFY(window_->registry()->dispatch(pictura::commandIdForPath(kLiquifyPath)));
    QCOMPARE(dims, (QList<int>{80, 120}));
    QCOMPARE(origin, (QList<int>{0, 0}));
    QVERIFY2(outsideClear, "the preview stops at the selection's bounds");
    QCOMPARE(previewAfter, previewBefore);
    QVERIFY(!distorted);
    QCOMPARE(view->history_count(), history);
    QCOMPARE(view->image(), document);

    // A drag inside the rectangle commits, and nothing outside it moves.
    bool committed = false;
    QTimer::singleShot(0, [&] {
        LiquifyDialog* dialog = openLiquifyDialog();
        if (!dialog) {
            return;
        }
        dialog->canvas()->strokeForTest({QPointF(30, 60), QPointF(60, 60)});
        committed = pictura::liquify_distorted();
        dialog->accept();
    });
    QVERIFY(window_->registry()->dispatch(pictura::commandIdForPath(kLiquifyPath)));
    QVERIFY(committed);
    QCOMPARE(view->history_count(), history + 1);
    const QImage after = view->image();
    bool insideChanged = false;
    for (int y = 0; y < after.height(); ++y) {
        for (int x = 0; x < after.width(); ++x) {
            if (after.pixelColor(x, y) == document.pixelColor(x, y)) {
                continue;
            }
            if (x < 80) {
                insideChanged = true;
            } else {
                QFAIL(qPrintable(QStringLiteral("pixel %1,%2 outside the selection changed")
                                     .arg(x)
                                     .arg(y)));
            }
        }
    }
    QVERIFY2(insideChanged, "the drag changes pixels inside the selection");
    view->deselect();
}

void LiquifyDialogTest::aNonRectangularSelectionProcessesItsBoundingBox()
{
    pictura::PictureView* view = window_->activeView();
    // An ellipse at (20, 20) 60×60: its bounding box is (20, 20)–(80, 80).
    QVERIFY(view->select_ellipse(20, 20, 60, 60, QStringLiteral("new"), 0.0));
    const QImage document = view->image();
    const int history = view->history_count();

    QList<int> dims;
    QList<int> origin;
    QTimer::singleShot(0, [&] {
        LiquifyDialog* dialog = openLiquifyDialog();
        if (!dialog) {
            return;
        }
        for (const int32_t value : pictura::liquify_geometry()) {
            dims.append(value);
        }
        for (const int32_t value : pictura::liquify_origin()) {
            origin.append(value);
        }
        dialog->reject();
    });
    QVERIFY(window_->registry()->dispatch(pictura::commandIdForPath(kLiquifyPath)));
    QCOMPARE(dims, (QList<int>{60, 60}));
    QCOMPARE(origin, (QList<int>{20, 20}));
    QCOMPARE(view->image(), document);

    // A drag inside the box but outside the ellipse still commits: the box is
    // the processing region, the shape only matters through Mask Options.
    bool distorted = false;
    QTimer::singleShot(0, [&] {
        LiquifyDialog* dialog = openLiquifyDialog();
        if (!dialog) {
            return;
        }
        dialog->canvas()->strokeForTest({QPointF(25, 25), QPointF(45, 25)});
        distorted = pictura::liquify_distorted();
        dialog->accept();
    });
    QVERIFY(window_->registry()->dispatch(pictura::commandIdForPath(kLiquifyPath)));
    QVERIFY(distorted);
    QCOMPARE(view->history_count(), history + 1);
    const QImage after = view->image();
    bool outsideShapeChanged = false;
    for (int y = 0; y < after.height(); ++y) {
        for (int x = 0; x < after.width(); ++x) {
            const bool inBox = x >= 20 && x < 80 && y >= 20 && y < 80;
            const bool changed = after.pixelColor(x, y) != document.pixelColor(x, y);
            if (!inBox) {
                if (changed) {
                    QFAIL(qPrintable(
                        QStringLiteral("pixel %1,%2 outside the bounding box changed")
                            .arg(x)
                            .arg(y)));
                }
                continue;
            }
            const double dx = (x + 0.5 - 50.0) / 30.0;
            const double dy = (y + 0.5 - 50.0) / 30.0;
            if (changed && dx * dx + dy * dy > 1.0) {
                outsideShapeChanged = true;
            }
        }
    }
    QVERIFY2(outsideShapeChanged,
             "the bounding box is processed, not the selection's shape");
    view->deselect();
}

void LiquifyDialogTest::staleOrClosedOriginIsRefused()
{
    auto view = std::make_unique<pictura::PictureView>();
    QVERIFY(view->new_document(160, 120, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    {
        LiquifyDialog dialog(view.get(), QStringLiteral("Origin"));
        QVERIFY(dialog.ready());
        dialog.canvas()->strokeForTest(kDrag);
        QVERIFY(view->new_document(160, 120, QStringLiteral("rgb"), 8, QStringLiteral("white")));
        auto* show = dialog.findChild<QCheckBox*>(QStringLiteral("liquifyShowBackdrop"));
        QVERIFY(show);
        show->setChecked(true);
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Rejected));
        QCOMPARE(dialog.meshId(), 0);
    }
    {
        LiquifyDialog dialog(view.get(), QStringLiteral("Origin"));
        QVERIFY(dialog.ready());
        view.reset();
        auto* show = dialog.findChild<QCheckBox*>(QStringLiteral("liquifyShowBackdrop"));
        QVERIFY(show);
        show->setChecked(true);
        dialog.accept();
        QCOMPARE(dialog.result(), int(QDialog::Rejected));
        QCOMPARE(dialog.meshId(), 0);
    }
}

PICTURA_QT_TEST_MAIN(LiquifyDialogTest)
#include "tst_liquify_dialog.moc"
