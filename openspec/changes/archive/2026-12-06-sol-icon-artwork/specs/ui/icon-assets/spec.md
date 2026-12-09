## ADDED Requirements

### Requirement: Sol study artwork

Every existing desktop icon ID with a functionally equivalent Sol study
glyph SHALL use that artwork under its existing ID. An equivalent glyph
SHALL preserve the affordance and any existing shared geometry required by
the control. The provenance map SHALL record the study glyph for each
replacement. The distributed artwork SHALL follow the existing tintable
SVG contract and carry the project's MIT artwork notice.

The Discord and GitHub links SHALL use their recognizable brand marks.
The map SHALL record their Simple Icons source and CC0-1.0 license.

#### Scenario: Sol replacements are mapped [sol_icon_mapping]

- **WHEN** a desktop icon is replaced from the Sol study
- **THEN** its SVG and bundled resource keep the same ID, the source entry
  identifies the study glyph, and any corresponding website SVG matches

#### Scenario: Sol replacements retain icon meaning [sol_icon_meaning]

- **WHEN** a replacement is reviewed in the comparison at 16, 20, and 24 px
  on light and dark surfaces
- **THEN** it depicts the same function as the ID and remains distinct from
  neighboring controls with a different function

#### Scenario: External links retain their brand marks [sol_link_marks]

- **WHEN** the Discord and GitHub SVGs are compared with the archived marks
- **THEN** each uses its corresponding silhouette and records its source and license

### Requirement: Sol source catalog and app bindings

The repository SHALL keep the named non-cursor Sol artwork under
`assets/icon-library/glyphs/` with stable glyph IDs. Numbered cursor glyphs
and named cursor artwork SHALL be excluded. The app map
`assets/icons/app-map.json` SHALL record the catalog glyph used by each
mapped app icon. An app entry MAY point to another app entry's identical
normalized render asset for the same catalog glyph.

The Qt resource SHALL bundle only app-facing render assets. Shared render
assets SHALL retain the existing resource URL for each app icon ID through
aliases. The catalog comparison SHALL show every available glyph and its
app bindings, including glyphs without an app binding.

#### Scenario: Sol catalog represents named non-cursor artwork [sol_catalog_sources]

- **WHEN** the catalog inventory is inspected
- **THEN** it contains the named non-cursor artwork and excludes numbered and named cursors

#### Scenario: App mappings preserve existing resource URLs [sol_catalog_mapping]

- **WHEN** multiple app IDs use the same normalized render asset
- **THEN** each ID has its original resource URL and the map identifies their shared source glyph

#### Scenario: The catalog shows glyphs without app bindings [sol_catalog_comparison]

- **WHEN** the catalog is opened offline and filtered to available glyphs without app bindings
- **THEN** it shows their previews and their catalog IDs

### Requirement: Tool glyphs use their SVG canvas

Tool glyphs SHALL use a 24×20 SVG viewBox matching the toolbar icon box at
96 DPI. Artwork SHALL fit proportionally inside a centered 23×19 area.
Resizing SHALL preserve explicit stroke widths at the canvas scale and
retain each tool's resource URL. The Crop tool SHALL use its own fitted
render while the Image menu uses its existing crop artwork.

#### Scenario: Tool artwork is centered and inset [sol_tool_canvas_fit]

- **WHEN** Qt renders each bundled tool SVG
- **THEN** its painted bounds approach 23 units horizontally or 19 vertically,
  sit at the center of the canvas, and leave clear pixels at the edges

### Requirement: Related tool icons share the primary glyph size

Add and Delete Anchor Point SHALL use the Pen size, with a plus or minus mark
to the left and the pen nib shifted right. Pattern Stamp SHALL use the Clone
Stamp size. Each icon SHALL retain its own distinguishing detail.

#### Scenario: Tool variants retain the full primary drawing [sol_tool_variants]

- **WHEN** Qt renders a tool variant and its base drawing at toolbar size
- **THEN** the variant includes the base geometry and a visibly distinct detail. The
  anchor-point signs appear to the left of the pen nib

### Requirement: Selection and close icon accents

