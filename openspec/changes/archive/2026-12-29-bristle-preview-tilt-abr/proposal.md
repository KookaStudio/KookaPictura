# Proposal: bristle-preview-tilt-abr

## Why

The bristle engine ships, but issue #1520 lists three gaps: the Brush panel has
no turnable view of the brush head, Brush Projection ignores half of a pen's
tilt on a bristle tip, and `.abr` import skips every bristle brush. Reading the
`.abr` keys also shows that Photoshop has ten shapes and wider Length and
Thickness ranges than the engine accepts.

## What Changes

- The Brush panel shows a bristle head that turns with a drag or the arrow keys.
- With Brush Projection on, both tilt axes turn and lengthen a bristle tip's
  tracks, in Brush and Mixer Brush strokes. Strokes without tilt are unchanged.
- `.abr` import reads bristle tips, and choosing one in the picker sets the
  bristle controls.
- Four shapes join the list (Round Blunt, Round Angle, Flat Point, Flat Angle).
  Round is now labelled Round Point and Flat is labelled Flat Blunt. Length
  reaches 500 % and Thickness 200 %. Stored shape numbers do not change.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/bristle-brushes`: shapes, ranges, projection, and preview geometry.
- `ui/brush-panel`: the ranges, the shape list, and the turnable preview.
- `ui/brush-preset-picker`: imported bristle presets apply.
- `codec/preset-libraries`: `.abr` bristle tips and their native storage.

## Impact

- `pictura-paint`, `pictura-codec`, and the app's paint bridge, Brush panel, and
  preset picker. No new dependency.
- A native preset set holding a bristle brush uses a new payload tag, so an
  older build rejects that set.

## Provenance

Adobe does not document the `.abr` bristle keys. They come from AbrKit (MIT) and
are recorded in `preset_library/README.md`. No CS6 file has confirmed them, and
the projection and preview remain approximations.
