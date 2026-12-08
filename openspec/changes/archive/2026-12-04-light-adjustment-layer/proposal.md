# Proposal

## Why

Parity row `P-FLT-41` records the CC Light adjustment layer as a missing
in-scope capability (#1517). Pictura already renders the Camera Raw Basic tone
controls in Pictura Raw, but only inside the raw-develop dialog. There is no
non-destructive layer that applies them to a layered document.

## What Changes

- Add `Adjustment::Light` with the six controls of the Camera Raw Basic Light
  group: Exposure (−5…+5 EV), Contrast, Highlights, Shadows, Whites and Blacks
  (each −100…+100), all defaulting to 0. The control set is pinned to the Camera
  Raw Light group by decision on #1517. No CC reference was consulted beyond
  that.
- Render Light through one per-pixel kernel shared with the Pictura Raw Basic
  stage, so the two cannot drift. The kernel is an approximation (Adobe's
  curves are closed) and stays marked `ponytail:`.
- Apply Light at native depth (8, 16 and 32 bits) on the CPU. It has no GPU
  route; the GPU compositor declines a Light layer and the CPU composites it.
- Add a `Light` catalogue row after Selective Color. The row gives Image >
  Adjustments > Light…, Layer > New Adjustment Layer > Light…, the Layers panel
  creation menu entry, an Adjustments panel tile and menu row, and a Properties
  panel page.
- Persist Light in PSD and PSB under the project-owned additional-layer-info key
  `PkLt`. Photoshop does not read it; the file's composite still shows the
  adjustment.
- Reuse the vendored the previous outline set `sun` glyph as `adjustments.light`.
- Tick the roadmap item and move `P-FLT-41` to Complete with the approximation
  noted.

Out of scope: matching Adobe's on-disk Light key (no oracle file), a GPU route,
Light presets, and Light as a Smart Filter.

## Capabilities

### New Capabilities

- `imaging/light-adjustment`: the Light controls, their rendering at every
  depth, the layer's entry points and editing, and its PSD persistence.

### Modified Capabilities

- `imaging/adjustment-catalogue`: seventeen dialog and layer kinds, with Light
  last.
- `imaging/adjustment-layers`: the creation path supports Light; the panel menu
  has twenty entries.
- `imaging/image-adjustments`: the oracle table classifies Light as having no
  ImageMagick equivalent.
- `ui/adjustments-panel`: the grid and the panel menu gain Light.

## Impact

`pictura-core` (kind and params), `pictura-adjust` (kernel, 8-bit and native
apply), `pictura-codec` (`PkLt` encode/decode and defaults), `pictura-render`
(catalogue row, block decode, parameter page), `pictura-app` (command manifest,
icon, Qt tests), `pictura-script` (command catalogue golden), and the trackers
`ROADMAP.md` and `PARITY.md`.
