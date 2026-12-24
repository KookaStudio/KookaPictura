#include <QtTest/QtTest>

#include <QtCore/QStringList>
#include <QtCore/QTimer>
#include <QtCore/QTemporaryDir>
#include <QtGui/QAction>
#include <QtGui/QImage>
#include <QtWidgets/QApplication>
#include <QtWidgets/QCheckBox>
#include <QtWidgets/QDialog>
#include <QtWidgets/QDoubleSpinBox>
#include <QtWidgets/QLabel>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSlider>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QToolButton>
#include <QtWidgets/QWidget>

#include "commands.h"
#include "filter_commands.h"
#include "filter_param_controls.h"
#include "filter_preview_dialog.h"
#include "image_view.h"
#include "frame.h"
#include "panels/color_swatch_widget.h"
#include "panels/color_panel.h"
#include "api/filters_bridge.h"

#include "qt_test_support.h"

namespace {

QString filterId(const QString& family, const QString& leaf)
{
    return pictura::commandIdForPath({QStringLiteral("Filter"), family, leaf});
}

// Dialogs are shown non-modally (no compositor parent-dim), so they are not
// active modal widgets; find the open filter dialog among the top-level windows.
pictura::FilterPreviewDialog* activeFilterDialog()
{
    for (QWidget* widget : QApplication::topLevelWidgets()) {
        if (auto* dialog = qobject_cast<pictura::FilterPreviewDialog*>(widget)) {
            return dialog;
        }
    }
    return nullptr;
}

} // namespace

class FilterMenuTest : public QObject {
    Q_OBJECT

private slots:
    void initTestCase();
    void lastFilterDisabledBeforeFirstCommit();
    void implementedEntriesAreEnabled();
    void artisticEntriesDispatchAndApply();
    void implementedEntriesDispatch();
    void stubEntriesStayDisabled();
    void ntscColorsIsAParameterlessMenuEntry();
    void blurGallerySubmenuListsTheGallery();
    void dialogCollectsParameterSlots();
    void radialBlurHasNoThumbnail();
    void radialBlurCarriesBlurCenter();
    void parameterlessAppliesDirectly();
    void previewCancelRestores();
    void lastFilterReappliesAndNamesItself();
    void parameterizedCommandOpensDialogAndCommits();
    void lastFilterSettingsReopensPrefilled();
    void everyRowsKindIsSupportedAndArityMatches();
    void dialogRejectRestoresPixels();
    void cancellingAFilterDialogIsSilent();
    void nonPixelActiveLayerDisablesFilters();
    void addedRowsAreImplemented();
    void grayscaleDocumentAppliesThroughDialog();
    void previewToggleShowsAndRevertsPixels();
    void previewShowsWhenDialogOpens();
    void zoomChangesOnlyThumbnailAndLabel();
    void zoomFollowsKeyboardShortcuts();
    void sliderDragDefersPreviewUntilRelease();
    void zoomedOutPreviewDrawsAReducedCopy();
    void pixelParametersScaleWithTheCopy();
    void scalesUnsuffixedPixelParams();
    void oilPaintShineRange();
    void refusedPreviewRestoresCanvas();
    void numericFieldIsCompactAndSliderAlignsLeft();
    void dialogEntriesEndWithEllipsis();
    void colorParameterIsASwatch();
    void artisticDialogDefaults();
    void underpaintingStaysInOneColumn();
    void smartSharpenStacksInOneWideColumn();
    void rowsComeFromTheRustDescriptor();
    void everyRowOpensOnItsDefaults();
    void eachKindOpensTheDialogItsDescriptorNames();
    void coloredPencilPreviewCommit();
    void coloredPencilRepeatAndAction();
    void coloredPencilUsesBackgroundSwatch();

private:
    pictura::test::ScopedStateHome stateHome_;
    std::unique_ptr<pictura::PicturaMainWindow> window_;
};

void FilterMenuTest::initTestCase()
{
    QVERIFY(stateHome_.isValid());
    window_ = pictura::test::makeMainWindow();
    QVERIFY(window_ != nullptr);
    QVERIFY(window_->newDocument(QStringLiteral("FilterMenu"), 64, 64, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    QVERIFY(window_->activeView() != nullptr);
}

void FilterMenuTest::lastFilterDisabledBeforeFirstCommit()
{
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    registry->refresh();
    QAction* last = registry->action(QString::fromLatin1(pictura::command_ids::FilterLastFilter));
    QVERIFY(last != nullptr);
    QVERIFY(!last->isEnabled());
}

void FilterMenuTest::implementedEntriesAreEnabled()
{
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    for (const pictura::CommandInfo& info : registry->describe()) {
        if (info.id == filterId(QStringLiteral("Blur"), QStringLiteral("Gaussian Blur"))
            || info.id == filterId(QStringLiteral("Sharpen"), QStringLiteral("Unsharp Mask"))
            || info.id == filterId(QStringLiteral("Stylize"), QStringLiteral("Extrude"))) {
            QVERIFY2(info.implemented, qPrintable(info.id));
            QVERIFY2(info.enabled, qPrintable(info.id));
        }
    }
    // Every table row must resolve back to its menu path and be implemented.
    for (const pictura::FilterCommandSpec& spec : pictura::filterCommands()) {
        QCOMPARE(pictura::filterCommandForPath(spec.path), &spec);
        bool found = false;
        for (const pictura::CommandInfo& info : registry->describe()) {
            if (info.id == pictura::commandIdForPath(spec.path)) {
                found = true;
                QVERIFY2(info.implemented, qPrintable(spec.kind));
            }
        }
        QVERIFY2(found, qPrintable(spec.kind));
    }
}

void FilterMenuTest::artisticEntriesDispatchAndApply()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    QImage pattern(64, 64, QImage::Format_RGB32);
    for (int y = 0; y < pattern.height(); ++y) {
        for (int x = 0; x < pattern.width(); ++x) {
            pattern.setPixelColor(x, y, QColor((x * 13 + y * 3) % 256,
                                              (y * 11 + x * 5) % 256,
                                              (x * y * 7) % 256));
        }
    }
    const QString path = dir.filePath(QStringLiteral("artistic.png"));
    QVERIFY(pattern.save(path));
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame != nullptr);
    QVERIFY(frame->openDocumentAtPath(path));
    auto* view = frame->activeView();
    QVERIFY(view != nullptr);
    int count = 0;
    for (const pictura::FilterCommandSpec& spec : pictura::filterCommands()) {
        if (spec.path.value(1) != QStringLiteral("Artistic")) {
            continue;
        }
        ++count;
        frame->registry()->refresh();
        const QString id = pictura::commandIdForPath(spec.path);
        QAction* action = frame->registry()->action(id);
        QVERIFY2(action && action->isEnabled(), qPrintable(spec.kind));
        const QImage before = view->image();
        const int history = view->history_index();
        bool opened = false;
        if (!spec.params.isEmpty()) {
            QTimer::singleShot(0, [&] {
                auto* dialog = activeFilterDialog();
                if (dialog) {
                    opened = true;
                    dialog->accept();
                }
            });
        }
        QVERIFY2(frame->registry()->dispatch(id), qPrintable(spec.kind));
        QVERIFY2(spec.params.isEmpty() || opened, qPrintable(spec.kind));
        QCOMPARE(view->history_index(), history + 1);
        QCOMPARE(filter_last_kind(*view), spec.kind);
        QVERIFY2(view->image() != before, qPrintable(spec.kind));
        QVERIFY(view->undo());
    }
    QCOMPARE(count, 15);
}

