#pragma once

#include <array>

namespace pictura {

// Panel Options thumbnail heights by index (None/Small/Medium/Large).
constexpr std::array<int, 4> kPathThumbHeights{0, 16, 32, 48};

// CS6's Make Work Path tolerance range in pixels.
constexpr double kMinWorkPathTolerance = 0.5;
constexpr double kMaxWorkPathTolerance = 10.0;

// CS6's Clipping Path flatness range in device pixels; blank is the default.
constexpr double kMinClipFlatness = 0.2;
constexpr double kMaxClipFlatness = 100.0;

} // namespace pictura
