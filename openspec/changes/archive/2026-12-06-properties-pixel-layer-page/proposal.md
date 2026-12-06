# Proposal: properties-pixel-layer-page

## Why

The Properties panel currently gives a normal pixel layer a read-only summary
(Kind / Size / Position / Blend Mode / Opacity / Fill / Mask / Locks) built in
`PropertiesPanel::showLayer`, with a fixed "Layer Properties" header (issue
#386). Manual testing asked for the CC-style pixel-layer page: a content/mask
header and editable Transform and Align and distribute sections. The issue's
note records that these pages are CC-era; this change deliberately ships the
CC-style page, not a strict CS6 reproduction.

## What Changes

- The layer page gains a header row: a picture tab (content), a Mask tab when
  the layer carries a layer or vector mask, and a title ("Pixel Layer",
  "Background", "Type Layer", "Group").
- The picture and Mask tabs switch between the layer content and the existing
  mask controls, which move to a Mask page.
- Pixel and background layers get a collapsible Transform section: W/H/X/Y in
  pixels, Angle in degrees, an aspect lock, and Mirror H / Mirror V. The fields
  read the layer's document rectangle and edit it through the existing Free
  Transform session; each committed field is one history state.
- Pixel and background layers get a collapsible Align and distribute section:
  the six Align and six Distribute buttons in the Move tool's edge order and an
  Align To menu (Selection / Canvas) that shares the Move tool's state.
- Non-pixel, non-adjustment layers keep the read-only summary; adjustment
  layers are unchanged.
- The mask and vector-mask sections move into a `PropertiesMaskPage`; the new
  pixel content lives in `PropertiesPixelLayer` so the already at-cap
  `properties_panel.cpp` does not grow.

Out of scope: a strict CS6 pixel-layer page, blend/opacity/fill/lock editing on
the new page, and Transform fields for non-pixel layers.

## Capabilities

### New Capabilities

- `ui/properties-panel-pixel-layer`: the pixel-layer content page, its header
  tabs, Transform section, Align and distribute section, and collapsible
  sections.

### Modified Capabilities

- `ui/properties-panel`: a pixel layer now shows its page instead of the
  read-only summary; the summary remains for other non-adjustment layers.
- `ui/properties-panel-masks`: the layer-mask section is the Mask tab's page.
- `ui/properties-panel-vector-masks`: the vector-mask section is the Mask tab's
  page.

## Impact

`crates/pictura-app/cpp/panels/properties_panel.{h,cpp}`,
`properties_pixel_layer.{h,cpp}` (new), `properties_mask_page.{h,cpp}` (new),
`frame_build.cpp` (forward the Align / Distribute signals),
`cmake/sources/panels.cmake`, and `tst_properties_panel`. No engine or
dependency changes.

## Provenance

The layout follows issue #386's mock-up. The Transform and Align pages are
CC-era, as the issue and `docs/02-ui-ux/panels/properties-panel.md` record; no
Adobe source or binary was consulted.