void FilterMenuTest::implementedEntriesDispatch()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame != nullptr);
    QVERIFY(frame->newDocument(QStringLiteral("Dispatch"), 64, 64, QStringLiteral("rgb"), 8,
                               QStringLiteral("white")));
    auto* view = frame->activeView();
    QVERIFY(view != nullptr);
    int checked = 0;
    for (const pictura::FilterCommandSpec& spec : pictura::filterCommands()) {
        frame->registry()->refresh();
        const QString id = pictura::commandIdForPath(spec.path);
        QAction* action = frame->registry()->action(id);
        QVERIFY2(action != nullptr, qPrintable(spec.kind));
        if (!action->isEnabled()) {
            continue;
        }
        ++checked;
        bool opened = false;
        if (!spec.params.isEmpty()) {
            QTimer::singleShot(0, [&] {
                for (QWidget* widget : QApplication::topLevelWidgets()) {
                    auto* dialog = qobject_cast<QDialog*>(widget);
                    if (dialog && dialog->isVisible()) {
                        opened = true;
                        dialog->reject();
                        return;
                    }
                }
            });
        }
        const int history = view->history_index();
        QVERIFY2(frame->registry()->dispatch(id), qPrintable(spec.kind));
        if (spec.params.isEmpty()) {
            QCOMPARE(view->history_index(), history + 1);
            QVERIFY(view->undo());
        } else {
            QVERIFY2(opened, qPrintable(spec.kind));
            QCOMPARE(view->history_index(), history);
        }
    }
    QVERIFY(checked > 0);
}

void FilterMenuTest::stubEntriesStayDisabled()
{
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    // De-Interlace gained a kernel (#344); a leaf with no kernel stays a stub.
    const QString stub = pictura::commandIdForPath(
        {QStringLiteral("Filter"), QStringLiteral("Extract…")});
    bool sawStub = false;
    for (const pictura::CommandInfo& info : registry->describe()) {
        if (info.id == stub) {
            sawStub = true;
            QVERIFY2(!info.implemented, qPrintable(info.id));
            QVERIFY2(!info.enabled, qPrintable(info.id));
        }
    }
    QVERIFY(sawStub);
}

void FilterMenuTest::ntscColorsIsAParameterlessMenuEntry()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    registry->refresh();

    const QString id = filterId(QStringLiteral("Video"), QStringLiteral("NTSC Colors"));
    QAction* action = registry->action(id);
    QVERIFY(action != nullptr);
    QVERIFY(action->isEnabled());
    QCOMPARE(action->text(), QStringLiteral("NTSC Colors"));

    const int before = view->history_count();
    QVERIFY(registry->dispatch(id));
    QCOMPARE(view->history_count(), before + 1);
    QCOMPARE(view->history_label(view->history_index()), QStringLiteral("Filter: NTSC Colors"));

    const QString previous = view->active_layer_path();
    view->set_active_layer(QString());
    registry->refresh();
    action = registry->action(id);
    QVERIFY(action != nullptr);
    QVERIFY(!action->isEnabled());
    view->set_active_layer(previous);
    registry->refresh();
    action = registry->action(id);
    QVERIFY(action != nullptr);
    QVERIFY(action->isEnabled());
}

void FilterMenuTest::blurGallerySubmenuListsTheGallery()
{
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    registry->refresh();
    const auto galleryId = [](const QString& leaf) {
        return pictura::commandIdForPath(
            {QStringLiteral("Filter"), QStringLiteral("Blur Gallery"), leaf});
    };
    // Field Blur moved out of the Blur submenu into the gallery one.
    QVERIFY(registry->action(filterId(QStringLiteral("Blur"), QStringLiteral("Field Blur")))
            == nullptr);
    for (const QString& leaf :
         {QStringLiteral("Field Blur"), QStringLiteral("Iris Blur"), QStringLiteral("Tilt-Shift"),
          QStringLiteral("Path Blur"), QStringLiteral("Spin Blur")}) {
        QAction* live = registry->action(galleryId(leaf));
        QVERIFY2(live != nullptr, qPrintable(leaf));
        QVERIFY2(live->isEnabled(), qPrintable(leaf));
        QVERIFY2(live->text().endsWith(QStringLiteral("…")), qPrintable(leaf));
    }
}

void FilterMenuTest::dialogCollectsParameterSlots()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    struct Case {
        QString family;
        QString leaf;
        int count;
    };
    const Case cases[] = {
        {QStringLiteral("Blur Gallery"), QStringLiteral("Field Blur"), 17},
        {QStringLiteral("Blur Gallery"), QStringLiteral("Iris Blur"), 22},
        {QStringLiteral("Blur Gallery"), QStringLiteral("Tilt-Shift"), 24},
        {QStringLiteral("Blur Gallery"), QStringLiteral("Path Blur"), 27},
        {QStringLiteral("Blur"), QStringLiteral("Gaussian Blur"), 1},
        {QStringLiteral("Blur"), QStringLiteral("Radial Blur"), 5},
        {QStringLiteral("Blur"), QStringLiteral("Shape Blur"), 2},
        {QStringLiteral("Blur"), QStringLiteral("Smart Blur"), 4},
        {QStringLiteral("Blur"), QStringLiteral("Lens Blur"), 15},
        {QStringLiteral("Distort"), QStringLiteral("Shear"), 18},
        {QStringLiteral("Distort"), QStringLiteral("Displace"), 5},
        {QStringLiteral("Other"), QStringLiteral("Custom"), 27},
        {QStringLiteral("Render"), QStringLiteral("Clouds"), 8},
        {QStringLiteral("Render"), QStringLiteral("Lens Flare"), 4},
        {QStringLiteral("Render"), QStringLiteral("Lighting Effects"), 22},
        {QStringLiteral("Noise"), QStringLiteral("Add Noise"), 4},
        {QStringLiteral("Noise"), QStringLiteral("Reduce Noise"), 12},
        {QStringLiteral("Stylize"), QStringLiteral("Diffuse"), 1},
        {QStringLiteral("Stylize"), QStringLiteral("Extrude"), 6},
        {QStringLiteral("Stylize"), QStringLiteral("Glowing Edges"), 3},
        {QStringLiteral("Sharpen"), QStringLiteral("Smart Sharpen"), 12},
        {QStringLiteral("Video"), QStringLiteral("De-Interlace"), 2},
    };
    for (const Case& c : cases) {
        const pictura::FilterCommandSpec* spec =
            pictura::filterCommandForPath({QStringLiteral("Filter"), c.family, c.leaf});
        QVERIFY2(spec != nullptr, qPrintable(c.leaf));
        pictura::FilterPreviewDialog dialog(view, *spec);
        QCOMPARE(dialog.values().size(), c.count);
    }
}

