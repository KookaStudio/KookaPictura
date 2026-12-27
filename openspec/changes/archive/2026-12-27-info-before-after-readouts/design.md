## Context

`PictureView::composite_argb` already resolves one pixel of the picture as
shown, live previews included, so "after" exists. "Before" exists too, as state
the engine keeps for Cancel: a dialog preview holds a `PreviewBaseline` for its
layer, and a Properties edit holds the pre-gesture layers in `DisplayPreview`.

## Goals / Non-Goals

- Goals: paired values for the pointer and samplers in every Image >
  Adjustments dialog and for Properties adjustment edits.
- Non-goals: filter dialogs, sample-size averaging and the gamut warning
  (#1970), the "Layer pixel" detail row, and the Histogram panel.

## Decisions

- **"Before" for a Properties edit is the picture when the edit began.** The
  spec does not define it; the project owner chose this over the picture
  without the layer. The pair shows from the first change until the commit (the
  release of a control, or the 500 ms commit delay) or Esc.
- **The preview session records what it previews.** Filters and adjustments
  share one session slot, so `FilterPreview` carries a `PreviewSource` and a
  mask preview an `adjustment` flag. HDR Toning runs as a filter but is an
  Image > Adjustments command, so it counts as an adjustment.
- **One pixel, not one canvas.** "Before" composites one pixel of a
  copy-on-write document clone with the original layer put back. A section
  baseline would copy whole planes to be put back, so for 8-bit layers without
  effects the layer is reduced to that pixel instead.
- **Points outside a section preview are adjusted on their own.** Variations,
  Replace Color, and Match Color preview only the visible section; a sampler
  scrolled out of view would otherwise read an unadjusted "after". Those
  adjustments are pointwise, so the stored adjustment runs on that pixel.
- **The panel follows the view's signals.** A region preview emits only
  `regionDamaged`, which does not refresh the panels. The Info panel coalesces
  it to one color refresh per event-loop turn, and only while a preview is live
  or a pair is showing, so painting costs nothing extra.
- **Hover passes a position, not an event.** The dialog input blocker reports
  the document position under a buttonless move to the frame, which gives it to
  the Info panel. The canvas and its tools still receive nothing.
- **Opacity stays single.** It is a layer property that no adjustment changes.

## Risks / Trade-offs

- For 16- and 32-bit documents a section baseline is still restored whole for
  each read; only Replace Color and Match Color on such documents pay it.
