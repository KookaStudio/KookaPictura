## Why

When zoomed in, the Eyedropper and the other sampling tools round the pointer to the nearest grid line. A click past a pixel's middle reads the next pixel, while the Info panel reports the pixel under the pointer (#2085).

## What Changes

- Every tool that samples a color or sets a source point uses the pixel under the pointer, the one the Info panel reports: the Eyedropper, temporary Alt sampling, the HUD color picker, the Color Picker, Color Range, Replace Color and Hue/Saturation canvas eyedroppers, Mixer Brush Alt loading, and Clone Stamp and Healing Brush source points.
- Clone Stamp and Healing Brush measure the source offset from the pixel under the pointer, and the clone overlay follows the same pixel.
- A Color Sampler lands on the clicked pixel. Its crosshair is drawn at the pixel's middle and grabbed from there.
- Notes and Count marks keep their placement.

## Capabilities

### New Capabilities

- `tools/pointer-pixel-sampling`: which document pixel a sampling tool reads for a pointer position.

### Modified Capabilities

- `tools/color-sampler` adds the crosshair position and grab area.

## Impact

The tool handlers, sampling dialogs and sampler overlay in `crates/pictura-app/cpp`. Stored sampler positions and file formats do not change.