void FilterMenuTest::radialBlurHasNoThumbnail()
{
    const pictura::FilterCommandSpec* spec = pictura::filterCommandForPath(
        {QStringLiteral("Filter"), QStringLiteral("Blur"), QStringLiteral("Radial Blur")});
    QVERIFY(spec != nullptr);
    QVERIFY(!spec->previewPane);
    pictura::FilterPreviewDialog dialog(window_->activeView(), *spec);
    QCOMPARE(dialog.windowTitle(), QStringLiteral("Radial Blur"));
}

void FilterMenuTest::radialBlurCarriesBlurCenter()
{
    const pictura::FilterCommandSpec* spec = pictura::filterCommandForPath(
        {QStringLiteral("Filter"), QStringLiteral("Blur"), QStringLiteral("Radial Blur")});
    QVERIFY(spec != nullptr);
    pictura::FilterPreviewDialog dialog(window_->activeView(), *spec);
    const QList<double> values = dialog.values();
    QCOMPARE(values.size(), 5);
    QCOMPARE(values.at(3), 0.5);
    QCOMPARE(values.at(4), 0.5);
}

void FilterMenuTest::parameterlessAppliesDirectly()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    const int before = view->history_count();
    QVERIFY(window_->registry()->dispatch(
        filterId(QStringLiteral("Sharpen"), QStringLiteral("Sharpen"))));
    QCOMPARE(view->history_count(), before + 1);
    QCOMPARE(view->history_label(view->history_index()), QStringLiteral("Filter: Sharpen"));
}

void FilterMenuTest::previewCancelRestores()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    const QImage before = view->image();
    QVERIFY(filter_preview(*view, QStringLiteral("gaussian-blur"), {4.0}));
    QVERIFY(filter_preview_cancel(*view));
    QCOMPARE(view->image(), before);
}

void FilterMenuTest::lastFilterReappliesAndNamesItself()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    QVERIFY(apply_filter_params(*view, QStringLiteral("gaussian-blur"), {5.0}));
    QVERIFY(filter_has_last(*view));
    QCOMPARE(filter_last_kind(*view), QStringLiteral("gaussian-blur"));
    QCOMPARE(filter_last_params(*view), QList<double>({5.0}));

    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    registry->refresh();
    QAction* last = registry->action(QString::fromLatin1(pictura::command_ids::FilterLastFilter));
    QVERIFY(last != nullptr);
    QVERIFY(last->isEnabled());
    QCOMPARE(last->text(), QStringLiteral("Gaussian Blur"));

    const int before = view->history_count();
    QVERIFY(registry->dispatch(QString::fromLatin1(pictura::command_ids::FilterLastFilter)));
    QCOMPARE(view->history_count(), before + 1);
}

void FilterMenuTest::parameterizedCommandOpensDialogAndCommits()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    QList<double> seen;
    QTimer::singleShot(0, [&seen] {
        if (auto* dialog = activeFilterDialog()) {
            seen = dialog->values();
            dialog->accept();
        }
    });
    const int before = view->history_count();
    QVERIFY(window_->registry()->dispatch(
        filterId(QStringLiteral("Blur"), QStringLiteral("Gaussian Blur"))));
    QCOMPARE(seen.size(), 1);
    QCOMPARE(view->history_count(), before + 1);
    QCOMPARE(view->history_label(view->history_index()), QStringLiteral("Filter: Gaussian Blur"));
    QCOMPARE(filter_last_kind(*view), QStringLiteral("gaussian-blur"));
}

void FilterMenuTest::lastFilterSettingsReopensPrefilled()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    QVERIFY(apply_filter_params(*view, QStringLiteral("gaussian-blur"), {7.0}));
    QList<double> seen;
    QTimer::singleShot(0, [&seen] {
        if (auto* dialog = activeFilterDialog()) {
            seen = dialog->values();
            dialog->accept();
        }
    });
    QVERIFY(window_->registry()->dispatch(
        QString::fromLatin1(pictura::command_ids::FilterLastFilterSettings)));
    QCOMPARE(seen, QList<double>({7.0}));
}

void FilterMenuTest::everyRowsKindIsSupportedAndArityMatches()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    for (const pictura::FilterCommandSpec& spec : pictura::filterCommands()) {
        QVERIFY2(pictura::filter_kind_supported(spec.kind), qPrintable(spec.kind));
        pictura::FilterPreviewDialog dialog(view, spec);
        QCOMPARE(static_cast<int>(dialog.values().size()),
                 static_cast<int>(pictura::filter_param_arity(spec.kind)));
        QVERIFY2(filter_preview(*view, spec.kind, dialog.values()), qPrintable(spec.kind));
        QVERIFY(filter_preview_cancel(*view));
    }
}

void FilterMenuTest::dialogRejectRestoresPixels()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    const pictura::FilterCommandSpec* spec = pictura::filterCommandForPath(
        {QStringLiteral("Filter"), QStringLiteral("Blur"), QStringLiteral("Gaussian Blur")});
    QVERIFY(spec != nullptr);
    const QImage before = view->image();
    pictura::FilterPreviewDialog dialog(view, *spec);
    auto* spin = dialog.findChild<QDoubleSpinBox*>();
    QVERIFY(spin != nullptr);
    spin->setValue(spin->value() + 3.0);
    dialog.reject();
    QCOMPARE(view->image(), before);
}

// Cancel is not a refusal: the menu handler must not paint the status banner.
void FilterMenuTest::cancellingAFilterDialogIsSilent()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    const int history = view->history_count();
    window_->statusBar()->clearMessage();

    QTimer::singleShot(0, [] {
        if (auto* dialog = activeFilterDialog()) {
            dialog->reject();
        }
    });
    QVERIFY(window_->registry()->dispatch(
        filterId(QStringLiteral("Blur"), QStringLiteral("Gaussian Blur"))));
    QVERIFY2(window_->statusBar()->currentMessage().isEmpty(),
             qPrintable(window_->statusBar()->currentMessage()));
    QCOMPARE(view->history_count(), history);
}

void FilterMenuTest::nonPixelActiveLayerDisablesFilters()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    const QString previous = view->active_layer_path();
    view->set_active_layer(QString());
    QVERIFY(!filter_target_ready(*view));
    window_->registry()->refresh();
    for (const pictura::FilterCommandSpec& spec : pictura::filterCommands()) {
        QAction* action = window_->registry()->action(pictura::commandIdForPath(spec.path));
        QVERIFY2(action != nullptr, qPrintable(spec.kind));
        QVERIFY2(!action->isEnabled(), qPrintable(spec.kind));
    }
    view->set_active_layer(previous);
    window_->registry()->refresh();
}

