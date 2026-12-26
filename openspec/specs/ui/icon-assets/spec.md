# icon-assets Specification

## Purpose
Sol artwork and attributed SVG icons cover the app, tools, and menus.
Qt resources expose the icons by ID, and the renderer applies theme tinting.

## Requirements

### Requirement: Icon set coverage

The system SHALL provide an icon for the application and preserve the SVG icon
for every implemented tool and every implemented command with a bundled icon.
Desktop SVG render files SHALL be selected by stable logical IDs recorded in
the icon map, including `tool.<tool>` for tools. The application icon SHALL
remain available as `app`. Bundled SVGs SHALL use project artwork or an
explicitly attributed upstream asset recorded in the provenance map. When a
Sol catalog glyph represents the intended function, the app SHALL use that
glyph or a recorded adaptation.

Non-tool SVG render variants SHALL use `viewBox="0 0 24 24"`. Tool SVG
render variants SHALL use `viewBox="0 0 24 20"`. Neither kind SHALL declare a
root width or height. Stroked drawings SHALL use round caps and joins and a
nominal stroke of 1.5–2 units at the output scale. The root SHALL default to
`fill="none"`. Filled geometry SHALL use `currentColor` directly or through
local gradients with current-color alpha stops. Theme-tinted outlines SHALL
use `stroke="currentColor"`. The authored black selection fill and red tab
close mark are the fixed-paint exceptions. The artwork SHALL contain no
text, raster images, scripts, or external resources and SHALL read at 16
and 20 px on panel backgrounds.

#### Scenario: Every implemented command has an icon

- **WHEN** the pre-migration icon IDs for implemented commands are enumerated
- **THEN** each ID maps to an available SVG file

#### Scenario: Every tool has an icon

- **WHEN** the tool set is enumerated
- **THEN** each `tool.<tool>` ID maps to an available SVG file

#### Scenario: Every icon uses the bundled SVG artwork contract

- **WHEN** the provenance guard inspects all app SVG render files
- **THEN** tool SVGs use the 24×20 viewBox and other SVGs use 24×24. Each uses the drawing and tint convention for that render variant

#### Scenario: A gap in the catalog has a purpose-drawn glyph [bis_custom_gaps]

- **WHEN** a control lacks a faithful match in the existing catalog
- **THEN** its SVG depicts the intended function at 16 and 20 px, reads distinctly from adjacent glyphs with different functions, and records the corresponding original or adapted provenance

### Requirement: Resource-bundled icon loading

The system SHALL ship desktop SVGs as external app data and resolve each
existing app SVG icon ID through its JSON binding. Both icon lookup
overloads SHALL use the same binding and the explicit-color overload SHALL
honor its color for SVGs. Application and panel PNG resource IDs SHALL
remain available.

#### Scenario: A known id resolves

- **WHEN** every bundled SVG ID is requested through `icon(id)` at 16 px
- **THEN** each call returns an icon with visible pixels

#### Scenario: An explicit colour is honoured

- **WHEN** `icon(id, color)` renders a bundled SVG
- **THEN** its visible pixels use the explicit color

#### Scenario: An unknown id is null

- **WHEN** `icon(id)` is called for an ID with no available asset
- **THEN** it returns a null icon without crashing

#### Scenario: Resource paths are stable [bis_resource_paths]

- **WHEN** the installed layout is compared with the pre-migration SVG ID inventory and PNG resources
- **THEN** each existing SVG ID resolves through the installed map and both PNG resource paths remain present once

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

The system SHALL provide standalone external SVG assets for the Layers-panel
glyphs `layers.search`, `layers.kindShape`, `layers.kindSmartObject`, and
`layers.reset`, for the Paths-panel glyphs `path.thumbnail`, `path.fill`,
`path.stroke`, `path.loadSelection`, `path.makeWorkPath`, `path.newPath`, and
`path.delete`, and for the panel-group corner glyph `panel.menu`. Each asset
SHALL follow the tintable SVG contract, have an explicit installed JSON
binding, and resolve through `icon(id)`.

#### Scenario: The new Layers glyphs resolve [plg_layers_resolve]

- **WHEN** `icon(id)` is called for the four Layers glyphs
- **THEN** each installed JSON binding returns an icon that renders at 16 px

#### Scenario: The Paths glyphs resolve [plg_path_resolve]

- **WHEN** `icon(id)` is called for the seven Paths glyphs
- **THEN** each installed JSON binding returns an icon that renders at 16 px

#### Scenario: The corner menu glyph resolves [plg_panel_menu_resolve]

