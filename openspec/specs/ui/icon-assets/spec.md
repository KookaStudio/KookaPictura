# icon-assets Specification

## Purpose
A Bootstrap-based, render-time-tinted SVG icon set covering the app, tools,
and menus, bundled through Qt resources and resolved by ID.

## Requirements

### Requirement: Icon set coverage

The system SHALL provide an icon for the application and preserve the SVG icon
for every implemented tool and every implemented command with a bundled icon.
Desktop icon files SHALL live under `assets/icons/` and SHALL be named by their existing
icon ID, including `tool.<tool>` for tools and `app` for the application.
Every bundled SVG SHALL use faithful stock Bootstrap artwork from a pinned
release, a Bootstrap adaptation, or original artwork in the Bootstrap style.
Where stock artwork cannot communicate the intended function, the system SHALL
provide an adaptation or an original glyph specific to that function.

The SVGs SHALL use a native 16-unit design grid scaled to
`viewBox="0 0 24 24"`, with no root width or height. Stroked drawings SHALL
use round caps and joins and a nominal stroke of 1.5–2 units at the output
scale. The root SHALL default to `fill="none"`. Filled geometry SHALL use
`currentColor` directly or through local gradients with current-color alpha
stops, and outlines SHALL use `stroke="currentColor"`. An icon
SHALL carry at most one accent expressed through geometry or alpha. The art
SHALL contain no baked foreground color, text, raster images, scripts, or
external resources. Shapes SHALL read at 16 and 20 px on panel backgrounds.

#### Scenario: Every implemented command has an icon
- **WHEN** the pre-migration icon IDs for implemented commands are enumerated
- **THEN** an SVG file exists for each ID

#### Scenario: Every tool has an icon
- **WHEN** the tool set is enumerated
- **THEN** an SVG file exists for each `tool.<tool>` ID

#### Scenario: Every icon uses the bundled SVG artwork contract
- **WHEN** the provenance guard inspects all bundled SVG files
- **THEN** each uses the dimensionless 24-unit viewBox and allowed tintable
  vector geometry, including the stroke convention where applicable

#### Scenario: A gap in Bootstrap has a purpose-drawn glyph [bis_custom_gaps]
- **WHEN** a control lacks a faithful stock Bootstrap match
- **THEN** its SVG depicts the intended function at 16 and 20 px, reads
  distinctly from adjacent glyphs with different functions, and records the
  corresponding original or adapted provenance

### Requirement: Resource-bundled icon loading

The system SHALL bundle the icons through Qt resources. `QIcon icon(const
QString& id)` SHALL resolve the ID and `QIcon icon(const QString& id, const
QColor& color)` SHALL honor an explicit color for SVGs. An artwork-only
migration SHALL preserve the bundled icon ID set and resource URLs, including
the application and panel PNGs.

#### Scenario: A known id resolves
- **WHEN** every bundled SVG ID is requested through `icon(id)` at 16 px
- **THEN** each call returns an icon with visible pixels

#### Scenario: An explicit colour is honoured
- **WHEN** `icon(id, color)` renders a bundled SVG
- **THEN** its visible pixels use the explicit color

#### Scenario: An unknown id is null
- **WHEN** `icon(id)` is called for an ID with no asset
- **THEN** it returns a null `QIcon` without crashing

#### Scenario: Resource paths are stable [bis_resource_paths]
- **WHEN** the regenerated resource manifest is compared with the
  pre-migration manifest
- **THEN** all existing icon resource paths, including both PNG paths, remain
  present once, and other resource groups are unchanged

### Requirement: Application icon
The system SHALL set the application/window icon from the `app` asset at
startup.

#### Scenario: Window icon is set
- **WHEN** the application starts
- **THEN** the main window's icon is the application icon

### Requirement: Tool and menu icons are displayed
The system SHALL display the tool icon on each Tools-panel action and the command
icon on each implemented menu action.

#### Scenario: Tools panel shows icons
- **WHEN** the Tools panel is shown
- **THEN** every tool button carries its tool icon

#### Scenario: Menu actions show icons
- **WHEN** a menu containing an implemented command is opened
- **THEN** that action carries its command icon

### Requirement: Icons are scalable

The system SHALL load the SVG icons from vector artwork so that filled and
stroked glyphs render crisply at the requested size and device pixel ratio.

#### Scenario: HiDPI request
- **WHEN** filled and stroked SVG icons are requested at 2× device pixel ratio
- **THEN** each returns a visible pixmap with twice the requested logical
  dimensions and reports a device pixel ratio of 2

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
- **THEN** the icon renders and the asset is recorded in `assets/icons/bootstrap-map.json`

#### Scenario: An unknown id stays null [plg_unknown_null]
- **WHEN** `icon(id)` is called for an ID with no bundled asset
- **THEN** it returns a null icon without crashing

### Requirement: Icons follow the active theme

The system SHALL render each SVG icon using the active theme's dedicated
icon tint token. The dark family's icons SHALL use a white base at 80%
opacity, the light family's icons SHALL use a dark base, and disabled icons
SHALL use the palette's disabled color. An explicit `icon(id, color)` SHALL
override the theme tint. Pixmaps SHALL reflect the active theme even when
callers hold an existing icon across a theme change.