void FilterMenuTest::addedRowsAreImplemented()
{
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    const QString ids[] = {
        filterId(QStringLiteral("Blur"), QStringLiteral("Blur")),
        filterId(QStringLiteral("Blur"), QStringLiteral("Blur More")),
        pictura::commandIdForPath({QStringLiteral("Filter"), QStringLiteral("Oil Paint…")}),
    };
    for (const QString& id : ids) {
        bool found = false;
        for (const pictura::CommandInfo& info : registry->describe()) {
            if (info.id == id) {
                found = true;
                QVERIFY2(info.implemented, qPrintable(id));
            }
        }
        QVERIFY2(found, qPrintable(id));
    }
}

void FilterMenuTest::grayscaleDocumentAppliesThroughDialog()
{
    QVERIFY(window_->newDocument(QStringLiteral("Gray"), 32, 32, QStringLiteral("grayscale"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    const QImage before = view->image();
    const int historyBefore = view->history_count();
    QTimer::singleShot(0, [] {
        if (auto* dialog = activeFilterDialog()) {
            dialog->accept();
        }
    });
    QVERIFY(window_->registry()->dispatch(
        filterId(QStringLiteral("Noise"), QStringLiteral("Add Noise"))));
    QCOMPARE(view->history_count(), historyBefore + 1);
    QCOMPARE(filter_last_kind(*view), QStringLiteral("add-noise"));
    QVERIFY(view->image() != before);
}

void FilterMenuTest::previewToggleShowsAndRevertsPixels()
{
    QVERIFY(window_->newDocument(QStringLiteral("Preview"), 64, 64, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    auto* canvas = window_->imageView();
    QVERIFY(canvas);
    const QImage before = view->image();
    bool changedOnEdit = false;
    bool restoredOnUncheck = false;
    bool changedOnRecheck = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = activeFilterDialog();
        if (!dialog) {
            return;
        }
        auto* amount = dialog->findChild<QDoubleSpinBox*>();
        auto* preview = dialog->findChild<QCheckBox*>(QStringLiteral("filterPreview"));
        if (!amount || !preview) {
            dialog->reject();
            return;
        }
        // A change previews on the next event-loop turn, so changes queued
        // behind a slow preview coalesce.
        const auto previewed = [&] {
            return QTest::qWaitFor([&] { return canvas->filterPreviewShownForTest(); }, 5000);
        };
        if (!previewed()) {
            dialog->reject();
            return;
        }
        const QImage initial = canvas->filterPreviewImageForTest();
        amount->setValue(amount->value() + 50.0);
        changedOnEdit = QTest::qWaitFor([&] {
            return canvas->filterPreviewShownForTest()
                && canvas->filterPreviewImageForTest() != initial;
        }, 5000);
        preview->setChecked(false);
        restoredOnUncheck = !canvas->filterPreviewShownForTest() && view->image() == before;
        preview->setChecked(true);
        changedOnRecheck = previewed();
        dialog->reject();
    });
    QVERIFY(window_->registry()->dispatch(
        filterId(QStringLiteral("Noise"), QStringLiteral("Add Noise"))));
    QCOMPARE(view->image(), before);
    QVERIFY(changedOnEdit);
    QVERIFY(restoredOnUncheck);
    QVERIFY(changedOnRecheck);
}

void FilterMenuTest::previewShowsWhenDialogOpens()
{
    QVERIFY(window_->newDocument(QStringLiteral("OpenPreview"), 64, 64, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    auto* canvas = window_->imageView();
    QVERIFY(canvas);
    const QImage before = view->image();
    bool shownUntouched = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = activeFilterDialog();
        if (!dialog) {
            return;
        }
        // No control is touched: opening alone must preview.
        shownUntouched = QTest::qWaitFor([&] {
            return canvas->filterPreviewShownForTest();
        }, 5000) && view->image() == before;
        dialog->reject();
    });
    QVERIFY(window_->registry()->dispatch(
        filterId(QStringLiteral("Noise"), QStringLiteral("Add Noise"))));
    QVERIFY(shownUntouched);
    QCOMPARE(view->image(), before);
}

void FilterMenuTest::zoomChangesOnlyThumbnailAndLabel()
{
    QVERIFY(window_->newDocument(QStringLiteral("Zoom"), 64, 64, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    const QImage before = view->image();
    QString first;
    QString afterIn;
    QString afterOut;
    QTimer::singleShot(0, [&] {
        auto* dialog = activeFilterDialog();
        if (!dialog) {
            return;
        }
        auto* label = dialog->findChild<QLabel*>(QStringLiteral("filterZoomLabel"));
        auto* zoomIn = dialog->findChild<QToolButton*>(QStringLiteral("filterZoomIn"));
        auto* zoomOut = dialog->findChild<QToolButton*>(QStringLiteral("filterZoomOut"));
        if (!label || !zoomIn || !zoomOut) {
            dialog->reject();
            return;
        }
        first = label->text();
        zoomIn->click();
        afterIn = label->text();
        zoomOut->click();
        zoomOut->click();
        afterOut = label->text();
        dialog->reject();
    });
    QVERIFY(window_->registry()->dispatch(
        filterId(QStringLiteral("Blur"), QStringLiteral("Gaussian Blur"))));
    QCOMPARE(first, QStringLiteral("100%"));
    QCOMPARE(afterIn, QStringLiteral("200%"));
    QCOMPARE(afterOut, QStringLiteral("50%"));
    QCOMPARE(view->image(), before);
}

// Ctrl++ / Ctrl+- zoom the preview as the buttons do (#243), even with a
// parameter field focused and the frame's input blocked by the open dialog;
// `+` arrives as Ctrl+= or Ctrl+Shift+= on most layouts.
void FilterMenuTest::zoomFollowsKeyboardShortcuts()
{
    QStringList seen;
    QTimer::singleShot(0, [&] {
        auto* dialog = activeFilterDialog();
        if (!dialog) {
            return;
        }
        dialog->activateWindow();
        auto* label = dialog->findChild<QLabel*>(QStringLiteral("filterZoomLabel"));
        auto* field = dialog->findChild<QDoubleSpinBox*>();
        if (!QTest::qWaitForWindowActive(dialog) || !label || !field) {
            dialog->reject();
            return;
        }
        field->setFocus();
        seen.append(label->text());
        QTest::keyClick(field, Qt::Key_Equal, Qt::ControlModifier);
        seen.append(label->text());
        QTest::keyClick(field, Qt::Key_Minus, Qt::ControlModifier);
        seen.append(label->text());
        QTest::keyClick(field, Qt::Key_Plus, Qt::ControlModifier | Qt::ShiftModifier);
        seen.append(label->text());
        QTest::keyClick(field, Qt::Key_Plus, Qt::ControlModifier | Qt::KeypadModifier);
        seen.append(label->text());
        dialog->reject();
    });
    QVERIFY(window_->registry()->dispatch(
        filterId(QStringLiteral("Blur"), QStringLiteral("Gaussian Blur"))));
    QCOMPARE(seen, QStringList({QStringLiteral("100%"), QStringLiteral("200%"),
                                QStringLiteral("100%"), QStringLiteral("200%"),
                                QStringLiteral("400%")}));
}

void FilterMenuTest::sliderDragDefersPreviewUntilRelease()
{
    QVERIFY(window_->newDocument(QStringLiteral("Drag"), 64, 64, QStringLiteral("rgb"), 8,
                                 QStringLiteral("white")));
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    auto* canvas = window_->imageView();
    QVERIFY(canvas);
    const QImage before = view->image();
    bool held = false;
    bool released = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = activeFilterDialog();
        if (!dialog) {
            return;
        }
        auto* slider = dialog->findChild<QSlider*>();
        if (!slider) {
            dialog->reject();
            return;
        }
        if (!QTest::qWaitFor([&] { return canvas->filterPreviewShownForTest(); }, 5000)) {
            dialog->reject();
            return;
        }
        const QImage initial = canvas->filterPreviewImageForTest();
        slider->setSliderDown(true);
        slider->setValue(qMin(slider->maximum(), slider->value() + 300));
        held = canvas->filterPreviewImageForTest() == initial && view->image() == before;
        slider->setSliderDown(false);
        released = QTest::qWaitFor([&] {
            return canvas->filterPreviewShownForTest()
                && canvas->filterPreviewImageForTest() != initial;
        }, 5000);
        dialog->reject();
    });
    QVERIFY(window_->registry()->dispatch(
        filterId(QStringLiteral("Noise"), QStringLiteral("Add Noise"))));
    QVERIFY(held);
    QVERIFY(released);
    QCOMPARE(view->image(), before);
}

// Zoomed out over a large area the canvas previews a reduced copy (#152) and
// then the exact picture from a worker; the document is untouched until OK,
// which commits at full resolution on a worker under the filter's name.
void FilterMenuTest::zoomedOutPreviewDrawsAReducedCopy()
{
    const auto open = [this](const QString& name) {
        return window_->newDocument(name, 3000, 2400, QStringLiteral("rgb"), 8,
                                    QStringLiteral("white"));
    };
    QVERIFY(open(QStringLiteral("Fresh")));
    pictura::PictureView* fresh = window_->activeView();
    QVERIFY(open(QStringLiteral("Large")));
    pictura::PictureView* view = window_->activeView();
    pictura::ImageView* canvas = window_->imageView();
    QVERIFY(fresh && view && canvas && fresh != view);
    canvas->setZoom(0.1, QPointF(canvas->width() / 2.0, canvas->height() / 2.0));
    const QImage before = view->image();
    const int states = view->history_count();
    const QString addNoise = filterId(QStringLiteral("Noise"), QStringLiteral("Add Noise"));

    bool untouched = false;
    bool exactShown = false;
    QList<double> values;
    const auto preview = [&](bool accept) {
        QTimer::singleShot(0, [&, accept] {
            auto* dialog = activeFilterDialog();
            auto* amount = dialog ? dialog->findChild<QDoubleSpinBox*>() : nullptr;
            if (!amount) {
                if (dialog) {
                    dialog->reject();
                }
                return;
            }
            amount->setValue(amount->value() + 50.0);
            exactShown = QTest::qWaitFor([&] {
                return canvas->filterPreviewShownForTest() && !filter_exact_preview_busy(*view);
            }, 20000);
            if (!exactShown) {
                dialog->reject();
                return;
            }
            untouched = view->image() == before;
            values = dialog->values();
            if (accept) {
                dialog->accept();
            } else {
                dialog->reject();
            }
        });
        return window_->registry()->dispatch(addNoise);
    };

    QVERIFY(preview(false));
    QVERIFY(untouched);
    QVERIFY(exactShown);
    QVERIFY(!canvas->filterPreviewShownForTest());
    QCOMPARE(view->image(), before);
    QCOMPARE(view->history_count(), states);

    untouched = exactShown = false;
    QVERIFY(preview(true));
    QVERIFY(untouched);
    QVERIFY(exactShown);
    QVERIFY(!canvas->filterPreviewShownForTest());
    QCOMPARE(view->history_count(), states + 1);
    QCOMPARE(view->history_label(view->history_index()), QStringLiteral("Filter: Add Noise"));
    QVERIFY(apply_filter_params(*fresh, QStringLiteral("add-noise"), values));
    QCOMPARE(view->image(), fresh->image());
    QVERIFY(view->image() != before);
    // Later cases filter the active document; leave them a small one.
    QVERIFY(window_->closeActiveDocument(false));
    QVERIFY(window_->closeActiveDocument(false));
}

// Only distances in pixels shrink with the reduced copy; an integer radius
// rounds and keeps its minimum, and amounts and levels stay as set.
void FilterMenuTest::pixelParametersScaleWithTheCopy()
{
    const auto scaled = [](const QString& family, const QString& leaf, double scale) {
        const pictura::FilterCommandSpec* spec =
            pictura::filterCommandForPath({QStringLiteral("Filter"), family, leaf});
        QWidget parent;
        pictura::FilterParamControls controls(spec->params, &parent);
        return controls.scaledValues(scale);
    };
    QCOMPARE(scaled(QStringLiteral("Blur"), QStringLiteral("Gaussian Blur"), 0.25),
             QList<double>({1.25}));
    QCOMPARE(scaled(QStringLiteral("Sharpen"), QStringLiteral("Unsharp Mask"), 0.5),
             QList<double>({150.0, 0.5, 0.0}));
    QCOMPARE(scaled(QStringLiteral("Noise"), QStringLiteral("Median"), 0.1), QList<double>({1.0}));
    QCOMPARE(scaled(QStringLiteral("Other"), QStringLiteral("Maximum"), 0.5),
             QList<double>({1.0, 0.0}));
    const pictura::FilterCommandSpec* offsetSpec =
        pictura::filterCommandForPath({QStringLiteral("Filter"), QStringLiteral("Other"),
                                       QStringLiteral("Offset")});
    QWidget offsetParent;
    pictura::FilterParamControls offsetControls(offsetSpec->params, &offsetParent);
    QList<double> offsetValues = offsetControls.values();
    offsetValues[0] = 4.0;
    offsetValues[1] = 4.0;
    offsetControls.setValues(offsetValues);
    const QList<double> offset = offsetControls.scaledValues(0.5);
    QCOMPARE(offset.mid(0, 2), QList<double>({2.0, 2.0}));
}

void FilterMenuTest::scalesUnsuffixedPixelParams()
{
    const auto scaled = [](const char* kind, double scale) {
        const pictura::FilterCommandSpec* spec =
            pictura::filterCommandForKind(QString::fromLatin1(kind));
        if (!spec) {
            return QList<double>();
        }
        QWidget parent;
        pictura::FilterParamControls controls(spec->params, &parent);
        return controls.scaledValues(scale);
    };
    QCOMPARE(scaled("smart-blur", 0.5).value(0), 1.5);
    QCOMPARE(scaled("mosaic", 0.5).value(0), 5.0);
    QCOMPARE(scaled("crystallize", 0.5).value(0), 5.0);
    QCOMPARE(scaled("pointillize", 0.5).value(0), 3.0);
    QCOMPARE(scaled("color-halftone", 0.5).value(0), 4.0);
    QCOMPARE(scaled("mosaic-tiles", 0.5).mid(0, 2), QList<double>({6.0, 2.0}));
}

void FilterMenuTest::oilPaintShineRange()
{
    const pictura::FilterCommandSpec* spec =
        pictura::filterCommandForKind(QStringLiteral("oil-paint"));
    QVERIFY(spec != nullptr);
    QCOMPARE(spec->params.size(), 6);
    const pictura::FilterParamSpec& shine = spec->params.at(5);
    QCOMPARE(shine.label, QStringLiteral("Shine:"));
    QCOMPARE(shine.minimum, 0.0);
    QCOMPARE(shine.maximum, 10.0);
    QCOMPARE(shine.value, 5.5);
    QWidget parent;
    pictura::FilterParamControls controls(spec->params, &parent);
    QList<double> values = controls.values();
    values[5] = 10.0;
    controls.setValues(values);
    QCOMPARE(controls.values().at(5), 10.0);
}

void FilterMenuTest::refusedPreviewRestoresCanvas()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    // A textured picture, so Wave changes the preview.
    QVERIFY(apply_filter_params(*view, QStringLiteral("clouds"), {}));
    auto* canvas = window_->imageView();
    QVERIFY(canvas);
    const QImage before = view->image();
    bool refused = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = activeFilterDialog();
        if (!dialog) {
            return;
        }
        if (!QTest::qWaitFor([&] { return canvas->filterPreviewShownForTest(); }, 3000)) {
            dialog->reject();
            return;
        }
        const QList<QDoubleSpinBox*> spins = dialog->findChildren<QDoubleSpinBox*>();
        if (spins.size() < 3) {
            dialog->reject();
            return;
        }
        // Wavelength Max below Min+1 makes the Wave kernel refuse.
        spins[2]->setValue(spins[1]->value());
        if (!QTest::qWaitFor([&] { return !canvas->filterPreviewShownForTest(); }, 3000)) {
            dialog->reject();
            return;
        }
        refused = true;
        dialog->reject();
    });
    QVERIFY(window_->registry()->dispatch(
        filterId(QStringLiteral("Distort"), QStringLiteral("Wave"))));
    QVERIFY(refused);
    QCOMPARE(view->image(), before);
}

