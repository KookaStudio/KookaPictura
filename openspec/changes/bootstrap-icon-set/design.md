# Design

## Context

The current map, `assets/icons/*.svg`, and the Qt resource manifest agree on
255 SVG IDs. The manifest also registers the mascot PNG and a panel-close PNG.
The loader searches resources by ID, and the SVG engine replaces the rendered
color with one theme tint while preserving alpha. The provenance guard checks
the current artwork's Lucide conventions. The existing Qt suite renders a
subset of IDs and verifies a theme change through the cache generation counter.

The website distributes 27 standalone copies of desktop icons. Qt stylesheets
use three fixed-color dropdown chevrons because that path cannot apply the icon
engine's tint. The tracked comparison HTML embeds old Lucide examples.

## Goals / Non-Goals

**Goals**

- Make the upstream source, artwork decisions, and generated outputs reproducible.
- Check that the existing UI can render every replacement at its intended size.
- Keep the distributable review sheet usable offline and the private reference
  sheet local to the fixture directory.

**Scope boundary**

Use the existing rendering, resource, and packaging entry points. The artwork
migration covers the existing desktop icon IDs, the fixed-color chevrons, and
the corresponding website copies. Cursors have a separate change.

## Decisions

### Pin the source and record each glyph's derivation

Pin Bootstrap Icons v1.13.2 at commit
`afbfcbcb9bea79ea9923fa9ef82ea03d7ee6c01f`. Vendor the selected SVGs and the
upstream MIT text from that release. Record the pin and every SVG ID in
`assets/icons/bootstrap-map.json`. Use `bootstrap:<slug>` for stock geometry
(including `-fill` slugs), `customized-bootstrap:<slug>` for geometry derived
from an upstream asset and changed by the project, and `original` for
independently authored geometry. Record any additional source slugs when an
adaptation combines upstream glyphs. Record the creator, tool, license, and
source as applicable in the provenance register.

Choose by meaning and legibility. Start with stock candidates, review related
controls together, and draw a distinct custom glyph for each function that
lacks a faithful counterpart. Audit old custom entries for Lucide-derived
geometry before retaining any artwork as original. Use the CS6 files to
identify functions and compare readability. Draw project artwork independently.
Using selected SVGs lets the running app load icons without an icon font,
package dependency, or upstream network access. [Pinned release](https://github.com/twbs/icons/releases/tag/v1.13.2)

### Convert geometry at sync time

Use a standard-library sync script with a local pinned upstream input and a
read-only check mode that compares normalized stock output with the checked-in
files. Normalize the native 16-unit grid to `viewBox="0 0 24 24"` by a uniform
1.5 scale. Preserve fill rules, winding, and opacity. Put the stock fill on the
contained drawing where needed and omit root width and height. For original
strokes, a width of 1 in the 16-unit coordinate space is 1.5 units in the
24-unit output. Use round caps and joins. Apply the tint through alpha and keep
one optional accent through geometry or alpha. A runtime viewBox change would
couple this migration to renderer and widget sizing.

Use the provenance checker to compare the SVG file, map, and Qt resource sets,
and report drift, invalid SVG, or invalid provenance. The resource regeneration
should retain the manifest's paths, order, and other resource groups for this
fixed inventory. A zero-diff regeneration is valid. For the website, refresh
the existing filenames with their matching migrated desktop SVGs and distribute
the Bootstrap notice with those copies. Generate the three Qt stylesheet
chevrons from the migrated down-chevron geometry with their existing explicit
dark, light, and disabled colors and use their current URLs.

### Produce two comparison sheets

Replace the tracked `lucide-icon-comparison.html` with
`bootstrap-icon-comparison.html`. Preserve the exact pre-migration SVGs by
ID in `assets/icon-comparison/lucide.json` and retain their historical
`assets/icons/lucide-map.json` and license. Use a compact data-driven table of IDs and
provenance with previous Pictura, Bootstrap, and migrated Pictura previews at 16, 20, and 24 px,
filtering by ID or upstream slug and light/dark panel backgrounds. For a
customized asset, show the upstream base beside the result. For an original
with no upstream match, show its provenance and leave the upstream preview
empty. The sheet can read the checked-in SVGs directly and carry any distinct
upstream previews needed for offline use.

Use the same row structure for the local
`reference-fixtures/photoshop-icon-comparison.html`. Curate Pictura ID to
CS6 filename by function, prefer the `_DK` variant for the dark panel and the
regular variant for the light panel, display the CS6 PNG at its native size,
and show uncertain candidates inline with a confidence label. A single
template and a row manifest
avoid manually maintaining repeated HTML. Source images stay in the user's
study directory and the HTML references them by local URL. The fixture
directory is an ignored symlink into the main checkout, so the generator must
receive the actual worktree's asset path and the fixture destination explicitly.

### Verify the rendering rather than just resource existence

Enumerate the bundled SVGs in Qt Test and verify that each produces visible
pixels at 16 px. Exercise both filled and stroked samples for disabled tint and
2× device pixel ratio. Sample the same `QIcon` instance before and after a dark
to light family switch. Use the review sheets for semantic distinctions and
small-size readability. Make the #819 decision per glyph based on that review
and report any follow-up still needed.

## Risks / Trade-offs

- **Stock glyphs can read differently at 16 px.** Review line density, margins,
  and paired states on panel backgrounds at actual sizes. Customize or draw
  original artwork when a visual match changes the apparent function.
- **Legacy attribution follows the retained artwork.** Keep the Lucide notice
  for the preserved comparison data, migrate the website and fixed-color
  chevrons, and remove the old sync script so it cannot overwrite active icons.
- **The manifest overlaps with concurrent work.** Compare resource sets
  against the merge base and retain existing serialization wherever possible.
- **Some CS6 resources are unnamed or fail to decode.** Label uncertain
  matches, prefer verified named variants, and surface missing inputs in the
  local sheet.

## Migration Plan

Land the desktop, website, manifest, and attribution changes together. Review
the generated sheet, the separate local sheet, and Qt evidence before archiving.
Rollback is a revert of the artwork, resource, and attribution changes as one
unit.
