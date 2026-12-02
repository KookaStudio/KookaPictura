# Design

## Context

The catalogue entries are unimplemented. `pictura-script/src/action.rs` has action steps and document facts, `player.rs` evaluates steps at playback, and `atn.rs` handles action files. `menu_image_mode.cpp` and the image-mode bridge implement ordinary conversions. Generic `convert_image_mode` covers only some modes; others have dedicated conversion paths. Existing crop/rotation code is available but the scan detector is not specified by an Adobe algorithm.

## Goals / Non-Goals

**Goals:** Integrate the guarded step with existing action playback and persistence; produce individual straightened photos from well-separated scans.

**Non-Goals:** Exact Adobe detector parity, or implementing other #619 commands.

## Decisions

- Keep the guarded conversion as a distinct action step and store its source modes and target in a versioned private ATN event using the existing JSON descriptor convention. Unknown events continue to round-trip opaquely; this is Kooka persistence, not a Photoshop ATN compatibility claim. Refresh active document facts before each playback instruction.
- Dispatch supported target modes to the existing Image Mode command executors: bitmap and indexed use their dedicated default parameter paths, grayscale, RGB, CMYK, Lab and multichannel use their registered executors. Same-mode is a no-op. An unavailable conversion, missing document or unsupported target (including Duotone) stops with a clear error without mutating the document; do not silently substitute a mode. Existing executor failure remains failure. The dialog offers only supported targets and all documented source modes. Recording outside a recording session is refused without modifying an action.
- Refuse sources with more than one layer, or a layer that is not plain pixels with no masks, effects, advanced blending or extra blocks, before rendering. This explicitly bounds the composite path; users can flatten a copy of a complex stack first. Detect from the rendered composite. Estimate a uniform border background from the median border colour; threshold per-pixel maximum channel distance at 30 (inclusive), label 8-connected foreground components, and reject components under 64 pixels or touching the canvas edge. A photo must have a connected threshold foreground outline enclosing its interior; interiors may be textured or background-coloured. The detector refuses more than 256 candidate components before its quadratic containment pass. Components wholly contained in a larger photo rectangle are treated as its interior detail; touching photographs or photos whose threshold outline is broken are outside this approximation. Estimate each candidate rectangle by searching its convex-hull edge angles for the minimum area enclosing rectangle; rotate and crop into an untitled RGB document using existing interpolation. Break equal-area rectangle ties by the smallest normalized angle; order outputs by rectangle centre y then x, then angle. These choices are approximations, not Adobe parity; Fixtures use tilted photographs with connected contrasting outlines, asymmetric textured interiors and at least 8 pixels background gap. Check angle within 2 degrees, dimensions within 3 pixels and interior marker placement and colours after straightening.
- Alt/Option requires a selection intersecting exactly one candidate; no selection, zero or multiple candidates reports failure. Detection and all resulting documents are staged before opening any output; failure leaves the source and open-document list unchanged. Outputs are flattened composite documents; the source layers, metadata, history and selection stay unchanged. Document naming and output metadata are Kooka behavior, not a Photoshop claim.

## Risks / Trade-offs

- [Unknown ATN representation] → Private versioned event retains settings in Kooka; do not claim Adobe interoperability.
- [Detector assumptions] → Uniform-background separated scans are the supported approximation. Refuse inconclusive candidates instead of publishing partial outputs.
- [Shared command catalogue] → Coordinate actual overlapping edits with #597; its Colored Pencil UI and filter work are outside this change.
