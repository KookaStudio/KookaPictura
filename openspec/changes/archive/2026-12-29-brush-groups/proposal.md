# Proposal: brush-groups

## Why

The Brush Preset picker lists brushes in sections, but the sections are fixed: a
family for each built-in brush and the file name for each imported one. New Brush
Group… is in the menu and disabled.

## What Changes

- New Brush Group… puts the selected brushes in a new group.
- A group can be renamed and moved, including the built-in families.
- Brushes can be moved to another group from a context menu or by dragging.
- The grid allows several brushes to be selected with Ctrl or Shift.
- A menu or dialog the picker opens no longer closes it.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/brush-preset-picker`: group editing, and New Brush Group… is enabled.

## Impact

The picker, the preset store, and the preset bridge. Groups use the opaque data
native sets already keep, so the file format does not change. Photoshop CS6 has no
brush groups; the behavior follows later versions.
