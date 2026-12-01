# ui/active-layer-title Specification

## Purpose
TBD - created by archiving change active-layer-title. Update Purpose after archive.

## Requirements

### Requirement: Active layer in window title

The application SHALL display the active document's name and active layer's name in its window title while preserving the proof setup and application name where applicable.

#### Scenario: Active layer changes
- **WHEN** a layer or group becomes the active layer
- **THEN** the window title displays its name and the active document name

#### Scenario: Active layer is renamed
- **WHEN** the active layer is renamed
- **THEN** the window title displays its new name

#### Scenario: Active document changes
- **WHEN** the user switches documents
- **THEN** the window title displays the newly active document and its active layer

#### Scenario: No active layer
- **WHEN** no document or no layer is active
- **THEN** the window title omits the active-layer component

#### Scenario: Proof setup remains visible
- **WHEN** proof colors are enabled while an active layer is present
- **THEN** the window title displays the proof setup along with the document and layer names

#### Scenario: Multiple layers selected
- **WHEN** multiple layers are selected and a selection anchor exists
- **THEN** the window title displays the anchor layer's name

#### Scenario: Floating and tiled document windows
- **WHEN** a document window is floating or tiled, including when its document is inactive
- **THEN** its title displays that document's name and active layer name while tab labels retain their existing content

#### Scenario: Undo and redo restore layer state
- **WHEN** undo or redo restores a layer name or active layer target
- **THEN** the affected document window titles display the restored active layer name