Path Selection SHALL use the Direct Selection cursor silhouette with a black
interior and a theme-colored outline. Document tab close SHALL use the red
P_TABCLOSE_R glyph. The shared P_TABCLOSE glyph SHALL use its unframed X.
Black and red artwork in these two SVGs SHALL retain those colors during
ordinary rendering while the outline follows the theme.

#### Scenario: Selection and tab close colors are visible [sol_fixed_icon_accents]

- **WHEN** Qt renders the selection icons and the tab close button in the
  light and dark themes
- **THEN** Path Selection has a black interior and a theme-colored outline,
  Direct Selection has its usual theme color, and the tab close icon is red

### Requirement: Tool and panel details are legible at their displayed sizes

The lower connectors of the Content-Aware Move arrows SHALL curve into
their arrowheads. The Layers brush lock SHALL use SLOTBRUSH. The panel menu SHALL
use a heavier middle line, and the Paragraph panel SHALL show a filled pilcrow
centered horizontally.

#### Scenario: Tool and panel glyph details stay legible [sol_polished_glyphs]

- **WHEN** the affected glyphs are inspected at toolbar and panel sizes
- **THEN** the arrow joins flow smoothly, the brush lock shows SLOTBRUSH, and
  the panel glyph weights and centering match
  their intended appearance

## MODIFIED Requirements

### Requirement: Icon set coverage

The system SHALL provide an icon for the application and preserve the SVG icon
for every implemented tool and every implemented command with a bundled icon.
Desktop icon files SHALL live under `assets/icons/` and SHALL be named by their existing
icon ID, including `tool.<tool>` for tools and `app` for the application.
Bundled SVGs SHALL use project artwork or an explicitly attributed upstream
asset recorded in the provenance map. When a Sol catalog glyph represents
the intended function, the app SHALL use that glyph or a recorded adaptation.

Non-tool SVGs SHALL use `viewBox="0 0 24 24"`. Tool SVGs SHALL use
`viewBox="0 0 24 20"`. Neither kind SHALL declare a root width or height.
Stroked drawings SHALL use round caps and joins and a nominal stroke of
1.5–2 units at the output scale. The root SHALL default to `fill="none"`.
Filled geometry SHALL use `currentColor` directly or through local gradients
with current-color alpha stops. Theme-tinted outlines SHALL use
`stroke="currentColor"`. The authored black selection fill and red tab close
mark are the fixed-paint exceptions. The artwork SHALL contain no text,
raster images, scripts, or external resources and SHALL read at 16 and 20 px
on panel backgrounds.

#### Scenario: Every implemented command has an icon
- **WHEN** the pre-migration icon IDs for implemented commands are enumerated
- **THEN** an SVG file exists for each ID

#### Scenario: Every tool has an icon
- **WHEN** the tool set is enumerated
- **THEN** an SVG file exists for each `tool.<tool>` ID

#### Scenario: Every icon uses the bundled SVG artwork contract
- **WHEN** the provenance guard inspects all bundled SVG files
- **THEN** tool SVGs use the 24×20 viewBox and other SVGs use 24×24. Each
  uses tintable vector geometry and follows the stroke convention

#### Scenario: A gap in upstream has a purpose-drawn glyph [bis_custom_gaps]
- **WHEN** a control lacks a faithful match in the existing catalog
- **THEN** its SVG depicts the intended function at 16 and 20 px, reads
  distinctly from adjacent glyphs with different functions, and records the
  corresponding original or adapted provenance

### Requirement: Icon provenance and licensing

The system SHALL record every desktop SVG ID and its derivation in
`assets/icons/app-map.json`. Project SVGs SHALL carry Kooka Pictura's
MIT artwork license in the source tree, distribution notices, and website
copies. The previous legacy icon database, its map, and its license
SHALL be preserved with their provenance for the comparison.

When artwork derives from upstream, its record SHALL include the upstream
slug, the pinned release SHALL be recorded, and its upstream MIT notice
SHALL accompany the artwork. Stock regeneration SHALL be deterministic.
The guard SHALL check coverage of app IDs, public Qt URLs, catalog glyphs,
and their render files, reject invalid artwork and provenance, and report
missing required attribution.

