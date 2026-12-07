# Proposal

## Why

The desktop's icon set is based on the previous outline set's 24-unit artwork, while many controls render at 16 or 20 px. the stock icon library brings a native 16-unit grid, a coordinated set of filled and outline glyphs, and MIT attribution. Kooka Pictura still needs original artwork for tools and controls the upstream set does not represent. [Issue #1735](https://github.com/KookaStudio/KookaPictura/issues/1735)

## What Changes

- Migrate all 255 bundled SVG icon IDs to a pinned upstream source or independently authored artwork in the upstream style. Customize stock art where needed to communicate the control's purpose at small sizes.
- Preserve icon IDs, Qt resource URLs, the application and panel PNGs, tinting, widget layout, and control behavior.
- Regenerate the icon resource entries, replace legacy provenance and sync tooling, and update the asset register and third-party notices.
- Refresh the website's desktop icon copies and migrate the Qt stylesheet's three fixed-color dropdown chevrons.
- Preserve the previous legacy SVGs, provenance map, and license for the tracked comparison. Show the previous, applicable upstream source, and migrated glyphs at 16, 20, and 24 px. Create a second, ignored comparison under `reference-fixtures/` that points to the user's local Photoshop CS6 PNGs.

## Capabilities

### New Capabilities

### Modified Capabilities

- `ui/icon-assets` adopts the upstream artwork, SVG contract, provenance, resource validation, and review sheets.
- `ui/design-system` uses the migrated chevron geometry for input arrows.
- `ui/character-styles-panel` records its glyph in the new provenance map.
- `ui/panel-column` uses the migrated menu and flyout-close glyphs.
- `tools/tool-framework` updates the Move and Crop options bar icon requirements.
- `tools/tool-hint-bar` uses the migrated direction glyphs.
- `imaging/filter-gallery` uses the migrated pane-toggle glyphs.
- `imaging/light-adjustment` records the Light tile's shared sun glyph in the new provenance map.

## Impact

The change affects desktop and website artwork, the checked-in Qt resource manifest, icon tooling, attribution, and the OpenSpec requirements that name the previous outline set. upstream is used as a pinned source of SVGs with its MIT notice. The app retains the existing runtime dependencies and icon API. Cursors are tracked separately.
