# Proposal: brush-picker-sections

## Why

The Brush Preset picker lists every brush in one unbroken grid. After importing a
few Photoshop brush files it holds over a hundred thumbnails, and the search
field that would help is hidden behind the cog menu.

## What Changes

- The search field shows by default and also matches section names.
- Brushes are listed under headers that a click collapses. Built-in brushes fall
  into General, Dry Media, Wet Media, and Special Effects. Each imported `.abr`
  file gets a section with its file name. Other brushes are under My Brushes.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/brush-preset-picker`: sections and the default search field.

## Impact

The picker, the preset store, and the preset bridge. The section name is stored
in the opaque data that native sets already keep, so the format does not change.
Photoshop CS6 has no brush sections; the family names follow later versions.
