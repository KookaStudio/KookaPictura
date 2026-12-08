# ui/visual-asset-cache Specification

## Purpose
Loads shipped icon and cursor artwork from app data and reuses rendered
variants across launches, while picking up edits to individual assets.

## Requirements

### Requirement: External desktop artwork

Build-tree, installed, and portable desktop launches SHALL resolve their icon
and cursor manifests and SVG files from the app data shipped with that
executable, independently of the current working directory. The app SHALL
load the manifests at startup and use the contents of the corresponding loose
SVG files for that launch.

#### Scenario: Asset lookup follows the executable [visual_assets_launch_roots]

- **WHEN** a build-tree executable or packaged app starts from a directory outside its app data
- **THEN** its SVG icons, stylesheet artwork, and cursors resolve from its own app data root

#### Scenario: File replacement is picked up on restart [visual_assets_replace_file]

- **WHEN** an external SVG is replaced and the same executable starts again
- **THEN** the existing logical ID renders the replacement from disk

### Requirement: Persistent artwork cache

The desktop app SHALL cache rendered icon and cursor variants in a writable
per-user cache across launches. A cold launch SHALL prepare the variants
requested by the startup UI. Additional variants SHALL be prepared on demand.
Cache reuse SHALL depend on SVG content and the effective parameters that
change pixels or cursor placement, including the rendering version. Changes
to one glyph or binding SHALL leave unrelated cached variants reusable.
Implicit and explicit tints that produce different fixed-paint behavior
SHALL remain distinct. Concurrent or interrupted writes SHALL expose only
complete cache entries. The app SHALL be able to render from the SVG when
caching is unavailable.

#### Scenario: A warm launch reuses startup artwork [visual_assets_cold_and_warm]

- **WHEN** a cold launch renders startup artwork and a second process makes the same requests
- **THEN** the second process reuses the saved variants without rasterizing them again

#### Scenario: A single SVG edit invalidates its variants [visual_assets_changed_glyph_only]

- **WHEN** one SVG changes at the same path between launches
- **THEN** requests render its new pixels and continue to reuse unchanged glyphs

#### Scenario: A binding edit refreshes only the affected result [visual_assets_changed_binding_only]

- **WHEN** one ID is remapped, or a cursor binding's offset changes, between launches
- **THEN** the binding uses the new artwork or offset and unrelated bindings can reuse their cached variants

#### Scenario: Render settings produce distinct cache results [visual_assets_variant_cache_key]

- **WHEN** the same source is requested with different sizes, display scales, theme colors, icon modes, cursor angles, or hotspots, or with an implicit and explicit tint of the same color
- **THEN** each result uses the requested settings and preserves or recolors fixed paint as appropriate, matching its uncached output

#### Scenario: The cache is disposable [visual_assets_cache_recovery]

- **WHEN** a cache entry is unreadable, incomplete, obsolete, or the cache directory is unavailable
- **THEN** a valid source still renders and the app can reuse any other valid cached variants

#### Scenario: Same-key writes publish complete results [visual_assets_atomic_publication]

- **WHEN** two processes overlap writes to the same cache entry and one is interrupted before publication
- **THEN** a reader can use a complete matching entry or render from SVG, and a later launch reuses the complete result after a successful publication
