## REMOVED Requirements

### Requirement: A backdrop a reduction would misdraw is composited exactly

**Reason**: Compositing the whole on-screen patch at full resolution costs 104 ms
at fit zoom on a 4000×4000 document when a small unfaithful layer is elsewhere.
The view preview now bakes unfaithful layers and reduces the document.

**Migration**: Use "A backdrop a reduction would misdraw is reduced from baked
rasters"; the `mvp_unfaithful_backdrop` scenario covers the baked reduction and
`mvp_unfaithful_fallback` covers the exact fallback.

## ADDED Requirements

### Requirement: A backdrop a reduction would misdraw is reduced from baked rasters

Above level 0, when the backdrop (the document with every member hidden) or the
above-layer patch holds a visible layer a reduced copy would not draw
faithfully, the view preview SHALL still be built by rendering each visible
unfaithful leaf layer once at full resolution over its own reach and reducing a
copy of the document with that plain raster in its place. The result is
approximate where an effect or blend reads the layers below and at antialiased
edges. A visible group that itself carries effects SHALL fall back to compositing
the patch at full resolution and reducing it as the display pyramid reduces the
composite, so the fallback equals the pyramid's pixels for that patch. An
unfaithful leaf layer with no bounded reach paints nothing and SHALL be replaced
by an empty layer.

#### Scenario: A styled layer elsewhere reduces from a baked raster [mvp_unfaithful_backdrop]

- **WHEN** a large plain layer is pressed at level 2 in a document that also
  holds a small styled layer elsewhere below it
- **THEN** a view preview is built, and its backdrop is the reduction of the
  document with the styled layer replaced by its full-resolution raster over its
  reach, which differs from the exact display pyramid at its partial-alpha edges

#### Scenario: An unbounded unfaithful layer keeps the exact backdrop [mvp_unfaithful_fallback]

- **WHEN** a large plain layer is pressed at level 2 in a document that also
  holds a visible group carrying effects below it
- **THEN** a view preview is built, and its backdrop equals the display pyramid
  of the document with the moving layer hidden over the same patch

## MODIFIED Requirements

### Requirement: A Move press on the CPU stays within 50 ms

With GPU compute off, on a 4000×4000 RGB document with canvas-sized layers whose
visible layers reduce faithfully, a Move press on one plain layer or a move group
at fit and at 100 %, on a styled layer at fit and at 100 %, and on a plain layer
at fit in a document holding a small styled layer elsewhere, SHALL build its
preview within 50 ms on the reference machine, and a release SHALL return to the
event loop within 50 ms. A press at a reduced level whose unfaithful layer's
reach is the whole canvas (#1933) and any composite of a canvas-sized styled
layer (#1932) MAY exceed it.

#### Scenario: Press and release are timed on the CPU [mvp_cpu_budget]

- **WHEN** `move_gesture_profile` runs at `PICTURA_PROFILE_SIDE=4000` in a release
  build, and on a real display a 4000×4000 document is dragged with GPU compute
  off
- **THEN** the one-layer, group, styled-at-fit, styled-at-100% and small
  styled-elsewhere-at-fit presses and the release report 50 ms or less, and
  those drags start and end without a visible stall