void FilterMenuTest::numericFieldIsCompactAndSliderAlignsLeft()
{
    pictura::PictureView* view = window_->activeView();
    QVERIFY(view != nullptr);
    const pictura::FilterCommandSpec* spec = pictura::filterCommandForPath(
        {QStringLiteral("Filter"), QStringLiteral("Blur"), QStringLiteral("Gaussian Blur")});
    QVERIFY(spec != nullptr);
    pictura::FilterPreviewDialog dialog(view, *spec);
    auto* spin = dialog.findChild<QDoubleSpinBox*>();
    auto* slider = dialog.findChild<QSlider*>();
    auto* unit = dialog.findChild<QLabel*>(QStringLiteral("filterUnit"));
    QVERIFY(spin != nullptr);
    QVERIFY(slider != nullptr);
    QVERIFY(unit != nullptr);
    // The unit is a label beside the box, not text baked into it.
    QVERIFY(spin->suffix().isEmpty());
    QCOMPARE(unit->text(), QStringLiteral("pixels"));
    QVERIFY(spin->minimumWidth() == spin->maximumWidth());
    QVERIFY(spin->maximumWidth() < 160);
    dialog.show();
    QApplication::processEvents();
    // The slider starts at the row's left edge (label column), left of the
    // right-aligned value box.
    const int sliderX = slider->mapTo(&dialog, QPoint(0, 0)).x();
    const int spinX = spin->mapTo(&dialog, QPoint(0, 0)).x();
    QVERIFY2(sliderX < spinX,
             qPrintable(QStringLiteral("slider x=%1 spin x=%2").arg(sliderX).arg(spinX)));
    dialog.reject();
}

