#pragma once

namespace pictura {

// The Camera Raw dialog's toolbar tools, all acting on the preview and the
// shared tool state.
enum class AcrTool {
    Zoom,
    Hand,
    WhiteBalance,
    ColorSampler,
    TargetedAdjustment,
    Crop,
    Straighten,
    AdjustmentBrush,
    GraduatedFilter,
    RadialFilter,
    SpotRemoval,
    RedEye,
};

inline constexpr bool acrToolAvailable(AcrTool)
{
    return true;
}

} // namespace pictura
