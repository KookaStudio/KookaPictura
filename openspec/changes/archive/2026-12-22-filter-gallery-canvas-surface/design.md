# Design

## Context

`FilterGalleryDialog::buildPreview()` calls
`previewArea_->setBackgroundRole(QPalette::Dark)`. The theme sets
`QPalette::Dark` to `ramp.border`; Business Class's `border` is gold `#bdac50`,
so the preview viewport is gold instead of the workspace canvas colour.

## Decisions

**D1 — Use the canvas token on the viewport.** Set the preview area's
background role to `QPalette::Window` and set `QPalette::Window` on both the
scroll area and its viewport to `Theme::tokenColor("surface-canvas")`. Business
Class resolves to `#1f2125`; the other families resolve to their existing
workspace canvas tokens.

**D2 — Test the rendered pixel.** `tst_filter_gallery` applies Business Class,
opens the Filter Gallery, asserts the viewport palette role equals the token,
and grabs the viewport to check the top-left corner pixel is `#1f2125`, not the
gold border colour.
