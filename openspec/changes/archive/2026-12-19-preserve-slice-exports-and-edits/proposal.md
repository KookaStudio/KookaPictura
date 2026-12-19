## Why

Selected slice exports can silently overwrite assets from a previous export. Editing several slices can also replace unrelated optimization options or apply palette edits to just one slice.

## What Changes

- Allocate slice names before filtering to the selection and confirm replacements before writing the export.
- Apply individual controls and palette operations to each selected optimization record while preserving unrelated settings.

## Capabilities

### Modified Capabilities

- `interop/save-for-web`: Define independent edits across the selection.
- `interop/web-slice-export`: Define stable slice names and replacement confirmation.

## Impact

Save for Web settings and export dialogs, HTML asset references, and their Qt integration coverage.
