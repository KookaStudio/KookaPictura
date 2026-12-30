## Why

Five CS6 preference settings still have no behaviour to control (#2054). They need a file watcher, a thumbnail writer, new placement choices and pixel snapping.

## What Changes

- **General:** add Auto-Update Open Documents, Resize Image During Place, Place Or Drag Raster Images As Smart Objects, and Snap Vector Tools And Transforms To Pixel Grid.
- **File Handling:** add Image Previews, with Never Save, Always Save and Ask When Saving.
- **BREAKING (default behaviour):** pen points, shapes, path drags and transforms land on whole pixels unless the new snap setting is turned off.
- Arrow keys nudge the selected path components or points of the Path Selection and Direct Selection tools.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/preference-panes`: requirements for the five settings and the behaviour each one controls.

## Impact

The preference schema gains five keys. The version stays 1, because a missing key reads as its default. A saved PSD or PSB can now carry image resource 1036. A thumbnail read from a file is refreshed or removed when the document is saved, where before the old one was kept. No new dependency.
