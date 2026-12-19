## MODIFIED Requirements

### Requirement: Default Cast Shadow action plays out of the box

The compiled-in `Default Actions` set SHALL include a `Cast Shadow (type)`
action that replays without manual setup on the active document. It SHALL make
a full-document history snapshot, convert to RGB color mode, rasterize the
current type layer, duplicate the current layer as "Shadow", transform the
copy by flipping vertically and scaling its height to 55.1% anchored on the
bottom side with zero translation and the recorded 0%/0.3% distort, fill it
with gray at 100% opacity in Normal mode while preserving transparency, apply
Gaussian Blur with Photoshop's Radius 2.8 softness (the engine's σ 2.8, while
the step displays `Radius: 2.8`), set its blend mode to Multiply, and set its
opacity to 75%. All steps SHALL be app-native commands with dialog replay off;
the action SHALL finish without an error and leave the original layer rasterized
below the "Shadow" layer. The action SHALL be independently authored and SHALL
NOT claim Adobe `.atn` preset provenance.

#### Scenario: Cast Shadow replays on a type layer [ae_default_cast_shadow_play]

- **WHEN** Cast Shadow (type) is played on a document with a current type layer
- **THEN** the type layer is rasterized, a "Shadow" layer with Multiply at 75%
  sits above it containing the flipped, scaled, gray, softly blurred shadow
  below the text, and playback finishes without an error
