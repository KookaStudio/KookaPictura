# Smart Filter mask creation

## Why

The first Smart Filter leaves the group without a mask when no selection is active. Issue #1000 adds the default white thumbnail and the command that restores a deleted mask.

## What Changes

- Create one enabled white mask when the first Smart Filter has no selection. Preserve the existing selection-mask behavior and keep an existing mask when adding filters.
- Show a thumbnail for the shared mask on the Layers panel's Smart Filters group. Offer Add Filter Mask on the group when the mask is absent, using the active selection when present and white coverage otherwise.
- Record mask addition in document history and persist the mask through the native writer.

## Capabilities

### New Capabilities

### Modified Capabilities

- `imaging/smart-filter-apply` covers mask initialization on the first filter.
- `ui/smart-filter-context-menus` covers the group thumbnail and the Add Filter Mask command.

## Impact

Smart Filter descriptor editing and coverage in `pictura-codec`, document operations in `pictura-render`, and the Layers group and Qt Test suites in `pictura-app`.