- **WHEN** `icon("panel.menu")` is requested at 16 px and the provenance guard runs
- **THEN** the icon renders and the external asset is recorded in `assets/icons/app-map.json`

#### Scenario: An unknown id stays null [plg_unknown_null]

- **WHEN** `icon(id)` is called for an ID with no available asset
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

### Requirement: Panel item glyph ids

Panel content glyphs SHALL use `<panel>.<item>` icon IDs, where `<panel>` is
the owning panel and `<item>` is the represented item. These glyphs SHALL
resolve through `icon(id)`, follow the same tintable SVG contract, and
have explicit entries in the app icon bindings.

#### Scenario: Adjustments panel item glyphs resolve

- **WHEN** `icon(id)` is called for the Adjustments panel's Solid Color, Gradient, Pattern, Brightness/Contrast, Levels, Curves, Exposure, Vibrance, Hue/Saturation, Color Balance, Black & White, Photo Filter, Channel Mixer, Color Lookup, Invert, Posterize, Threshold, Gradient Map, Selective Color, and Light glyph IDs
- **THEN** each call returns an icon that renders at 16 px

#### Scenario: Panel item glyphs are mapped

- **WHEN** the provenance guard compares the `adjustments.*` controls and map entries
- **THEN** each ID maps to an available render file and has catalog provenance

### Requirement: Icon comparison sheets

The repository SHALL provide a tracked review HTML that lists each app SVG
ID and its provenance and displays the current render at 16, 20, and 24 px
on light and dark panel backgrounds. The sheet SHALL work offline using
current artwork. The tracked sheet and its generator SHALL be independent
of the retired packs and historical mappings.

The migration SHALL also produce a separate local HTML in the ignored
`reference-fixtures/` directory, comparing Pictura IDs with their relevant
Photoshop CS6 PNGs from the supplied local study directory. The sheet SHALL
link to local PNGs and render available theme variants at native scale,
including uncertain candidates with a visible confidence label. The sheet
SHALL mark unmatched IDs. Reference PNGs and their bytes SHALL stay
outside tracked files and distribution artifacts.

#### Scenario: The tracked sheet shows the migrated set [bis_review_sheet]

- **WHEN** the app icon review is opened offline and a glyph is selected
- **THEN** the current preview, provenance, sizes, and backgrounds are available using the shipped artwork

#### Scenario: The local sheet loads CS6 references [bis_cs6_sheet]

- **WHEN** the local comparison is opened with access to the supplied PNG directory
- **THEN** matching and uncertain local images appear at native size, theme variants are used where available, and uncertain or missing matches are marked

#### Scenario: Private reference material stays local [bis_cs6_local]

- **WHEN** the working tree and tracked comparison HTML are inspected
- **THEN** the CS6 comparison is only in the ignored fixture directory and the tracked artifacts contain no CS6 reference image data or local image URLs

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
- **THEN** it resolves through the same logical ID, the source entry identifies the study glyph, and any corresponding website SVG matches

#### Scenario: Sol replacements retain icon meaning [sol_icon_meaning]

- **WHEN** artwork is reviewed at 16, 20, and 24 px on light and dark surfaces
- **THEN** it depicts the same function as the ID and remains distinct from neighboring controls with a different function

#### Scenario: External links retain their brand marks [sol_link_marks]

- **WHEN** the Discord and GitHub SVGs and their source entries are reviewed
- **THEN** each uses its corresponding silhouette and records its source and license

### Requirement: Sol source catalog and app bindings

The repository SHALL keep the named non-cursor Sol artwork under
`assets/icon-library/glyphs/` with stable glyph IDs. The icon catalog SHALL
exclude numbered cursor glyphs and named cursor artwork. The desktop app
SHALL ship the complete icon catalog as external data, including unassigned
glyphs and supplemental icon artwork. The app map
`assets/icons/app-map.json` SHALL give each glyph a description, search tags,
and provenance. Each desktop SVG binding SHALL name its catalog glyph and
render asset. Multiple IDs can select the same render asset and retain
independent logical bindings. The catalog review SHALL show each glyph and
its app bindings, including glyphs without an app binding.

#### Scenario: Sol catalog represents named non-cursor artwork [sol_catalog_sources]

- **WHEN** the installed catalog inventory is compared with the repo and its manifest
- **THEN** all named non-cursor glyphs have metadata and files and the icon catalog excludes cursor artwork

#### Scenario: App mappings preserve existing resource URLs [sol_catalog_mapping]

- **WHEN** multiple app IDs use the same normalized render asset
- **THEN** each resolves through its existing logical ID and the map identifies their shared render asset and source glyph

