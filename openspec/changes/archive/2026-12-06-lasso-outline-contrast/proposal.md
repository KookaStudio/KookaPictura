# Proposal

## Why

The live lasso outline uses one fixed pair of colours (a white base and a
black dash) regardless of the canvas underneath it. That pair reads on most
images, but it is weakest over saturated midtones, where neither black nor
white is a strong local contrast, and the issue asks for the outline colour to
be chosen from the displayed image underneath the trace.

## What Changes

- Choose the live lasso outline colours locally from the pixels the canvas is
  actually displaying under each part of the trace.
- Use near-white over dark pixels, near-black over light pixels, a black or
  white stroke over low-saturation pixels (whichever has the stronger contrast),
  and a complementary-hue stroke over saturated midtones.
- Keep the existing marching-ants animation: the local base colour is solid and
  the contrasting dash continues to animate.
- Apply the adaptive outline only to the Lasso, Polygonal Lasso, and Magnetic
  Lasso live previews. Marquee, patch, and content-aware-move previews keep the
  current fixed outline.
- Do not change selection commit, cancel, feather, anti-aliasing, or combine
  behaviour; only the drawing preview changes.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/shape-selection-tools`: add the adaptive live lasso outline contrast
  contract and its local-colour scenarios.

## Impact

- Changes `crates/pictura-app/cpp/image_view.{h,cpp}`,
  `image_view_overlays.cpp`, the three lasso tool handlers, the image-view
  source list, and a new Qt Test suite.
- Adds one image-view translation unit for the adaptive preview so
  `image_view.cpp` stays inside its file-size ceiling.
- No engine, document-format, bridge, or dependency changes.