#### Scenario: License text is present [lia_license]
- **WHEN** the source tree and website bundle are checked
- **THEN** the project MIT artwork is attributed, the retained the previous outline set art is
  attributed, and upstream notices accompany any shipped upstream glyphs

#### Scenario: Every icon is mapped [lia_mapped]
- **WHEN** the guard compares the map, render SVG files, and Qt resources
- **THEN** each app ID has one provenance entry, one public resource URL, and a valid render source

#### Scenario: An unmapped icon fails the guard [lia_guard]
- **WHEN** an icon file, map entry, or SVG resource entry is missing or orphaned
- **THEN** the guard reports the affected ID and exits non-zero

#### Scenario: Pinned stock glyphs are reproducible [bis_sync_stock]
- **WHEN** stock glyphs are regenerated from the pinned upstream source
- **THEN** the normalized files match the checked-in stock files, and
  repeated regeneration yields identical bytes

#### Scenario: Website copies match desktop art [bis_site_copies]
- **WHEN** the website SVGs are compared with the corresponding desktop files
- **THEN** each copy matches and the paths used by the static site still resolve

### Requirement: Icon comparison sheets

The repository SHALL provide a tracked comparison HTML that lists each
bundled SVG ID and its provenance, displays the preserved pre-migration
Pictura glyph, the migrated glyph, and an upstream source reference only where applicable, at
16, 20, and 24 px, and supports reviewing light and dark panel backgrounds.
The sheet SHALL be usable offline.

The migration SHALL also produce a separate local HTML in the ignored
`reference-fixtures/` directory, comparing Pictura IDs with their relevant
Photoshop CS6 PNGs from the supplied local study directory. The sheet SHALL
link to local PNGs and render available theme variants at native scale,
including uncertain candidates with a visible confidence label. The sheet
SHALL mark unmatched IDs. Reference PNGs and their bytes SHALL stay
outside tracked files and distribution artifacts.

#### Scenario: The tracked sheet shows the migrated set [bis_review_sheet]
- **WHEN** the app icon comparison is opened offline and a glyph is selected
- **THEN** its previous and migrated Pictura previews, provenance, applicable upstream reference, and
  16, 20, and 24 px sizes are available on both background options

#### Scenario: The local sheet loads CS6 references [bis_cs6_sheet]
- **WHEN** the local comparison is opened with access to the supplied PNG directory
- **THEN** matching and uncertain local images appear at native size, theme
  variants are used where available, and uncertain or missing matches are marked

#### Scenario: Private reference material stays local [bis_cs6_local]
- **WHEN** the working tree and tracked comparison HTML are inspected
- **THEN** the CS6 comparison is only in the ignored fixture directory and the
  tracked artifacts contain no CS6 reference image data or local image URLs

### Requirement: Panel and path glyph set

The system SHALL provide standalone SVG assets for the Layers-panel glyphs
`layers.search`, `layers.kindShape`, `layers.kindSmartObject`, and
`layers.reset`, for the Paths-panel glyphs `path.thumbnail`, `path.fill`,
`path.stroke`, `path.loadSelection`, `path.makeWorkPath`, `path.newPath`, and
`path.delete`, and for the panel-group corner glyph `panel.menu`. Each asset
SHALL follow the tintable SVG contract, SHALL be registered in
`assets/pictura.qrc`, and SHALL resolve through `icon(id)`.

#### Scenario: The new Layers glyphs resolve [plg_layers_resolve]
- **WHEN** `icon(id)` is called for the four Layers glyphs
- **THEN** each call returns an icon that renders at 16 px

#### Scenario: The Paths glyphs resolve [plg_path_resolve]
- **WHEN** `icon(id)` is called for the seven Paths glyphs
- **THEN** each call returns an icon that renders at 16 px

#### Scenario: The corner menu glyph resolves [plg_panel_menu_resolve]
- **WHEN** `icon("panel.menu")` is requested at 16 px and the provenance guard runs
- **THEN** the icon renders and the asset is recorded in `assets/icons/app-map.json`

#### Scenario: An unknown id stays null [plg_unknown_null]
- **WHEN** `icon(id)` is called for an ID with no bundled asset
- **THEN** it returns a null icon without crashing
