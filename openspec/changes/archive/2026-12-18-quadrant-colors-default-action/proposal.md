## Why

Issue #1897 asks for usable out-of-the-box default Actions. The compiled-in
`Default Actions` set now ships Vignette, Frame Channel, Wood Frame, Cast
Shadow, Water Reflection, Custom RGB to Grayscale, Molten Lead, and Sepia
Toning, but the Photoshop-style `Quadrant Colors` action is still missing,
along with replay for rectangular percentage selections and destructive Color
Balance.

## What Changes

- Add `Quadrant Colors` as the ninth action in the compiled-in `Default
  Actions` set, after Sepia Toning (layer) and before Duplicate Layer.
- Represent its fifteen steps as app-native commands with recorded parameters:
  Make snapshot, Convert Mode (RGB), Duplicate current layer, Desaturate,
  Levels (composite channel, Gamma 1.1), Curves (composite channel, points
  0,0 / 37,30 / 223,230 / 255,255), four Set Selection rectangle steps
  (percentage quadrants) each followed by a Color Balance step (midtones
  35/-35/-35, -30/20/-30, -35/0/20, and 3/0/-65, with Preserve Luminosity),
  and a final Set Selection (none).
- Add replay for `select.set` targeting a rectangle with Top/Left/Bottom/Right
  percentages, and for `image.adjustments.color.balance` with shadow, midtone,
  and highlight levels plus Preserve Luminosity.
- Show the new step parameter labels in the Actions tree, including `Gamma:
  1.1`, `To: rectangle`, `Top/Left/Bottom/Right: …%`, `Shadow Levels: …`,
  `Midtone Levels: …`, `Highlight Levels: …`, and `With Preserve Luminosity`.
- Bump the persisted default-actions upgrade revision to 11 so older palettes
  gain the new action once after Sepia Toning.
- No Adobe preset file is added; the action remains project-authored and
  compiled in.

## Capabilities

### Modified Capabilities

- `document/action-engine`: the default library includes `Quadrant Colors`
  and the new default action replays its steps out of the box.
- `ui/actions-panel`: the tree renders the new default action's parameter
  labels.

## Impact

`crates/pictura-script` (compiled-in default set, command definitions, tests),
`crates/pictura-app` (replay executors, Actions tree parameter display, Qt
replay/upgrade tests). No PSD/PSB, `.atn` container, dependency, or
documentation changes.
