# Proposal

## Why

The local Sol icon study now has hand-drawn replacements for much of the
desktop artwork. Apply that set by icon ID so the review sheets reflect the
same artwork the app uses.

## What Changes

- Replace bundled SVGs with their corresponding Sol glyphs when the mapping
  preserves the control's function and relationships with neighboring icons.
- Preserve icon IDs, Qt resource URLs, sizes, and theme tinting.
- Record the Sol glyph used for each replacement, synchronize its website
  copy when present, and refresh the comparisons.

## Capabilities

### Modified Capabilities

- `ui/icon-assets` records the study artwork used by the desktop and site.

## Impact

Desktop artwork, synchronized site copies, source metadata, attribution,
and icon comparison sheets.

The final artwork pass also gives the Light tile a separate lightbulb, carries
the Sol Up and Down artwork into the shared input arrows, and replaces the
Layers Kind bar's Background filter with Shape.

Keep the named non-cursor Sol artwork in a source catalog separate from the
app's icon bindings. Multiple app IDs can point to the same glyph. The
catalog is available for future controls and comparison.
