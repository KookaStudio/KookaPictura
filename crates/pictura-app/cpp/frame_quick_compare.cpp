#include "frame_includes.h"

#include "api/view_bridge.h"
#include "image_view_compare.h"
#include "quick_compare_bar.h"

#include <QtCore/QPointer>
#include <QtWidgets/QComboBox>

namespace pictura {
namespace {
    const QString compareCommand = QString::fromLatin1(command_ids::ViewQuickCompare);
} // namespace

void PicturaMainWindow::wireQuickCompare()
{
    commandRegistry()->setHandler(compareCommand, [this] {
        if (ImageView* canvas = imageView()) {
            setQuickCompareActive(canvas, !canvas->quickCompare()->active());
        }
    });
    commandRegistry()->setEnabledProvider(compareCommand, [this] {
        return activeView() && activeView()->has_document() && imageView();
    });
    commandRegistry()->setCheckedProvider(compareCommand, [this] {
        return imageView() && imageView()->quickCompare()->active();
    });
    connect(toolbox_, &Toolbox::quickCompareToggled, this, [this](bool) {
        commandRegistry()->dispatch(compareCommand);
    });
    // Picking any tool ends the comparison (CC 28.0).
    connect(tools_, &ToolController::activeToolChanged, this, [this]() {
        if (ImageView* canvas = imageView(); canvas && canvas->quickCompare()->active()) {
            setQuickCompareActive(canvas, false);
        }
    });

    quickComparePage_ = new QuickCompareOptionsPage(optionsBar_);
    quickComparePage_->hide();
    connect(quickComparePage_, &QuickCompareOptionsPage::modeChosen, this, [this](int mode) {
        if (ImageView* canvas = imageView()) {
            canvas->quickCompare()->setMode(QuickCompare::Mode(mode));
        }
    });
    connect(quickComparePage_, &QuickCompareOptionsPage::zoomNavigationChosen, this,
            [this](bool zoom) {
                if (ImageView* canvas = imageView()) {
                    canvas->quickCompare()->setZoomNavigation(zoom);
                }
            });
    connect(quickComparePage_, &QuickCompareOptionsPage::doneRequested, this, [this] {
        if (ImageView* canvas = imageView()) {
            setQuickCompareActive(canvas, false);
        }
    });
    syncQuickCompare();
}

void PicturaMainWindow::wireQuickCompareCanvas(DocWindow& window)
{
    ImageView* canvas = window.canvas;
    QPointer<PictureView> view = window.doc ? window.doc->view : nullptr;
    canvas->quickCompare()->setCrop([view](int level, int x, int y, int w, int h) {
        return view ? quick_compare_crop(*view, level, x, y, w, h) : QImage();
    });
    connect(canvas->quickCompare(), &QuickCompare::changed, this, [this, canvas] {
        if (canvas == imageView()) {
            syncQuickCompare();
        }
    });
    connect(canvas->quickCompare(), &QuickCompare::exitRequested, this,
            [this, canvas] { setQuickCompareActive(canvas, false); });
}

void PicturaMainWindow::setQuickCompareActive(ImageView* canvas, bool active)
{
    if (!canvas) {
        return;
    }
    if (active) {
        const DocWindow* window = documents_->windowOfCanvas(canvas);
        PictureView* view = window && window->doc ? window->doc->view : nullptr;
        if (!view || !view->has_document() || !quick_compare_available(*view)) {
            syncQuickCompare();
            return;
        }
        canvas->setFocus(Qt::OtherFocusReason);
    }
    canvas->quickCompare()->setActive(active);
    syncQuickCompare();
}

void PicturaMainWindow::syncQuickCompare()
{
    if (!toolbox_ || !optionsBar_ || !quickComparePage_) {
        return;
    }
    ImageView* canvas = imageView();
    const bool enabled = canvas && activeView() && activeView()->has_document();
    QuickCompare* compare = canvas ? canvas->quickCompare() : nullptr;
    const bool active = enabled && compare->active();
    toolbox_->setQuickCompareState(enabled, active);
    if (QAction* action = commandRegistry()->action(compareCommand)) {
        commandRegistry()->applyState(action);
    }
    if (active) {
        quickComparePage_->sync(int(compare->mode()), compare->zoomNavigation());
        optionsBar_->showPage(quickComparePage_);
        quickComparePageShown_ = true;
    } else if (quickComparePageShown_) {
        quickComparePageShown_ = false;
        optionsBar_->showActivePage();
    }
}

} // namespace pictura
