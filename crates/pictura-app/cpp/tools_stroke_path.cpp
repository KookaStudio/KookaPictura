// Stroke Path (#1764): the Paths panel drives a painting tool's own handler
// along a path, as a drag would, so the stroke honours that tool's options.

#include "tools.h"

#include "tool_handler.h"

namespace pictura {

bool ToolController::strokeAlongPath(ToolId tool,
                                     const std::vector<std::vector<PathStrokeSample>>& runs)
{
    ToolHandler* handler = registry_.forTool(tool);
    if (!handler || !view() || dragging_) {
        return false;
    }
    const double pointerPressure = pressure_;
    bool stroked = false;
    for (const auto& run : runs) {
        if (run.size() < 2) {
            continue;
        }
        pressure_ = run.front().pressure;
        handler->onPress(*this, run.front().pos, Qt::NoModifier);
        if (!dragging_) {
            // The tool refused (no Clone Stamp source, a locked layer, ...).
            break;
        }
        for (std::size_t i = 1; i < run.size(); ++i) {
            pressure_ = run[i].pressure;
            handler->onMove(*this, run[i].pos, Qt::NoModifier);
        }
        handler->onRelease(*this, run.back().pos, Qt::NoModifier);
        dragging_ = false;
        stroked = true;
    }
    pressure_ = pointerPressure;
    return stroked;
}

} // namespace pictura
