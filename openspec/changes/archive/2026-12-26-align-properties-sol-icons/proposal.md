## Why

Properties currently shows unrelated icons for document settings, mask creation and previous-state preview. Users cannot tell these operations apart at dock size.

## What Changes

Use the existing Sol artwork where it represents the command. Add original themed glyphs for missing controls and keep the panel actions, targets and keyboard behavior intact.

## Capabilities

### Modified Capabilities

- `ui/icon-assets` gains Properties-specific command and target requirements.

## Impact

Properties controls, icon map, desktop render variants, generated catalog and Qt tests. No new dependencies.
