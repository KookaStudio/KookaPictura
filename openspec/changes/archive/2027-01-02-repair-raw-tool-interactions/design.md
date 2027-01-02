# Design

## Context

The preview already uses separate detail caches and a shared pan and zoom. Tool releases append to lists in PicturaRawDialog. Options only update the cursor radius. AcrToolState and RawTools both parse PkOp records, and RawTools sorts records while writing. The Rust gradient currently gives the release end maximum weight. Existing saved edits depend on that interpretation.

## Goals / Non-Goals

Keep settings replay deterministic, keep the same image coordinates across zoom and comparison, and allow correction after the first gesture. Preserve keyboard access, existing raw-open and filter capabilities and existing saved pixels. Adobe’s proprietary processing is approximated. Broader file handling and panel algorithms belong to their respective source owners.

## Decisions

- Extract dialog tool bindings into a separate translation unit. Keep active pin, hover, sample positions and overlay visibility transient. Sync contextual options under blocked signals when selecting or reloading a pin. Use the existing refresh throttle on drag and commit the final gesture on release.
- Keep normalized identity and geometry tied to the image where the gesture began. Use the same view transform for hit tests, overlays, detail crops and samples. In a split view both versions use the full target with complementary clips. Paired views retain their separate targets. Reset stale detail, selection and comparison on source change.
- Apply signed corrections with the calculated value in the middle of each bound. Sample the source hue before grayscale conversion. Use edited parametric boundaries and the active HSL channel. Preserve the existing fallback outside those panels.
- Preserve the original PkOp grammar for legacy records. Carry new mask information in self-contained records with an explicit ordering mechanism so sorting cannot detach strokes. Keep legacy graduated endpoints unchanged on load. Encode new gestures with the full-effect end where the pointer started. Use defaults for absent extension fields. Test C++ and Rust against common input.
- Keep overlays separate from exported pixels. Apply ordered add and erase strokes to one mask per pin. Refine coverage by color or luminance where selected. Require a valid aligned depth plane before enabling depth selection. Never infer depth from luminance.
- Let focused text editors take shortcut overrides. Space-drag pans and tapping Space retains keyboard gestures. With Scrubby Zoom off, drag a rectangle to zoom. The crop menu supports reopening the whole frame to adjust the existing box. Brush A, Brush B and Erase retain separate values and tablet strokes scale their flow by mean pressure. Keep P for preview and support Q alongside the existing Y cycle where available. Keep Space and Return accessible. Reference behaviors come from the [classic comparison UI](https://www.photoshopessentials.com/photo-editing/new-before-and-after-previews-in-camera-raw/), [Adobe radial controls](https://helpx.adobe.com/camera-raw/desktop/edit-and-enhance-images/masking-and-local-adjustments/radial-filters-camera-raw.html) and the [classic keyboard table](https://www.photoshopforphotographers.com/3101-1901/Help_guide/PDFs/Shortcuts.pdf#page=31).

## Risks / Trade-offs

Pin ordering, hidden state inherited across tools and changing geometry between previews can misdirect edits. Exercise mixed tools and settings reload as well as individual actions. Large strokes must retain their endpoints without unbounded per-pixel work. Keep the 512-pixel initial preview and visible pyramid crops. Move geometry coverage to a Raw fixture and assert filter restrictions separately. Label local effects as approximations.

## Depth data

For explicit JPEG opens, read bounded Google GDepth XMP and validate a grayscale PNG or JPEG with matching proportions. Normalize linear or inverse range to near-to-far percentages, orient with the source and transform with the RGB geometry. Keep samples in memory on the source, outside presets. Other depth containers remain unsupported. See [Google depth encoding](https://developers.google.com/depthmap-metadata/encoding) and [XMP layout](https://developers.google.com/depthmap-metadata/examples).
