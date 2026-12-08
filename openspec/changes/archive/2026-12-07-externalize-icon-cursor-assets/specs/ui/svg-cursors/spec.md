# Spec Delta

## MODIFIED Requirements

### Requirement: SVG cursor per tool

The app SHALL ship the complete numbered Sol cursor set under
`assets/cursors/glyphs/` in the repository and as loose SVG files in its
external app data. The library SHALL include glyphs without current bindings,
and any original supplemental SVG glyphs for app cursor states. Each glyph
SHALL use a 32×32 SVG viewBox and SHALL have recorded provenance and its
applicable artwork license. Mapped cursor pixmaps SHALL have a 32×32 logical
canvas. Rasterization SHALL map SVG units to logical cursor pixels and
preserve action hotspot coordinates.

The external `assets/cursors/map.json` SHALL catalog every library SVG by
filename with a description and search tags. Its `bindings` object SHALL map
each previously bundled cursor ID, including modifier and special-purpose
variants, to a glyph in that library. Multiple IDs can share a glyph. The
cursor lookup SHALL preserve logical IDs and resolve them through the app
data map.

#### Scenario: The whole cursor library is available [cursor_library_inventory]

- **WHEN** the installed cursor files and metadata are compared with the pre-migration library
- **THEN** all 272 glyphs are present, including all 240 original numbered filenames and the supplemental glyphs, and each has a description, search tags, provenance, and license

#### Scenario: The map covers the previous cursor set [cursor_binding_coverage]

- **WHEN** the app's external cursor map is compared with the frozen set of 104 cursor IDs shipped before this change
- **THEN** each of those IDs resolves to a valid SVG pixmap through its library binding

#### Scenario: A known cursor resolves [cursor_known_binding]

- **WHEN** the app requests a bundled cursor by its logical ID
- **THEN** the returned cursor renders the external glyph named by the binding

#### Scenario: The mapped cursor uses a 32-pixel canvas [cursor_canvas_size]

- **WHEN** a mapped cursor is rasterized at 1× and 2× DPR
- **THEN** the pixmap is 32×32 and 64×64 physical pixels respectively, and artwork dimensions and supplied action points scale only with DPR

#### Scenario: An unknown cursor is null [cursor_unavailable_binding]

- **WHEN** a caller requests an unmapped cursor or a binding refers to unavailable or invalid artwork
- **THEN** the lookup returns a default cursor with a null pixmap and the caller can apply its existing fallback

#### Scenario: Existing cursor states keep their selection behavior [cursor_state_compatibility]

- **WHEN** a tool changes cursor for a modifier, a hover zone, or an active gesture
- **THEN** it keeps selecting the existing logical cursor ID or native fallback for that state
