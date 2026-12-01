# ui/active-layer-title Specification

## Purpose
Keep each document window's title synchronized with its active layer.

## Requirements

### Requirement: Active layer in window title

The application SHALL present the active document description using its name, zoom, active layer anchor, color mode and depth in document tabs and window titles. It SHALL preserve the dirty marker, proof setup, application identity, document ordinal, watermark and read-only state where applicable, without inserting an em-dash separator; document and layer names SHALL remain intact.

#### Scenario: Active layer changes
- **WHEN** a layer or group becomes the active layer
- **THEN** the document tab and window titles display its name with the document description

#### Scenario: Active layer is renamed
- **WHEN** the active layer is renamed
- **THEN** the document tab and window titles display its new name

#### Scenario: Active document changes
- **WHEN** the user switches documents
- **THEN** the main window title displays the newly active document and its active layer

#### Scenario: No active layer
- **WHEN** no document or no layer is active
- **THEN** the title omits the active-layer component while retaining the appropriate existing fallback

#### Scenario: Proof setup remains visible
- **WHEN** proof colors are enabled while an active layer is present
- **THEN** the main window title retains the proof setup and document description

#### Scenario: Multiple layers selected
- **WHEN** multiple layers are selected and a selection anchor exists
- **THEN** the document description displays the anchor layer's name

#### Scenario: Floating and tiled document windows
- **WHEN** a document window is floating or tiled, including when its document is inactive
- **THEN** its header displays that document's own description and dirty marker

#### Scenario: Undo and redo restore layer state
- **WHEN** undo or redo restores a layer name or active layer target
- **THEN** the affected document descriptions display the restored active layer name

#### Scenario: Document facts change
- **WHEN** zoom, mode, depth, document name or dirtiness changes
- **THEN** the affected tab and window titles update their document description and marker

#### Scenario: Multiple windows have different zooms
- **WHEN** two windows of one document have different zooms and the user activates each in turn
- **THEN** each window description shows its own zoom and the main title follows the active window

### Requirement: Document tab uses available space

The document tab bar SHALL keep the active tab at its full intrinsic width without eliding its label. It SHALL preserve full text, tooltip and accessibility data, prioritize active-tab space over inactive tabs, and use horizontal overflow navigation if the active tab is wider than the viewport. Inactive labels MAY be elided when their allocated space is insufficient; close controls and tab navigation SHALL remain available.

#### Scenario: Wide document tab
- **WHEN** a document tab has sufficient width for its full label
- **THEN** it paints the complete label without an ellipsis and retains its close button

#### Scenario: Narrow and crowded document tabs
- **WHEN** the available tab space is insufficient for full labels
- **THEN** inactive labels are elided as needed while dirty markers remain visible; the active label retains its intrinsic width, and close controls, full tooltips and tab navigation remain available

#### Scenario: Active tab changes in a crowded bar
- **WHEN** the user activates another tab in a crowded bar
- **THEN** the newly active tab keeps its intrinsic width and full painted label while inactive tabs yield space, and the active tab is scrolled into view as far as the viewport permits

#### Scenario: Active tab exceeds viewport
- **WHEN** a single active document title is wider than the tab bar viewport
- **THEN** its label is not elided and horizontal overflow navigation exposes the remaining content and close control

#### Scenario: Active title or viewport changes
- **WHEN** the active title changes or the viewport is resized without switching tabs
- **THEN** the active tab recomputes its intrinsic width and retains its full label, close control and overflow navigation

#### Scenario: Document tab hosting remains functional
- **WHEN** the user selects, reorders, closes, tears out or docks document tabs
- **THEN** the matching document pages and active targets remain synchronized and the existing drop zones and close controls work

#### Scenario: Reorder and dock in a scrolled tab strip
- **WHEN** a scrolled document strip is reordered or a floating document is docked or torn out
- **THEN** selecting each tab targets its matching page, and the drop geometry follows the visible strip

### Requirement: Native application and window metadata

The application SHALL expose the Pictura display identity and the applicable document description through native Qt application and top-level window metadata, leaving thumbnail composition and wrapping to the desktop environment.

#### Scenario: Main and native floating metadata
- **WHEN** a document is active in the main window or is hosted in a native floating window
- **THEN** Qt exposes the Pictura identity and that window's corresponding document description

#### Scenario: Native taskbar presentation
- **WHEN** a supported desktop shows a taskbar thumbnail for a document window
- **THEN** it receives the application identity and document title through native metadata
