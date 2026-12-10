# svg-cursors Specification

## Purpose
An original SVG cursor per implemented tool, resolved by id with catalogue hotspots applied to the active tool.

## Requirements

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

### Requirement: Cursor hotspots

The rendered artwork's action point SHALL align with the existing hotspot.
For a tool, the frozen catalogue remains the source of the action hotspot. A
specialized cursor SHALL use the hotspot supplied by its caller. Slice and
Slice Select SHALL align to their blade tips, and Sponge SHALL align to its
pointer tip. Gradient SHALL align to its crosshair dot, and Color Sampler
SHALL align to its target ring center. Every hotspot SHALL lie inside `[0, 32) × [0, 32)` in logical cursor coordinates.

A binding MAY specify an `offset` of two finite numbers `[dx, dy]` in logical
pixels. The offset SHALL default to `[0, 0]`. Positive X SHALL translate the
artwork right and positive Y SHALL translate it down before cursor rotation.
Translations SHALL scale with DPR. The logical action hotspot SHALL stay fixed
when the artwork offset changes.

#### Scenario: Hotspot matches the artwork [cursor_runtime_hotspot]

- **WHEN** a tool cursor is created
- **THEN** its hotspot is the catalogue's action point and the displayed art places its action point there

#### Scenario: A valid cursor uses the default action point [cursor_default_hotspot]

- **WHEN** a cursor with a valid glyph is requested without a catalogue or explicit hotspot
- **THEN** the logical hotspot is `(12,12)`

#### Scenario: The offset is optional [cursor_default_offset]

- **WHEN** a cursor binding omits its artwork offset
- **THEN** it renders with the same placement as an explicit zero offset

#### Scenario: A shared glyph can be aligned independently [cursor_binding_offset]

- **WHEN** two bindings select the same glyph with different offsets
- **THEN** the artwork moves by each binding's offset at 1× and twice that many physical pixels at 2×, while both retain their supplied logical hotspot

#### Scenario: Offset artwork follows cursor rotation [cursor_offset_rotation]

- **WHEN** a rotated cursor has an artwork offset
- **THEN** the translated artwork rotates around the supplied hotspot and the action hotspot stays fixed

### Requirement: Active tool applies its cursor
The system SHALL set the canvas cursor to the active tool's SVG cursor whenever
the active tool changes or a canvas is bound to the controller. The SVG cursor is
the fallback pointer appearance; a tool MAY additionally draw an in-canvas overlay
(such as the brush-size circle) on top of it, and the presence of an overlay SHALL
NOT change the tool's resolved cursor or hotspot.

#### Scenario: Switching tools changes the cursor
- **WHEN** the active tool changes
- **THEN** the canvas cursor becomes that tool's SVG cursor
#### Scenario: An overlay does not replace the cursor [lsc_overlay_keeps_cursor]

- **WHEN** a tool draws an in-canvas overlay such as the brush-size circle
- **THEN** the tool's SVG cursor remains the pointer appearance and the overlay
  is drawn in addition

### Requirement: Base tool-arrow fill

Cursor artwork SHALL use the Sol cursor style with black, white, and neutral
gray where the glyph needs it. Artwork SHALL remain legible on light and dark
surfaces. A cursor that uses the workspace arrow SHALL retain its black
interior and thin white outline. Cursor states with inverse arrow artwork MAY
use a white interior with a dark outline and a white outer border. Related
compound cursors that share a pointer SHALL keep its shape and size
consistent. The matching tailless arrows SHALL scale by 4/3 about their
action tips for the 32×32 canvas. The standalone F1004 pointer SHALL
match the visible height of the tailed Path Selection pointer while
retaining its own proportions and action tip. Companion symbols SHALL remain
distinguishable. The artwork SHALL keep a margin for the outline. Artwork used for a rotating
gesture SHALL keep its outline inside the canvas as it turns about the
hotspot.

#### Scenario: Normalized artwork fits its canvas [cursor_normalized_artwork]

- **WHEN** a representative cursor is rendered at its normalized size, including a rotate cursor at its supported orientations
- **THEN** the visible artwork fits inside the canvas with its outline intact and retains the size of its cursor family

#### Scenario: A tool cursor's arrow is black [svg_cursor_arrow_black]

- **WHEN** a cursor uses the shared workspace arrow
- **THEN** it renders the enlarged shared silhouette from the same tip with a black body and thin white outline, and any companion symbol remains distinguishable

### Requirement: Cursor artwork review

The cursor migration SHALL provide a repository command that generates an
offline comparison of the previous and mapped cursor artwork for every
previously bundled ID. It SHALL show each
cursor at 1× and 2× DPR on light and dark backgrounds and mark the action
hotspot.

#### Scenario: A reviewer can compare the migrated cursor set [cursor_visual_review]

- **WHEN** a reviewer opens the cursor comparison
- **THEN** every existing cursor ID has both appearances, a marked click point, and previews at both DPRs on both backgrounds

### Requirement: Application-selected cursor shapes

Visible cursor shapes that the app selects explicitly SHALL use the bundled
cursor library, including workspace, navigation, resize, splitter, precision,
unavailable, and progress states. If the matching glyph is unavailable, the
app SHALL use the originally requested native cursor. The hidden-cursor state
SHALL remain hidden, and widgets that inherit platform cursors SHALL keep
their inheritance behavior. Under the macOS (cocoa) platform, the arrow, open
hand, closed hand, pointing hand, crosshair, I-beam, horizontal, vertical, and
diagonal resize, splitter, and forbidden shapes SHALL use the system's own
cursors instead; tool cursors and the move, wait, and busy shapes SHALL keep
the library artwork there.

#### Scenario: Explicit standard shapes use mapped artwork [cursor_standard_shapes]

- **WHEN** an app interaction chooses an explicitly mapped standard cursor shape
- **THEN** it displays the corresponding bundled glyph at its action hotspot, and the hidden and unmapped shapes retain their native behavior

#### Scenario: macOS shows system cursors for system shapes [cursor_macos_system_shapes]

- **WHEN** an app interaction under the cocoa platform chooses one of the listed system shapes
- **THEN** it displays the system cursor, while the move, wait, and busy shapes, and the same shapes on any other platform, display the library artwork

### Requirement: Cursor hotspots in platform units

A rendered cursor SHALL hand its hotspot to the platform in the platform's
units: points on macOS, where the cursor image is sized in points from its
device pixel ratio, and pixmap pixels elsewhere. On every platform the hotspot
SHALL fall on the artwork's action point in the pixmap.

#### Scenario: A 2× cursor's hotspot on macOS and elsewhere [cursor_hotspot_platform_units]

- **WHEN** a cursor with logical hotspot (9,2) is rendered at device pixel ratio 2
- **THEN** its hotspot is (9,2) on macOS and (18,4) elsewhere, and both map to pixmap pixel (18,4)

### Requirement: macOS cursors render at 1×

Under macOS, a library cursor the app shows SHALL be rendered at device pixel
ratio 1, whatever the screen's ratio, so AppKit displays it at its 32-point
size and in full. On every other platform the app SHALL render it at the
application's device pixel ratio.

#### Scenario: A macOS cursor is a 1× pixmap [cursor_macos_one_x]

- **WHEN** the app requests a library cursor on a screen of device pixel ratio 2
- **THEN** on macOS its pixmap is 32×32 pixels at pixel ratio 1, and on other platforms it is rendered at pixel ratio 2
