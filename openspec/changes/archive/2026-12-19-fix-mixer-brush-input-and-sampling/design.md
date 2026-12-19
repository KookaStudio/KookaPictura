## Decisions

Apply the existing shape dynamics size calculation to Mixer Brush dabs for the popup's two device controls. Keep the existing spacing, pickup source, paint mode and opacity.

Use the engine's brush coverage for both solid and varying Alt-click loads. Accumulate alpha-weighted colors from the visible composite in row bands into a representative color and a grid with at most 64 samples per side. Preserve the previous brush load when covered pixels are transparent. Approximate large bristle footprints on a bounded coverage grid to limit work per track.

## Verification

The engine check compares rendered dab footprints. Qt checks sample paint with an opaque area outside a narrow brush tip, including a large diameter that exercises multiple bands.
