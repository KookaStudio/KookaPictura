#include "frame_quick_compare.h"

#include "api/engine_bridge.h"
#include "command_ids.h"
#include "commands.h"
#include "frame.h"
#include "image_view.h"
#include "image_view_compare.h"
#include "options_bar.h"
#include "quick_compare_bar.h"
#include "toolbox.h"
#include "tools.h"

#include <QtGui/QAction>

namespace pictura {
namespace {
    const QString compareCommand = QString::fromLatin1(command_ids::ViewQuickCompare);
} // namespace

QuickCompareUi::QuickCompareUi(PicturaMainWindow* frame, CommandRegistry* commands,
                               Toolbox* toolbox, OptionsBar* optionsBar, ToolController* tools)
    : QObject(frame)
    , frame_(frame)
    , commands_(commands)
    , toolbox_(toolbox)
    , optionsBar_(optionsBar)
{
    commands_->setHandler(compareCommand, [this] {
        if (ImageView* canvas = frame_->imageView()) {
            setActive(canvas, !canvas->quickCompare()->active());
        }
    });
    commands_->setEnabledProvider(compareCommand, [this] {
        return frame_->activeView() && frame_->activeView()->has_document() && frame_->imageView();
    });
    commands_->setCheckedProvider(compareCommand, [this] {
        return frame_->imageView() && frame_->imageView()->quickCompare()->active();
    });
    connect(toolbox_, &Toolbox::quickCompareToggled, this,
            [this](bool) { commands_->dispatch(compareCommand); });
    // Picking any tool ends the comparison (CC 28.0).
    connect(tools, &ToolController::activeToolChanged, this, [this]() {
        if (ImageView* canvas = frame_->imageView(); canvas && canvas->quickCompare()->active()) {
            setActive(canvas, false);
        }
    });

    page_ = new QuickCompareOptionsPage(optionsBar_);
    page_->hide();
    const auto onCanvas = [this](auto apply) {
        if (ImageView* canvas = frame_->imageView()) {
            apply(canvas->quickCompare());
        }
    };
    connect(page_, &QuickCompareOptionsPage::modeChosen, this, [onCanvas](int mode) {
        onCanvas([mode](QuickCompare* compare) { compare->setMode(QuickCompare::Mode(mode)); });
    });
    connect(page_, &QuickCompareOptionsPage::zoomNavigationChosen, this, [onCanvas](bool zoom) {
        onCanvas([zoom](QuickCompare* compare) { compare->setZoomNavigation(zoom); });
    });
    connect(page_, &QuickCompareOptionsPage::doneRequested, this, [this] {
        if (ImageView* canvas = frame_->imageView()) {
            setActive(canvas, false);
        }
    });
    sync();
}

void QuickCompareUi::wireCanvas(ImageView* canvas, PictureView* view)
{
    if (!canvas) {
        return;
    }
    QPointer<PictureView> source = view;
    views_.insert(canvas, source);
    connect(canvas, &QObject::destroyed, this, [this, canvas] { views_.remove(canvas); });
    canvas->quickCompare()->setCrop([source](int level, int x, int y, int w, int h) {
        return source ? quick_compare_crop(*source, level, x, y, w, h) : QImage();
    });
    connect(canvas->quickCompare(), &QuickCompare::changed, this, [this, canvas] {
        if (canvas == frame_->imageView()) {
            sync();
        }
    });
    connect(canvas->quickCompare(), &QuickCompare::exitRequested, this,
            [this, canvas] { setActive(canvas, false); });
}

void QuickCompareUi::setActive(ImageView* canvas, bool active)
{
    if (!canvas) {
        return;
    }
    if (active) {
        PictureView* view = views_.value(canvas);
        if (!view || !view->has_document() || !quick_compare_available(*view)) {
            sync();
            return;
        }
        canvas->setFocus(Qt::OtherFocusReason);
    }
    canvas->quickCompare()->setActive(active);
    sync();
}

void QuickCompareUi::sync()
{
    ImageView* canvas = frame_->imageView();
    const bool enabled = canvas && frame_->activeView() && frame_->activeView()->has_document();
    QuickCompare* compare = canvas ? canvas->quickCompare() : nullptr;
    const bool active = enabled && compare->active();
    toolbox_->setQuickCompareState(enabled, active);
    if (QAction* action = commands_->action(compareCommand)) {
        commands_->applyState(action);
    }
    if (active) {
        page_->sync(int(compare->mode()), compare->zoomNavigation());
        optionsBar_->showPage(page_);
        pageShown_ = true;
    } else if (pageShown_) {
        pageShown_ = false;
        optionsBar_->showActivePage();
    }
}

} // namespace pictura
