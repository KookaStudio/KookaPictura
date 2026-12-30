## Why

Five CS6 preference settings have no behaviour to control yet (#2054). They touch code that already exists and need no new subsystem.

## What Changes

- **General:** add Beep When Done and Dynamic Color Sliders.
- **Interface:** add Enable Text Drop Shadows.
- **File Handling:** add File Extension, with Use Lower Case and Use Upper Case.
- **Guides, Grid & Slices:** add Show Slice Badges, which marks each slice as Image or No Image.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/preference-panes`: the five settings above and the behaviour each one controls.

## Impact

The preference schema gains five keys. The version stays 1, because a missing key reads as its default. The place options, pixel-grid snap, Image Previews and Auto-Update Open Documents follow in later changes under #2054. Presentation Mode settings are out: the spec does not define them, and the application has no presentation mode.
