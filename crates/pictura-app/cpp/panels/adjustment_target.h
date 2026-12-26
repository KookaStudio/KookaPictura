#pragma once

namespace pictura {

// The Properties header shows one page even when Layers also outlines a vector path.
enum class AdjustmentTarget { Content, LayerMask, VectorMask, EmptyMasks, AddMask, AddVector };

} // namespace pictura
