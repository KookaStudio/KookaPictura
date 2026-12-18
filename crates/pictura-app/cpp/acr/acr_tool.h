#pragma once

namespace pictura {

// The Camera Raw dialog's toolbar tools. Zoom, Hand, White Balance, and Color
// Sampler act on the preview; the remaining tools are listed for parity and
// stay disabled until their adjustment models exist.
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

inline constexpr bool acrToolAvailable(AcrTool tool)
{
    return tool == AcrTool::Zoom || tool == AcrTool::Hand || tool == AcrTool::WhiteBalance
        || tool == AcrTool::ColorSampler;
}

} // namespace pictura