#### Scenario: The catalog shows glyphs without app bindings [sol_catalog_comparison]

- **WHEN** the catalog is opened offline and filtered to available glyphs without app bindings
- **THEN** it shows their previews, catalog IDs, descriptions, and search tags

### Requirement: Tool glyphs use their SVG canvas

Tool glyphs SHALL use a 24×20 SVG viewBox matching the toolbar icon box at
96 DPI. Artwork SHALL fit proportionally inside a centered 23×19 area.
Resizing SHALL preserve explicit stroke widths at the canvas scale and
retain each tool's logical icon ID. The Crop tool SHALL use its own fitted
render while the Image menu uses its existing crop artwork.

#### Scenario: Tool artwork is centered and inset [sol_tool_canvas_fit]

- **WHEN** the app renders each bundled tool SVG
- **THEN** its painted bounds approach 23 units horizontally or 19 vertically, sit at the center of the canvas, and leave clear pixels at the edges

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

### Requirement: Desktop artwork provenance and licensing

The system SHALL record every desktop SVG ID and its derivation in
`assets/icons/app-map.json`. Project SVGs SHALL carry Kooka Pictura's MIT
artwork license in the source tree, distribution notices, and website
copies. The tracked tree and distribution SHALL exclude artifacts and
references for the retired icon packs identified in #1737, including derived
artwork, legacy maps and comparisons, stock generators and source pins, and
obsolete licenses and notices. Existing logical IDs SHALL resolve through
replacement artwork. The licenses of remaining artwork SHALL follow that
artwork.

Regeneration of derived project artwork SHALL be deterministic and use
retained catalog assets. The guard SHALL check app and catalog inventory
coverage, file and binding integrity, SVG validity, and applicable
attribution.

#### Scenario: License text is present [lia_license]

- **WHEN** the source tree, website bundle, and packages are checked
- **THEN** the project MIT artwork is attributed and upstream notices accompany any shipped upstream glyphs

#### Scenario: Every icon is mapped [lia_mapped]

- **WHEN** the guard compares the bindings, catalog, and SVG files
- **THEN** every app ID has an available render asset and every catalog glyph has an attributed source

#### Scenario: An unmapped icon fails the guard [lia_guard]

- **WHEN** an icon file, glyph record, or binding is missing or orphaned
- **THEN** the guard reports the affected item and exits non-zero

#### Scenario: Derived project artwork is reproducible [current_icon_generation]

- **WHEN** maintained render variants and website copies are regenerated from the retained catalog
- **THEN** repeated generation yields identical outputs from the declared project sources

#### Scenario: Website copies match desktop art [bis_site_copies]

- **WHEN** the website SVGs are compared with the corresponding desktop files
- **THEN** each synchronized copy matches and the paths used by the static site still resolve

#### Scenario: The retired icon packs are absent [retired_icon_packs_absent]

- **WHEN** the checked-out tree, generated review pages, packages, and notices are audited against the pre-removal inventory
- **THEN** all replacement IDs resolve, the retired packs' files and references are absent, and the remaining artwork has its applicable notices

### Requirement: Distinct gradient adjustment artwork

The Adjustments panel SHALL show Gradient Map as a wide, continuous horizontal
ramp and Gradient fill as a square ramp under their existing logical IDs.

#### Scenario: Gradient controls remain distinguishable [adjustment_gradient_ramps]
- **WHEN** the app renders `adjustments.gradient-map` and `adjustments.gradient` at 16 logical pixels at 1× and 2×
- **THEN** the map has a wider than tall frame with smoothly increasing tint opacity across its interior and the fill keeps its square silhouette

### Requirement: Properties icon semantics

The Properties panel SHALL use theme-rendered icons matching the active context and each command. Existing Sol symbols or adaptations SHALL be reused where applicable.

#### Scenario: Document and transform icons [documentIcons]
- **WHEN** Document or Pixel Layer properties appear
- **THEN** the header, orientation, view, guide and reflection controls identify their respective actions

#### Scenario: Mask state and action icons [maskIcons]
- **WHEN** raster and vector masks are added or selected
- **THEN** creation icons change to target icons and apply and rasterize use distinct action artwork

#### Scenario: Adjustment commands [adjustmentIcons]
- **WHEN** Curves is selected
- **THEN** the adjustment header, point editing and previous preview use distinct icons

#### Scenario: Theme rendering [renderIcons]
- **WHEN** the installed Properties artwork renders at panel sizes
- **THEN** the glyphs have visible, tintable and distinct marks