#### Scenario: Theme foreground is applied [lia_foreground]
- **WHEN** an icon is rendered with the default call on the dark family
- **THEN** its fully covered source pixels use the white tint at 80% opacity

#### Scenario: Disabled mode differs [lia_disabled]
- **WHEN** a filled or stroked icon is rendered in disabled and normal modes
- **THEN** the disabled rendering uses the palette's disabled color and differs
  from the normal rendering

#### Scenario: The light family uses a dark tint [lia_light_family]
- **WHEN** an icon is rendered while the light family is applied
- **THEN** its visible pixels use the light family's dark icon token

#### Scenario: Brightness change updates icons [lia_theme_change]
- **WHEN** the brightness level changes and an existing icon is rendered again
- **THEN** the render uses the current palette generation and the current
  icon token, which may be the same color across brightness levels

#### Scenario: A held icon follows a theme-family switch [bis_theme_family]
- **WHEN** the same icon is rendered in the dark family and then in the light family
- **THEN** the second pixmap uses the light-family tint

### Requirement: Icon provenance and licensing

The system SHALL record the pinned Bootstrap Icons release and every desktop
SVG ID in `assets/icons/bootstrap-map.json`. The available provenance forms
SHALL be `bootstrap:<slug>`, `customized-bootstrap:<slug>`, and `original`.
The system SHALL include the upstream MIT text in
`LICENSES/Bootstrap-Icons-MIT.txt`. `NOTICE.md` and the generated
`THIRD-PARTY-LICENSES` SHALL attribute Bootstrap. `assets/PROVENANCE.md`
and `docs/dev/icon-provenance.md` SHALL record the origins of the shipped art.
The website's desktop copies SHALL match the corresponding migrated SVGs and
SHALL be distributed with Bootstrap attribution. The original source and
geometry provenance SHALL be reflected in the map.

A guard SHALL check one-to-one coverage between the desktop SVG files, the
map, and the SVG resource paths, reject invalid provenance and invalid
artwork, and report missing required attribution. The pinned upstream SVGs
SHALL reproduce the checked-in stock derivatives deterministically. The
previous icon database, its Lucide map, and its license SHALL be preserved
with their provenance for the comparison. The desktop and website SHALL
load the migrated artwork.

#### Scenario: License text is present [lia_license]
- **WHEN** the source tree and website bundle are checked
- **THEN** the Bootstrap MIT text and notices are present for their
  distributed assets and the retained Lucide art is still attributed

#### Scenario: Every icon is mapped [lia_mapped]
- **WHEN** the guard compares the map, the desktop SVG files, and the Qt resources
- **THEN** every SVG ID has exactly one entry in each and a valid provenance form

#### Scenario: An unmapped icon fails the guard [lia_guard]
- **WHEN** an icon file, map entry, or SVG resource entry is missing or orphaned
- **THEN** the guard reports the affected ID and exits non-zero

#### Scenario: Pinned stock glyphs are reproducible [bis_sync_stock]
- **WHEN** stock glyphs are regenerated from the pinned Bootstrap source
- **THEN** the normalized files match the checked-in stock files, and
  repeated regeneration yields identical bytes

#### Scenario: Website copies match desktop art [bis_site_copies]
- **WHEN** the website SVGs are compared with the corresponding desktop files
- **THEN** each copy matches and the paths used by the static site still resolve

### Requirement: Panel item glyph ids

Panel content glyphs SHALL use `<panel>.<item>` icon IDs, where `<panel>` is
the owning panel and `<item>` is the represented item. These glyphs SHALL
resolve through `icon(id)`, follow the same tintable SVG contract, and be
registered in the Bootstrap map and `assets/pictura.qrc`.

#### Scenario: Adjustments panel item glyphs resolve
- **WHEN** `icon(id)` is called for the Adjustments panel's Solid Color,
  Gradient, Pattern, Brightness/Contrast, Levels, Curves, Exposure, Vibrance,
  Hue/Saturation, Color Balance, Black & White, Photo Filter, Channel Mixer,
  Color Lookup, Invert, Posterize, Threshold, Gradient Map, Selective Color,
  and Light glyph IDs
- **THEN** each call returns an icon that renders at 16 px

#### Scenario: Panel item glyphs are mapped
- **WHEN** the provenance guard compares the `adjustments.*` files and map entries
- **THEN** every file has an entry and every entry has a file

### Requirement: Icon comparison sheets

The repository SHALL provide a tracked comparison HTML that lists each
bundled SVG ID and its provenance, displays the preserved pre-migration
Pictura glyph, the migrated glyph, and any applicable Bootstrap reference at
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
- **WHEN** the Bootstrap comparison is opened offline and a glyph is selected
- **THEN** its previous and migrated Pictura previews, provenance, applicable Bootstrap reference, and
  16, 20, and 24 px sizes are available on both background options

#### Scenario: The local sheet loads CS6 references [bis_cs6_sheet]
- **WHEN** the local comparison is opened with access to the supplied PNG directory
- **THEN** matching and uncertain local images appear at native size, theme
  variants are used where available, and uncertain or missing matches are marked

#### Scenario: Private reference material stays local [bis_cs6_local]
- **WHEN** the working tree and tracked comparison HTML are inspected
- **THEN** the CS6 comparison is only in the ignored fixture directory and the
  tracked artifacts contain no CS6 reference image data or local image URLs
