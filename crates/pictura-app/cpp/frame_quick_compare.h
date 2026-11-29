#pragma once

#include <QtCore/QHash>
#include <QtCore/QObject>
#include <QtCore/QPointer>

namespace pictura {

class CommandRegistry;
class ImageView;
class OptionsBar;
class PictureView;
class PicturaMainWindow;
class QuickCompareOptionsPage;
class ToolController;
class Toolbox;

// The frame side of Quick Compare (#1515): the View command, the toolbox
// button, the options-bar page, the tool-change exit, and each canvas's
// baseline source. The comparison itself lives on the canvas (QuickCompare).
class QuickCompareUi : public QObject {
public:
    QuickCompareUi(PicturaMainWindow* frame, CommandRegistry* commands, Toolbox* toolbox,
                   OptionsBar* optionsBar, ToolController* tools);

    // A ready window's canvas: give it the baseline of `view`.
    void wireCanvas(ImageView* canvas, PictureView* view);
    void setActive(ImageView* canvas, bool active);
    // Project the active canvas's state onto the button, command and bar.
    void sync();

private:
    PicturaMainWindow* frame_;
    CommandRegistry* commands_;
    Toolbox* toolbox_;
    OptionsBar* optionsBar_;
    QuickCompareOptionsPage* page_ = nullptr;
    bool pageShown_ = false;
    QHash<const ImageView*, QPointer<PictureView>> views_;
};

} // namespace pictura
