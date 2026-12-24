# tools/custom-shape-libraries Specification

## Purpose
Manage reusable Custom Shape presets, define shapes from selected paths, and preserve supported path geometry and fill rules when saving and drawing shapes.

## Requirements

### Requirement: Shape library actions
The Custom Shape picker SHALL allow loading, replacing, saving, and resetting the shared Custom Shapes preset list. Imported Adobe CSH is best effort and saved sets use the native format.

#### Scenario: Load a library
- **WHEN** a valid set is loaded from the picker
- **THEN** its entries append to the current list and are available in the picker and Preset Manager

#### Scenario: Replace with a library
- **WHEN** a valid set replaces the current list
- **THEN** the picker and Preset Manager show the replacement entries

#### Scenario: Failed or cancelled import
- **WHEN** a library is invalid, cannot be read, or the operation is cancelled
- **THEN** the current list remains unchanged and failures are reported

#### Scenario: Failed persistence
- **WHEN** a list change cannot be persisted
- **THEN** the current list remains unchanged and the failure is reported

#### Scenario: Save and restore a set
- **WHEN** the current shape set is saved and subsequently loaded
- **THEN** its names and path geometry are restored

#### Scenario: Save under a suffixless name
- **WHEN** a suffixless save name resolves to an existing native set
- **THEN** the save dialog SHALL confirm overwriting that set before writing it

#### Scenario: Shape thumbnail color
- **WHEN** a shape is shown in the picker or Preset Manager
- **THEN** its silhouette is black regardless of the document fill color

#### Scenario: Reset the shape list
- **WHEN** Reset Shapes is confirmed
- **THEN** the default shape list is restored

### Requirement: Define a custom shape
The application SHALL allow a selected nonempty, finite path with representable nonzero bounds to be saved as a named document-independent custom shape, preserving its subpaths and Bézier geometry.

#### Scenario: Define a selected path
- **WHEN** a valid work path, saved path, or vector mask is named and accepted
- **THEN** a new shape appears in the shared list and draws the captured geometry

#### Scenario: Refuse an invalid path
- **WHEN** no usable path is selected, bounds are degenerate, nonfinite or unrepresentable, or the name dialog is cancelled
- **THEN** no shape is added and the command is disabled when no path is selected

#### Scenario: Preserve holes and curves
- **WHEN** a multi-subpath shape with curves is defined and drawn
- **THEN** its contours and handles are retained and its counter remains open under the stored fill rule or winding

### Requirement: Custom shape geometry
The Custom Shape tool SHALL support unconstrained, proportional, fixed-size, defined-proportions and defined-size geometry when the required preset dimensions are available.

#### Scenario: Proportional drawing
- **WHEN** proportional mode is selected with positive width and height values
- **THEN** a drag uses that aspect ratio

#### Scenario: Defined proportions and Shift
- **WHEN** a non-square preset is dragged in Defined Proportions mode or with Shift
- **THEN** the result uses its design aspect, falling back to path bounds when the aspect is absent

#### Scenario: Defined size drawing
- **WHEN** Defined Size is selected for a preset explicitly carrying known original document pixel dimensions
- **THEN** drawing uses those dimensions and honours From Center

#### Scenario: Missing design size
- **WHEN** the selected preset has no verified original pixel dimensions, including an imported CSH without verified unit provenance
- **THEN** Defined Size is unavailable until dimensions are supplied

### Requirement: Standard path resources
The application SHALL interpret standard PSD path resources as even-odd unless a valid path-specific native marker matches their resource identity and payload; it SHALL NOT infer their winding rule from EPS clipping-path or ambiguous document-level writer metadata, and SHALL preserve initial-fill records independently.

#### Scenario: Standard nested paths
- **WHEN** a standard path resource contains nested contours with the same winding
- **THEN** its interior uses even-odd filling after opening and reopening

#### Scenario: Clipping metadata is independent
- **WHEN** an EPS clipping-path resource names a path and includes its own fill-rule value
- **THEN** it does not change the path resource's fill rule

#### Scenario: Initial fill record survives
- **WHEN** a path resource with initial fill zero or one is opened, edited, saved, and reopened
- **THEN** its initial fill remains independent of the fill rule and its resulting coverage reflects that value

#### Scenario: Unsupported source operation
- **WHEN** the selected path or mask uses an initial fill or operation that cannot be reproduced safely
- **THEN** defining the custom shape is refused with an explanation and leaves the preset list unchanged