void FilterMenuTest::dialogEntriesEndWithEllipsis()
{
    pictura::CommandRegistry* registry = window_->registry();
    QVERIFY(registry != nullptr);
    registry->refresh();
    for (const pictura::FilterCommandSpec& spec : pictura::filterCommands()) {
        QAction* action = registry->action(pictura::commandIdForPath(spec.path));
        QVERIFY2(action != nullptr, qPrintable(spec.kind));
        if (spec.params.isEmpty()) {
            QVERIFY2(!action->text().endsWith(QStringLiteral("…")), qPrintable(spec.kind));
        } else {
            QVERIFY2(action->text().endsWith(QStringLiteral("…")), qPrintable(spec.kind));
        }
    }
}

void FilterMenuTest::colorParameterIsASwatch()
{
    const pictura::FilterCommandSpec* spec = pictura::filterCommandForPath(
        {QStringLiteral("Filter"), QStringLiteral("Artistic"), QStringLiteral("Neon Glow")});
    QVERIFY(spec != nullptr);
    pictura::FilterPreviewDialog dialog(window_->activeView(), *spec);
    auto* swatch = dialog.findChild<pictura::ColorSwatchWidget*>(QStringLiteral("filterColorSwatch"));
    QVERIFY(swatch != nullptr);
    // A box filled with the colour, as in CS6 — not the hex code as text.
    QVERIFY(swatch->text().isEmpty());
    QCOMPARE(swatch->color(), QColor(0, 0, 255));
    const QList<double> values = dialog.values();
    QCOMPARE(values, (QList<double>{5.0, 15.0, 0.0, 0.0, 255.0}));
}

void FilterMenuTest::artisticDialogDefaults()
{
    const auto open = [this](const QString& leaf) {
        const pictura::FilterCommandSpec* spec =
            pictura::filterCommandForPath({QStringLiteral("Filter"), QStringLiteral("Artistic"), leaf});
        return pictura::FilterPreviewDialog(window_->activeView(), *spec).values();
    };
    QCOMPARE(open(QStringLiteral("Plastic Wrap")), (QList<double>{15.0, 9.0, 7.0}));
    // Palette Knife has no randomness, so no Seed.
    QCOMPARE(open(QStringLiteral("Palette Knife")), (QList<double>{25.0, 3.0, 0.0}));
    // No foreground/background swatches; trailing slot is the Seed.
    QCOMPARE(open(QStringLiteral("Colored Pencil")), (QList<double>{4.0, 8.0, 25.0, 1.0}));
    QCOMPARE(open(QStringLiteral("Watercolor")), (QList<double>{9.0, 1.0, 1.0, 1.0}));
    // Texture Canvas (2), Light Direction Bottom (0) / Top (4).
    QCOMPARE(open(QStringLiteral("Rough Pastels")),
             (QList<double>{6.0, 4.0, 2.0, 100.0, 20.0, 0.0, 0.0}));
    QCOMPARE(open(QStringLiteral("Underpainting")),
             (QList<double>{6.0, 16.0, 2.0, 100.0, 4.0, 4.0, 0.0, 1.0}));
}

