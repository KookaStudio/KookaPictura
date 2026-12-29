# tools/brush-size-hud Specification

## Purpose

Define the canvas brush-gesture routing, footprint preview, and size and hardness updates.

## Requirements

### Requirement: Adjust the brush on the document canvas

The canvas SHALL preview Alt + right drags without painting and apply the draft through active brush controls on right release.

#### Scenario: Preview and commit a round Brush [hud_round]
- **WHEN** a Brush user holds Alt and drags the right button right and down
- **THEN** a live footprint stays centered on the press and the controls receive the larger size and hardness only on release
- **AND** pixels and history stay unchanged

#### Scenario: Respect fixed tips and bounds [hud_fixed]
- **WHEN** a Pencil or fixed-hardness tip is dragged along both axes
- **THEN** only diameter changes within 1 to 5000 px

#### Scenario: Preserve other gestures [hud_routes]
- **WHEN** a user cancels the draft, Alt-samples or opens the normal right-click menu
- **THEN** the cancelled draft leaves settings intact and ordinary sampling and the Brush Preset picker remain available

#### Scenario: Preview a transformed tip [hud_transform]
- **WHEN** a user starts Alt + right drag on a rotated, zoomed canvas with pixel aspect correction and releases Alt before moving vertically
- **THEN** the footprint reflects the canvas transform and the drag adjusts only hardness within 0 to 100 percent until right release

#### Scenario: Keep the preview active after Alt release [hud_latch]
- **WHEN** a user releases Alt during a right drag and continues moving
- **THEN** the system pointer and eyedropper stay hidden and the draft remains active without changing settings until right release
- **AND** a compact dark tooltip beside the press stays within the canvas and displays draft Diameter in px, Hardness in percent (unchanged for fixed tips) and current Opacity in percent

#### Scenario: Lock the pointer during brush adjustment [hud_lock]
- **WHEN** a user makes a long Alt + right drag and releases the right button or cancels
- **THEN** the canvas SHALL accumulate relative movement and keep the system pointer at the press through completion where the platform permits pointer locking
- **AND** the normal brush outline resumes at the press and cancellation discards the draft
