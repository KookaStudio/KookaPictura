# navigator-panel Specification

## Purpose
The Navigator thumbnail and proxy, its zoom controls, and the Navigator dock and toggle.

## Requirements

### Requirement: Navigator thumbnail and proxy
The system SHALL show a thumbnail of the active document and a rectangle marking
the portion currently visible in the canvas. The proxy SHALL reflect the canvas
zoom and pan and SHALL update when either changes.

#### Scenario: Proxy reflects the view
- **WHEN** the canvas is zoomed or panned
- **THEN** the Navigator's proxy rectangle changes to match the visible region

#### Scenario: No document
- **WHEN** no document is open
- **THEN** the Navigator shows an empty thumbnail and does not crash

### Requirement: Navigator dock and toggle
The system SHALL host the Navigator in a registered dock with a stable
`objectName` and SHALL expose a `Window > Panels > Navigator` toggle.

#### Scenario: Toggle the Navigator
- **WHEN** the user toggles Navigator from the Window menu
- **THEN** the panel is shown or hidden

### Requirement: Navigator thumbnail from the view pyramid

The Navigator thumbnail SHALL be drawn from the document's tile pyramid (`compositing/tile-pyramid`) — a
level, or a crop of a level, sized to the widget — rather than from a fresh
reduction of the full-resolution composite. It MUST NOT allocate a second
full-resolution copy of the document. The thumbnail SHALL refresh when the
document content changes.

#### Scenario: The thumbnail comes from a pyramid level

- **WHEN** the Navigator paints a thumbnail for a large document
- **THEN** it samples a tile-pyramid level sized to the widget and does not
  rescale the full-resolution composite

#### Scenario: No second full-resolution copy is held

- **WHEN** the Navigator is shown for a document already using a tile pyramid
- **THEN** no additional full-resolution document buffer is allocated for the
  thumbnail

#### Scenario: A content change refreshes the thumbnail

- **WHEN** the document composite changes
- **THEN** the Navigator thumbnail redraws from the updated composite tiles at that level

### Requirement: Navigator CS6 zoom row
The system SHALL provide, in CS6 order, a typed zoom box, a Zoom Out button, a zoom
slider spanning 0.01x to 32x, and a Zoom In button, all driving the canvas
magnification. The zoom box SHALL accept a typed percentage from 1% to 3200%,
clamping out-of-range input, and SHALL apply it about the viewport centre when the
edit is committed. It SHALL show the canvas magnification whenever the zoom
changes from any source. The Zoom Out and Zoom In buttons SHALL step the
magnification in the same way as `View > Zoom Out` and `View > Zoom In`, and each
SHALL be disabled at its bound. The zoom slider SHALL use a tracking slider, so
that pressing the groove and dragging changes the zoom continuously rather than
page-stepping or jumping to the clicked position and stopping there. Zoom changes
made from the panel SHALL NOT create History states. The panel SHALL NOT offer
Fit or 100% buttons.

#### Scenario: Slider sets zoom [nav_slider_zoom]
- **WHEN** the user moves the Navigator zoom slider
- **THEN** the canvas magnification follows

#### Scenario: Dragging the slider tracks continuously [lnav_slider_track]
- **WHEN** the user presses the Navigator zoom slider's groove and drags without
  releasing
- **THEN** the canvas magnification follows the pointer continuously for the
  whole drag

#### Scenario: Typed zoom applies and clamps [nav_typed_zoom]
- **WHEN** the user types a percentage into the Navigator zoom box and commits it,
  including a value above 3200% or below 1%
- **THEN** the canvas zooms to that percentage about the viewport centre, clamped
  to 1%–3200%

#### Scenario: Zoom box follows the canvas [nav_zoom_box_sync]
- **WHEN** the canvas zoom changes from outside the panel
- **THEN** the zoom box shows the new percentage, and the change produces no
  feedback zoom

#### Scenario: Zoom buttons step and stop at the bounds [nav_zoom_buttons]
- **WHEN** the user clicks Zoom In or Zoom Out repeatedly
- **THEN** each click steps the magnification as the View menu does, and the
  button disables once the zoom reaches 3200% or 1% respectively

#### Scenario: No Fit or 100% buttons [nav_no_fit_buttons]
- **WHEN** the Navigator panel is built
- **THEN** it contains no Fit or 100% button

### Requirement: Navigator proxy colour
The Navigator panel menu SHALL enable **Panel Options…**, which opens a dialog
with a Proxy View Area colour control. The control SHALL offer the CS6 guide colour
presets and a Custom… entry, plus a swatch that opens a colour picker. Accepting
the dialog SHALL recolour the proxy box and persist the colour in the UI session
store. Cancelling the dialog or the colour picker SHALL leave the colour unchanged.
The default proxy colour SHALL be Light Red.

#### Scenario: Default proxy colour [nav_proxy_default]
- **WHEN** the Navigator panel shows a document with no stored proxy colour
- **THEN** the proxy box is drawn in Light Red

#### Scenario: Preset colour recolours and persists [nav_proxy_preset]
- **WHEN** the user opens Panel Options from the Navigator panel menu, picks a
  preset colour, and accepts
- **THEN** the proxy box is drawn in that colour, and a newly built Navigator
  panel loads the same colour

#### Scenario: Custom colour [nav_proxy_custom]
- **WHEN** the user picks Custom… or clicks the swatch, chooses a colour in the
  picker, and accepts the dialog
- **THEN** the proxy box is drawn in the custom colour

#### Scenario: Cancel keeps the colour [nav_proxy_cancel]
- **WHEN** the user changes the colour in Panel Options and then cancels the
  dialog, or cancels the colour picker
- **THEN** the proxy colour is unchanged

### Requirement: Navigator proxy drag and click
A press inside the Navigator proxy box followed by a drag SHALL move the view by
the pointer's motion, keeping the grab offset, so that the proxy does not jump to
the cursor. A click on the thumbnail outside the proxy SHALL recentre the view on
the clicked point at the same magnification, and dragging on from that press SHALL
continue panning. Panning SHALL stay clamped to the canvas's pan range.

#### Scenario: Dragging the proxy keeps the grab offset [nav_proxy_drag]
- **WHEN** the user presses inside the proxy away from its centre and drags
- **THEN** the view pans by the drag distance mapped to document pixels, and the
  view centre does not jump to the press point

#### Scenario: Click outside recentres [nav_proxy_click]
- **WHEN** the user clicks the thumbnail outside the proxy
- **THEN** the view recentres on the clicked document point and the zoom is
  unchanged

### Requirement: Navigator Ctrl-drag zoom area
Ctrl-drag (Cmd-drag on macOS) in the Navigator thumbnail SHALL draw a zoom-area
rectangle. On release, the view SHALL zoom so that the rectangle fits the canvas
viewport and SHALL centre on it in a single gesture, clamped to the zoom range,
without creating a History state. A Ctrl-click whose area is too small to define
a rectangle SHALL recentre the view on the clicked point.

#### Scenario: Ctrl-drag sets size and position together [nav_ctrl_drag]
- **WHEN** the user Ctrl-drags a rectangle over part of the thumbnail and releases
- **THEN** the canvas zoom changes so that the rectangle fits the viewport, the
  view centre lies at the rectangle's centre, and the proxy matches the dragged
  area along its constraining axis

#### Scenario: Ctrl-click recentres [nav_ctrl_click]
- **WHEN** the user Ctrl-clicks the thumbnail without dragging
- **THEN** the view recentres on the clicked point and the zoom is unchanged