void FilterMenuTest::underpaintingStaysInOneColumn()
{
    const pictura::FilterCommandSpec* spec = pictura::filterCommandForPath(
        {QStringLiteral("Filter"), QStringLiteral("Artistic"), QStringLiteral("Underpainting")});
    QVERIFY(spec != nullptr);
    pictura::FilterPreviewDialog dialog(window_->activeView(), *spec);
    dialog.show();
    QApplication::processEvents();
    // Relief, Light Direction, Invert and Seed run on below Scaling rather
    // than spilling into a second column.
    const QList<QSlider*> sliders = dialog.findChildren<QSlider*>();
    QVERIFY(sliders.size() >= 2);
    const int x = sliders.first()->mapTo(&dialog, QPoint(0, 0)).x();
    for (QSlider* slider : sliders) {
        QCOMPARE(slider->mapTo(&dialog, QPoint(0, 0)).x(), x);
    }
    dialog.reject();
}


void FilterMenuTest::smartSharpenStacksInOneWideColumn()
{
    const pictura::FilterCommandSpec* spec = pictura::filterCommandForPath(
        {QStringLiteral("Filter"), QStringLiteral("Sharpen"), QStringLiteral("Smart Sharpen")});
    QVERIFY(spec != nullptr);
    QVERIFY(spec->stacked);
    pictura::FilterPreviewDialog dialog(window_->activeView(), *spec);
    dialog.show();
    QApplication::processEvents();
    // Every slider, Shadow and Highlight included, shares one wide column.
    const QList<QSlider*> sliders = dialog.findChildren<QSlider*>();
    QCOMPARE(sliders.size(), 10);
    const int x = sliders.first()->mapTo(&dialog, QPoint(0, 0)).x();
    int lastY = -1;
    for (QSlider* slider : sliders) {
        const QPoint at = slider->mapTo(&dialog, QPoint(0, 0));
        QCOMPARE(at.x(), x);
        QVERIFY(at.y() > lastY);
        lastY = at.y();
        QVERIFY2(slider->parentWidget()->width() >= 360, "rows are widened");
    }
    // More Accurate trails the column, below Highlight Radius.
    QCheckBox* accurate = nullptr;
    for (QCheckBox* box : dialog.findChildren<QCheckBox*>()) {
        if (box->text() == QStringLiteral("More Accurate")) {
            accurate = box;
        }
    }
    QVERIFY(accurate != nullptr);
    QVERIFY(accurate->mapTo(&dialog, QPoint(0, 0)).y() > lastY);
    dialog.reject();
}

namespace {

const pictura::FilterDescriptorRow* descriptorFor(
    const rust::Vec<pictura::FilterDescriptorRow>& rows, const QString& kind)
{
    for (const pictura::FilterDescriptorRow& row : rows) {
        if (row.kind == kind) {
            return &row;
        }
    }
    return nullptr;
}

pictura::FilterDialogKind dialogForKind(const QString& kind)
{
    if (kind == QStringLiteral("lens-flare")) {
        return pictura::FilterDialogKind::LensFlare;
    }
    if (kind == QStringLiteral("lighting-effects")) {
        return pictura::FilterDialogKind::LightingEffects;
    }
    if (kind == QStringLiteral("picture-frame")) {
        return pictura::FilterDialogKind::PictureFrame;
    }
    if (kind == QStringLiteral("reduce-noise")) {
        return pictura::FilterDialogKind::ReduceNoise;
    }
    if (kind == QStringLiteral("field-blur") || kind == QStringLiteral("iris-blur")
        || kind == QStringLiteral("tilt-shift") || kind == QStringLiteral("path-blur")
        || kind == QStringLiteral("spin-blur") || kind == QStringLiteral("blur-gallery")) {
        return pictura::FilterDialogKind::BlurGallery;
    }
    if (kind == QStringLiteral("liquify")) {
        return pictura::FilterDialogKind::Liquify;
    }
    if (kind == QStringLiteral("adaptive-wide-angle")) {
        return pictura::FilterDialogKind::AdaptiveWideAngle;
    }
    if (kind == QStringLiteral("vanishing-point")) {
        return pictura::FilterDialogKind::VanishingPoint;
    }
    if (kind == QStringLiteral("lens-correction")) {
        return pictura::FilterDialogKind::LensCorrection;
    }
    return pictura::FilterDialogKind::Shared;
}

} // namespace

void FilterMenuTest::rowsComeFromTheRustDescriptor()
{
    const rust::Vec<pictura::FilterDescriptorRow> rows = pictura::filter_descriptors();
    for (const pictura::FilterCommandSpec& spec : pictura::filterCommands()) {
        const pictura::FilterDescriptorRow* row = descriptorFor(rows, spec.kind);
        QVERIFY2(row != nullptr, qPrintable(spec.kind));
        QVERIFY2(row->menu, qPrintable(spec.kind));
        QCOMPARE(spec.path, row->path);
        QCOMPARE(spec.label, row->label);
        QCOMPARE(static_cast<int>(spec.dialog), row->dialog);
        QCOMPARE(spec.mapAfterOk, row->map_after_ok);
        QCOMPARE(spec.previewPane, row->preview_pane);
        QCOMPARE(spec.stacked, row->stacked);
        QCOMPARE(spec.previewBelow, row->preview_below);
        QCOMPARE(spec.livePreview, row->live_preview);
        QCOMPARE(static_cast<int>(spec.params.size()), static_cast<int>(row->params.size()));
        int offset = 0;
        for (int i = 0; i < spec.params.size(); ++i) {
            const pictura::FilterParamSpec& param = spec.params.at(i);
            const pictura::FilterParamRow& source = row->params[static_cast<size_t>(i)];
            QCOMPARE(static_cast<int>(param.control), source.control);
            QCOMPARE(param.key, source.key);
            QVERIFY(!param.key.isEmpty());
            QCOMPARE(spec.slot(param.key), offset);
            offset += source.slot_count;
            QCOMPARE(param.label, source.label);
            QCOMPARE(param.minimum, source.minimum);
            QCOMPARE(param.maximum, source.maximum);
            QCOMPARE(param.value, source.value);
            QCOMPARE(param.slotCount, source.slot_count);
            QCOMPARE(param.decimals, source.decimals);
            QCOMPARE(param.suffix, source.suffix);
            QCOMPARE(param.choices, source.choices);
            QCOMPARE(param.initial, source.initial);
            QCOMPARE(param.measuresPixels, source.measures_pixels);
        }
    }

    const pictura::FilterDescriptorRow* gallery = descriptorFor(rows, QStringLiteral("blur-gallery"));
    QVERIFY(gallery != nullptr);
    QVERIFY(!gallery->menu);
    QVERIFY(pictura::filterCommandForKind(QStringLiteral("blur-gallery")) != nullptr);
    for (const pictura::FilterCommandSpec& spec : pictura::filterCommands()) {
        QVERIFY2(spec.kind != QStringLiteral("blur-gallery"), "blur-gallery must not be a menu row");
    }
}

