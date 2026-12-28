## MODIFIED Requirements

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
