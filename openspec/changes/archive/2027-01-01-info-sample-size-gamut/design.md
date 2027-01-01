## Context

`sample_argb_scoped` averages the Eyedropper's box, but reads it from a scope
document it composites whole. The Info panel reads one pixel of the picture as
shown, live previews included.

## Goals / Non-Goals

- Goals: one averaging rule for the Eyedropper and the Info panel, in single,
  before/after, and 32-bit scene readouts; the CMYK gamut mark.
- Non-goals: the Eyedropper's Sample source (the panel keeps reading the picture
  as shown), a Sample Size control in the Color Sampler's options bar, and the
  "Layer pixel" detail row.

## Decisions

- **Samplers read with the live Sample Size.** Issue #1970 asks for a size
  stored per sampler. `info-panel.md` records that Photoshop files store none
  and that every sampler reads with the live setting; #1969 shipped on that
  basis, so the documentation wins.
- **One rule, shared code.** The clamped box and the integer mean move out of
  `sample_argb_scoped` into helpers that both readers call.
- **Only the box is composited.** The panel reads the box through the same
  region path as the single pixel, so at most 101 × 101 pixels are composited.
- **A preview section must hold the whole box.** Otherwise the adjustment runs
  on the box from the original layer, as it already does for a single pixel
  outside the section.
- **The mark is the picker's predicate on the displayed color.** It is appended
  to each CMYK value, and each side of a pair is judged on its own. Total Ink is
  a sum, not a CMYK value, and stays unmarked.

## Risks / Trade-offs

- Match Color gives the panel an image of the visible section only. An average
  at that section's edge uses the pixels inside it, and a sampler outside it
  reads the unadjusted picture.
- For 16- and 32-bit documents and layers with effects, a section preview's
  original layer is still restored whole on each preview update. 8-bit layers
  restore the sampled box alone.
