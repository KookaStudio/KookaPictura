# Spec Delta: ui/svg-cursors

## MODIFIED Requirements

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

## ADDED Requirements

### Requirement: Cursor hotspots in platform units

A rendered cursor SHALL hand its hotspot to the platform in the platform's
units: points on macOS, where the cursor image is sized in points from its
device pixel ratio, and pixmap pixels elsewhere. On every platform the hotspot
SHALL fall on the artwork's action point in the pixmap.

#### Scenario: A 2× cursor's hotspot on macOS and elsewhere [cursor_hotspot_platform_units]

- **WHEN** a cursor with logical hotspot (9,2) is rendered at device pixel ratio 2
- **THEN** its hotspot is (9,2) on macOS and (18,4) elsewhere, and both map to pixmap pixel (18,4)