void FilterMenuTest::everyRowOpensOnItsDefaults()
{
    const rust::Vec<pictura::FilterDescriptorRow> rows = pictura::filter_descriptors();
    for (const pictura::FilterCommandSpec& spec : pictura::filterCommands()) {
        if (spec.dialog != pictura::FilterDialogKind::Shared || spec.params.isEmpty()) {
            continue;
        }
        const pictura::FilterDescriptorRow* row = descriptorFor(rows, spec.kind);
        QVERIFY2(row != nullptr, qPrintable(spec.kind));
        QList<double> expected;
        for (const pictura::FilterParamRow& param : row->params) {
            if (!param.initial.isEmpty()) {
                for (double value : param.initial) {
                    expected.append(value);
                }
            } else {
                for (int i = 0; i < param.slot_count; ++i) {
                    expected.append(param.value);
                }
            }
        }
        pictura::FilterPreviewDialog dialog(window_->activeView(), spec);
        QCOMPARE(dialog.values(), expected);
    }
}

void FilterMenuTest::eachKindOpensTheDialogItsDescriptorNames()
{
    for (const pictura::FilterCommandSpec& spec : pictura::filterCommands()) {
        QCOMPARE(static_cast<int>(spec.dialog),
                 static_cast<int>(dialogForKind(spec.kind)));
    }
    const pictura::FilterCommandSpec* displace =
        pictura::filterCommandForPath({QStringLiteral("Filter"), QStringLiteral("Distort"),
                                       QStringLiteral("Displace")});
    QVERIFY(displace != nullptr);
    QVERIFY(displace->mapAfterOk);
    const pictura::FilterCommandSpec* gallery =
        pictura::filterCommandForKind(QStringLiteral("blur-gallery"));
    QVERIFY(gallery != nullptr);
    QCOMPARE(gallery->dialog, pictura::FilterDialogKind::BlurGallery);

    bool opened = false;
    QTimer::singleShot(0, [&] {
        auto* dialog = activeFilterDialog();
        if (!dialog) {
            return;
        }
        opened = true;
        dialog->reject();
    });
    QVERIFY(window_->registry()->dispatch(
        filterId(QStringLiteral("Blur"), QStringLiteral("Gaussian Blur"))));
    QVERIFY(opened);
}

void FilterMenuTest::coloredPencilPreviewCommit()
{
    QVERIFY(window_->newDocument(QStringLiteral("PencilPreview"), 64, 64, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = window_->activeView();
    auto* colors = window_->findChild<pictura::ColorState*>();
    QVERIFY(colors);
    colors->setBackground(QColor(12, 34, 56));
    auto* canvas = window_->imageView();
    QVERIFY(canvas);
    const QImage before = view->image();
    QImage preview;
    bool previewed = false;
    bool workerStarted = false;
    bool workerCompleted = false;
    QImage workerPreview;
    QImage whitePreview;
    QList<double> captured;
    QTimer::singleShot(0, [&] {
        auto* dialog = activeFilterDialog();
        QVERIFY(dialog);
        captured = dialog->values();
        previewed = QTest::qWaitFor([&] {
            return canvas->filterPreviewShownForTest() && !filter_exact_preview_busy(*view);
        }, 5000) && view->image() == before;
        preview = canvas->filterPreviewImageForTest();
        whitePreview = filter_section_image(*view, QStringLiteral("colored-pencil"),
                                            {4, 8, 25, 1}, 0, 0, 64, 64);
        filter_exact_preview_cancel(*view);
        filter_exact_preview_set_delay(*view, 100);
        workerStarted = filter_exact_preview_start(*view, QStringLiteral("colored-pencil"),
                                                   captured, 0, 0, 64, 64, 1.0);
        colors->setBackground(QColor(100, 110, 120));
        if (workerStarted) {
            workerCompleted = QTest::qWaitFor([&] {
                workerPreview = filter_exact_preview_poll(*view);
                return !workerPreview.isNull();
            }, 20000);
        }
        filter_exact_preview_set_delay(*view, 0);
        dialog->accept();
    });
    QVERIFY(window_->registry()->dispatch(filterId(QStringLiteral("Artistic"), QStringLiteral("Colored Pencil"))));
    QCOMPARE(captured, (QList<double>{4, 8, 25, 1, 12, 34, 56}));
    QCOMPARE(filter_last_params(*view), captured);
    QVERIFY(previewed);
    QVERIFY(workerStarted);
    QVERIFY(workerCompleted);
    QVERIFY(!workerPreview.isNull());
    QVERIFY(!whitePreview.isNull());
    QVERIFY(workerPreview != whitePreview);
    QVERIFY(!preview.isNull());
    QCOMPARE(workerPreview, preview);
    QCOMPARE(view->image(), preview);
}

void FilterMenuTest::coloredPencilRepeatAndAction()
{
    auto frame = pictura::test::makeMainWindow();
    QVERIFY(frame);
    QVERIFY(frame->newDocument(QStringLiteral("Replay"), 64, 64, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* view = frame->activeView();
    auto* colors = frame->findChild<pictura::ColorState*>();
    QVERIFY(colors);
    colors->setBackground(QColor(12, 34, 56));
    QString recordedId;
    pictura::CommandParams recorded;
    frame->registry()->setRecordingSink([&](const QString& id, const pictura::CommandParams& params) {
        recordedId = id;
        recorded = params;
    });
    QTimer::singleShot(0, [] { if (auto* dialog = activeFilterDialog()) dialog->accept(); });
    const QString id = filterId(QStringLiteral("Artistic"), QStringLiteral("Colored Pencil"));
    QVERIFY(frame->registry()->dispatch(id));
    QCOMPARE(recordedId, id);
    frame->registry()->setRecordingSink({});
    const QList<double> captured{4, 8, 25, 1, 12, 34, 56};
    QCOMPARE(filter_last_params(*view), captured);
    const QImage original = view->image();
    colors->setBackground(QColor(99, 88, 77));
    QVERIFY(view->undo());
    QVERIFY(frame->registry()->dispatch(QString::fromLatin1(pictura::command_ids::FilterLastFilter)));
    QCOMPARE(view->image(), original);
    QVERIFY(view->undo());
    QVERIFY(frame->registry()->executeRecorded(recordedId, recorded));
    QCOMPARE(view->image(), original);
}

void FilterMenuTest::coloredPencilUsesBackgroundSwatch()
{
    QVERIFY(window_->newDocument(QStringLiteral("Swatch"), 16, 16, QStringLiteral("rgb"), 8, QStringLiteral("white")));
    auto* colors = window_->findChild<pictura::ColorState*>();
    QVERIFY(colors);
    colors->setBackground(QColor(9, 40, 180));
    QList<double> captured;
    QTimer::singleShot(0, [&] {
        auto* dialog = activeFilterDialog();
        QVERIFY(dialog);
        captured = dialog->values();
        dialog->accept();
    });
    QVERIFY(window_->registry()->dispatch(filterId(QStringLiteral("Artistic"), QStringLiteral("Colored Pencil"))));
    QCOMPARE(captured.mid(4), (QList<double>{9, 40, 180}));
}

PICTURA_QT_TEST_MAIN(FilterMenuTest)
#include "tst_filter_menu.moc"
