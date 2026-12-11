# Proposal

## Why

#1655 shipped the five CS6 scripted pattern layouts as deterministic
approximations of their names, not as matches of Adobe's output. #1806 asks for
the exact Brick Fill, Cross Weave, Random Fill, Spiral and Symmetry Fill
geometry. The algorithms are closed, and `CONTRIBUTING.md` forbids deriving them
from Adobe source, so the only lawful reference is black-box output from a real
Photoshop install. The committed set was exported from Photoshop CC 2015; a CS6
install was not available, and the five scripts are assumed unchanged from CS6.

## What Changes

- Commit a fixed asymmetric source tile and a Photoshop capture set for all five
  scripts, at an even square and an odd non-square canvas, with a plain pattern
  fill baseline.
- Add a normalization script and a Rust oracle that compare the engine's layouts
  against the captures by placement, orientation, symmetry, gap structure and
  colour-variance envelope.
- Replace the per-pixel approximation formulas with a deterministic stamp model
  fitted to the captures, keeping the fixed seed and bounded-work guarantees.
- Preserve the existing Fill dialog, action replay, selection, blend, opacity,
  transparency and undo behavior; no Adobe source, third-party scripts or `.pat`
  export enter the change.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/pattern-authoring`: the Scripted pattern layouts requirement changes from
  deterministic approximations to capture-fitted parity with the committed
  Photoshop set within a stated visual-similarity tolerance.

## Impact

`crates/pictura-paint` (layout engine and oracle test), the Photoshop fixtures under
`crates/pictura-paint/tests/fixtures/cs6-scripted/`, a capture-normalization
script, and the existing scripted-fill bridge and Qt tests. No new dependency.
