## Slider input

Opt in to groove seeking in the existing JumpSlider for both Layer Style slider factories. Use the active style's slider hit-test, groove and handle rectangles, and upside-down flag. Give the native QSlider path ownership of direct handle presses and give JumpSlider ownership of a groove seek until the matching release. Keep the existing JumpSlider mode for other callers. Preserve the integer or exponential mapping in the existing row bindings.

## Effect rows

Expand supported authored repeat families into the same positional keys the Layer Style dialog binds, with the singleton key at position zero and the existing numbered suffixes after it. Preserve the existing fallback for singleton or unsupported style data. Carry the keys in the existing layer snapshot and synthetic row paths. The existing eye and double-click routes pass the keyed instance through. Use the clicked row's DisplayRole for eye-toggle history labels rather than displaying the internal key. Use the same numbering convention in the dialog and panel, and retain each family's bare first key in StyleEffectsRole for the panel's family filter. Read ordering and enabled state from the descriptor rather than creating panel-owned state or changing file data.
