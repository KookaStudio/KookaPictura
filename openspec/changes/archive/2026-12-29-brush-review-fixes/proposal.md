# Proposal: brush-review-fixes

## Why

Review of the bristle, import, and group work found presets and previews that do
not follow the new bristle tips, and group edits that disturb the group order.

## What Changes

- New Brush Preset saves a bristle tip as a bristle preset, not as a picture.
- Tip previews show a bristle tip's whole tracks.
- The Dual Brush list no longer offers bristle presets, as its spec requires.
- Moving a group's first brush keeps the group order.
- A file named like the recent section is imported as an ordinary group.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/brush-preset-picker`: bristle presets, previews, and group names.

## Impact

The New Brush writer, the preset values, the tip preview, and the group edits.
