#include "selftest_run.h"

#include "dialogs.h"

namespace pictura::selftest {

SelfTestRun::SelfTestRun(PicturaMainWindow& frame, SelfTestReport& report)
    : reportGuard_(report)
    , documents_(frame)
{
    previousTool_ = documents_.frame.activeTool();
    setUnsavedPromptInteractive(false);
    setNonInteractiveUnsavedChoice(UnsavedChoice::Discard);
    setTransformPromptInteractive(false);
    setCropPromptInteractive(false);
    // The checks measure exact drag geometry next to document edges; View >
    // Snap (#305) is covered by tst_view_snap*, so the run turns it off.
    if (auto* tools = documents_.frame.findChild<ToolController*>()) {
        previousSnap_ = tools->snapSettings();
        SnapSettings off = previousSnap_;
        off.enabled = false;
        tools->setSnapSettings(off);
    }
}

SelfTestRun::~SelfTestRun()
{
    documents_.frame.setActiveTool(previousTool_);
    documents_.closeAll();
    if (auto* tools = documents_.frame.findChild<ToolController*>()) {
        tools->setSnapSettings(previousSnap_);
    }
}

}  // namespace pictura::selftest
