## MODIFIED Requirements

### Requirement: Clone source overlay controls

The panel SHALL offer Show Overlay, Auto Hide, Clipped, Opacity from 0 to 100%, Normal/Darken/Lighten/Difference mode, and Invert. Each slot SHALL retain its own overlay settings for the session, initially with Show Overlay, Clipped and Auto Hide enabled, Invert disabled, 100% opacity and Normal mode. Changes SHALL update the preview without changing document pixels or history.

#### Scenario: Overlay controls and slot settings

- **WHEN** the user changes each overlay control, switches slots and returns
- **THEN** the controls show the first slot's retained values and the document and history are unchanged

#### Scenario: Preview inside the brush by default [clone_default_hover]

- **WHEN** a user Alt-clicks with Clone Stamp or sampled Healing Brush and hovers over another part of the image
- **THEN** the sampled pixels SHALL appear inside the brush tip before painting, leaving the area outside it unchanged
- **AND** disabling Show Overlay SHALL stay effective on resampling in that slot

#### Scenario: Preview an open Healing Brush donor [clone_other_document]

- **WHEN** Healing Brush uses a sample from another compatible open document
- **THEN** the preview SHALL use that document and disappear when its source closes

#### Scenario: Crosshair while sampling [clone_alt_crosshair]

- **WHEN** Alt is held to sample with Clone Stamp or sampled Healing Brush
- **THEN** only the crosshair SHALL appear, with no brush outline or donor pixels
- **AND** releasing Alt SHALL restore the ordinary preview without pointer movement, while losing focus SHALL clear transient feedback

#### Scenario: Hide sampled preview during navigation [clone_pan_preview]

- **WHEN** a Clone Stamp or sampled Healing Brush preview is visible and the user holds Space or pans with the middle button
- **THEN** the preview SHALL disappear immediately and stay hidden during navigation, including pending source updates
- **AND** when navigation ends the preview SHALL follow the current pointer in the updated view, respecting Alt, canvas leave and focus loss
