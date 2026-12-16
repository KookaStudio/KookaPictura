# Design: smart-filter-blending-options

## Typed model and codec

`SmartFilter` carries `blend_mode: BlendMode` and `opacity: u8`, defaulting to
`Normal` and `100`. The codec reads `filterFXList[].blendOptions`: `Md  ` is a
`BlnM` enum (`Nrml`, `Mltp`, `Scrn`, …), accepted also in layer-key spelling
for older authored files, and `Opct` is a `#Prc` unit float. Missing or
malformed values fall back to Normal/100. Authoring writes the `BlnM`
vocabulary.

`set_smart_filter_blending` edits the preserved descriptor's entry in place:
it updates or creates `blendOptions`, sets only `Md  ` and `Opct` inside it,
and keeps every other key. The typed view is updated in step. Without a
preserved block only the typed view changes and the writer authors it on save.
An out-of-range index or `PassThrough` is refused without mutation. Attach and
replace keep an existing entry's blend options, matching the preserved
descriptor behaviour.

## Rendering

After a filter produces `filtered` from the chain input `input`, the chain
composites `filtered` over `input` with the filter's mode and opacity using the
same W3C blend and straight-alpha source-over formula as `pictura-filters`'
Fade. `Normal` at 100% is the exact filter output and opacity 0 is the exact
input, so existing chains stay byte-identical. The baked smart-source preview
uses the same helper. The layer-source chain hash includes the blend mode key
and opacity so a typed edit invalidates cached filtered sources.

## App bridge and dialog

`layers_smart_filters` exposes the stored mode (as a layer blend key), opacity,
mode availability, and preview/apply/cancel. Preview stores the pre-preview
layer in the existing `FilterPreview` baseline, edits the typed filter's blend
fields, and presents without history; a second preview restores the baseline
first. Cancel restores it. Apply restores the baseline, compares the committed
values, edits the descriptor through `set_smart_filter_blending`, and records
one `Smart Filter Blending Options` history state when changed.

`SmartFilterBlendingDialog` mirrors `FadeDialog`: a Mode combo listing all 27
layer modes with modes disallowed by the document disabled, an Opacity slider
and spin (0–100%), a Preview checkbox, and OK/Cancel. The Layers panel's
`Edit Smart Filter Blending Options…` item is enabled for an existing filter
row and opens it.
