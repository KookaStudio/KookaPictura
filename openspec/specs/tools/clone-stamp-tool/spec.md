# tools/clone-stamp-tool Specification

## Purpose
The Clone Stamp source-stroke engine: clone from a set source point along a
stroke.

## Requirements

### Requirement: Source stroke engine

`pictura_paint::Stroke::begin_source` SHALL start a Brush stroke whose colour
at each pixel is read from a document-space source image at the pixel's
document position plus the source offset; coverage, spacing, flow, opacity,
mode, and the transparency lock SHALL behave as for the Brush. A pixel whose
source falls outside the image SHALL be left unchanged. A layer without an
alpha channel SHALL be treated as opaque by every Brush stroke.

#### Scenario: A clone stroke copies at its offset

- **WHEN** a source stroke with offset (−16, 0) paints over the blue right half of a red / blue layer
- **THEN** the painted pixels are red and pixels outside the brush are unchanged

#### Scenario: An off-image source leaves the layer alone

- **WHEN** a source stroke's offset points past the image edge
- **THEN** the painted pixels keep their colour

#### Scenario: A locked Background takes paint

- **WHEN** a Brush stroke paints a transparency-locked layer without an alpha channel
- **THEN** the pixels take the paint, and a soft edge blends with the colour beneath

### Requirement: Clone sampling scope

`pictura_paint::stamp::sample_scope` SHALL return no document for Current
Layer (the layer itself is sampled), the document without the layers above the
active one for Current And Below, and the whole document for All Layers, with
adjustment layers removed when Ignore Adjustment Layers is on.

#### Scenario: Current And Below drops the layers above

- **WHEN** the bottom layer of a three-layer stack is sampled Current And Below
- **THEN** the scope holds one layer

#### Scenario: Ignore Adjustment Layers

- **WHEN** a stack with an adjustment layer is sampled All Layers with Ignore Adjustment Layers on
- **THEN** the adjustment layer is not in the scope

### Requirement: Clone Stamp tool

The Clone Stamp SHALL set its source point on Alt-click and paint the sampled
surface, snapshotted when each stroke begins, at the source offset, recording
exactly one "Clone Stamp" history state per stroke that changed pixels. With
Aligned on the offset SHALL persist across strokes; with it off every stroke
SHALL restart at the source point. A stroke without a source point, or at a
zero offset without a transform in the same document, SHALL be refused without a history state. The options bar SHALL
offer Size, Hardness, Mode, Opacity, Flow, Aligned (default on), Sample
(default Current Layer), and Ignore Adjustment Layers, shown only with All
Layers. A source from another open document SHALL be sampled at stroke start only when
the colour modes match, including at zero offset. A stale or mismatched donor SHALL
produce no preview, paint, history entry or new offset and SHALL report a refusal on press.
Playback of a recorded cross-document stroke SHALL refuse to substitute the target for the donor.

#### Scenario: A stroke before Alt-click is refused

- **WHEN** the `clone_stamp_tool` self-test strokes before setting a source
- **THEN** no history state is recorded

#### Scenario: A stroke copies the source

- **WHEN** a stroke 30 px right of an Alt-clicked red source paints white
- **THEN** one "Clone Stamp" state is recorded and the painted pixels are red

#### Scenario: Aligned keeps the offset

- **WHEN** a second stroke starts 10 px further right with Aligned on
- **THEN** it copies the pixels 30 px to its left, not the source point

#### Scenario: Another document supplies pixels [stamp_donor]

- **WHEN** a matching donor is sampled and painted at the same coordinates in the target
- **THEN** the preview and stroke use the donor and only the target gains one history entry

#### Scenario: Donor becomes unavailable [stamp_refused]

- **WHEN** the donor mode differs or its document closes
- **THEN** painting is refused without modifying pixels, history or alignment

#### Scenario: An external clone cannot replay locally [stamp_replay]

- **WHEN** a recorded cross-document stroke is played after the donor closes
- **THEN** playback fails without changing target pixels or history

### Requirement: Clone Stamp Airbrush

The Clone Stamp options bar SHALL carry an Airbrush toggle, off by default and persisted with
the tool's options. While a stroke is open with Airbrush on, the tool SHALL keep
laying dabs at the pointer at a bounded time-driven rate even when the pointer is
still, accumulating toward the Opacity cap. With Airbrush off, a still pointer SHALL
add no paint. Held dabs SHALL stop when the stroke ends, whether by release, tool
switch, or session cancel, and SHALL NOT add a second history state.

#### Scenario: Airbrush off adds nothing while held [clone_hold_airbrush_off]

- **WHEN** a Clone Stamp stroke with Airbrush off is held still at low Flow
- **THEN** the pixels under the pointer do not change

#### Scenario: Airbrush on builds while held [clone_hold_airbrush_on]

- **WHEN** a Clone Stamp stroke with Airbrush on is held still at low Flow
- **THEN** the pixels under the pointer move toward the source and release records one history state

#### Scenario: Toggle sets and persists the option [clone_hold_airbrush_toggle]

- **WHEN** the Clone Stamp Airbrush toggle is clicked
- **THEN** the tool's option is on and survives the options JSON round trip

#### Scenario: Held dabs stop when the stroke ends [stamp_hold_stops]

- **WHEN** a held Clone Stamp stroke with Airbrush on is released, or a tool switch or session cancel ends it
- **THEN** the pixels stop changing while the event loop keeps running

#### Scenario: A tool switch commits the stroke [stamp_switch_commits]

- **WHEN** the tool changes during a Clone Stamp stroke
- **THEN** the stroke commits as one history state, as with the Brush

### Requirement: Clone source lifetime and donor selection

Clone Stamp SHALL keep a local sample through snapshot restore and Revert while rejecting a replacement document. External sources SHALL require the original donor generation. All Layers SHALL sample and preview the visible stack without requiring a selected layer. Other scopes SHALL require a single donor layer and identify donor selection failures.

#### Scenario: Local source survives in-place restore [clone_restore]

- **WHEN** a sampled local document restores a named snapshot or reverts
- **THEN** its source still paints, but replacing the document invalidates it

#### Scenario: Composite donor has no single selection [clone_all]

- **WHEN** an external donor has zero or multiple layers selected
- **THEN** All Layers can paint and preview while layer-dependent sampling reports a donor selection refusal