#### Scenario: Standard resource encoding
- **WHEN** a path resource is written
- **THEN** its subpath length records leave the reserved bytes zero and selector 6 has zero payload

#### Scenario: Path coordinates are bounded
- **WHEN** an anchor or handle is outside the standard 8.24 relative range
- **THEN** encoding refuses it instead of saturating, including at the positive bound

#### Scenario: Nonzero shape in Path mode
- **WHEN** a custom shape is drawn in Path mode
- **THEN** an empty target adopts its rule, a compatible target retains its rule, and an incompatible target is refused without mutation

#### Scenario: Nonzero compound shape survives native storage
- **WHEN** a NonZero shape with same-direction nested contours is captured, saved, and reloaded
- **THEN** The picker and Preset Manager thumbnails, Shape mode, and Pixels mode retain its filled center, a compatible Path target retains its rule, and the rule and design size remain available

#### Scenario: Curve quantization
- **WHEN** supported curved paths are captured and reloaded
- **THEN** each retained coordinate differs by at most the corresponding design extent divided by 2^25 plus 1e-6 pixels, and handles that would disappear are refused

#### Scenario: Shape appearance remains editable
- **WHEN** a custom shape is drawn with gradient fill and pattern stroke and its appearance is changed
- **THEN** the rendered fill and stroke update without changing its path geometry

#### Scenario: CS6 specimen comparison
- **WHEN** a reviewer imports a lawfully obtained CS6 shape library and draws a non-square curved shape
- **THEN** the reviewer can compare names, geometry, and draw proportions against CS6 without a claim of verified binary parity

#### Scenario: Path-specific native rule marker
- **WHEN** a newly authored NonZero Work or saved path is saved and reopened by the application
- **THEN** a versioned path-specific marker bound to the exact standard record bytes restores its rule while the standard records remain even-odd

#### Scenario: Stale path marker
- **WHEN** path records no longer match their Pictura marker or the marker is malformed, absent, or ambiguous
- **THEN** the application ignores the marker and applies the standard even-odd rule

#### Scenario: Mixed paths and marker lifecycle
- **WHEN** marked NonZero and unmarked standard EvenOdd paths share a document and paths are edited, renamed, copied, reordered, or deleted
- **THEN** each valid marker follows its resource identity and exact payload; stale or duplicate metadata never changes an unmarked path and unrelated resources survive

#### Scenario: Standard editor fallback
- **WHEN** an external editor ignores or removes the Pictura path marker
- **THEN** standard path records remain valid and use even-odd fill, which can differ from Pictura's NonZero rendering

### Requirement: Browse custom shapes in the options bar

The Custom Shape options bar SHALL expose an active shape thumbnail and a dropdown with collapsible groups of existing presets, a resizable picker, and a gear menu.

#### Scenario: Browse and resize the shape picker
- **WHEN** the picker is opened, a preset group is collapsed or expanded, and the resize grip is dragged
- **THEN** the picker SHALL show or hide that group's presets and change the visible browsing area without changing the active shape

#### Scenario: Change shape presentation
- **WHEN** Text Only, Small Thumbnail, Large Thumbnail, Small List, or Large List is selected
- **THEN** the picker SHALL use the specified names and icon treatment while keeping the active shape and its geometry

### Requirement: Manage custom shapes from the picker

The picker SHALL expose Rename Shape, Delete Shape, Append Default Shapes, Import Shapes, and Export Selected Shapes. It SHALL retain the existing replacement, reset, whole-set save, and Preset Manager operations.

#### Scenario: Rename or delete a selected shape
- **WHEN** the user renames or deletes the selected preset
- **THEN** the shared store SHALL reflect the edit, retaining the active shape and Defined Size after rename and choosing an available fallback after deletion

#### Scenario: Append, import, and export shapes
- **WHEN** the user appends default shapes, imports a supported set, or exports selected shapes
- **THEN** append and import SHALL preserve existing rows, and export SHALL contain only the selected rows in the native format

### Requirement: The resize grip resizes the picker window

The Custom Shape picker's popup SHALL resize with its browsing area. Its visible contents and resize grip SHALL stay inside the popup and screen boundary.

#### Scenario: The picker stays usable after resizing and reopening [csl_picker_window_resize]

- **WHEN** the user drags the grip to enlarge the popup, reopens it, and then drags the grip back inward
- **THEN** the popup SHALL retain the chosen size when reopened and resize down with its contents, keeping the grip reachable
