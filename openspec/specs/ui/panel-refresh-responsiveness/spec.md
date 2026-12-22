# ui/panel-refresh-responsiveness Specification

## Purpose
Keep the debounced panel refresh cheap on large documents: it never scans the
installed fonts for a document without type, the command refresh never walks
the window's widget tree, and a refresh, dock retarget included, stays within
30 ms on a 16507×16196 document.

## Requirements

### Requirement: The panel refresh does not scan the installed fonts without type

The debounced panel refresh SHALL NOT scan the installed font families for
Missing Glyph Protection fallback faces while the active document holds no type
layer. The fallback faces MUST be registered before text is laid out, whether
by the refresh of a document that holds type or by a type operation.

#### Scenario: A document without type skips the scan [pr_no_type_no_scan]

- **WHEN** a document without type is created and edited, and the debounced
  refresh runs
- **THEN** the fallback faces are not registered

#### Scenario: A document with type registers the fallbacks [pr_type_doc_registers]

- **WHEN** the active document holds a type layer and the debounced refresh runs
- **THEN** the fallback faces are registered

#### Scenario: Laying out type registers the fallbacks [pr_layout_registers]

- **WHEN** text is laid out for a preview in a document without type, or a
  type layer is rasterized
- **THEN** the fallback faces are registered before the layout

#### Scenario: Type is found at any depth [pr_has_type_depth]

- **WHEN** a document is blank, holds a top-level type layer, holds an empty
  group, or holds a type layer inside a group
- **THEN** the type check reports no type, type, no type, and type

### Requirement: Command refresh does not walk the widget tree for Agent Control

The Agent Control command's enabled state SHALL be decided without searching
the window's whole object tree, and MUST still be enabled when the window has
an Agent Control.

#### Scenario: The Agent Control command stays enabled [pr_agent_provider]

- **WHEN** a window with an Agent Control refreshes its commands
- **THEN** Edit > Preferences > Agent Control is enabled and opens its page

### Requirement: The debounced refresh is bounded on a large document

The debounced panel refresh, including a dock retarget, SHALL complete within
30 ms after an edit on a 16507×16196 document on a typical desktop.

#### Scenario: Refresh after edits on a large document [pr_large_manual]

- **WHEN** a 16507×16196 document is opened and a brush stroke, a marquee, a
  new layer and a duplicate are applied, with PICTURA_PAINT_TIMING=1
- **THEN** every `cxx_refreshPanels (debounced timer)` line, the first one with
  its dock retarget included, reads 30 ms or less

### Requirement: The automatic histogram refresh does not build missing tiles on the GUI thread

An automatic cached histogram refresh SHALL use a cached level snapshot only
when the whole level's tiles are already cached. When tiles are missing it MUST
NOT build them on the GUI thread; the histogram worker SHALL fold them into a
local cache copy from the cached finer levels and read the reduced level. The
landed histogram MUST equal the cached-level read.

#### Scenario: Missing histogram level tiles are left to the worker [pr_hist_no_tile_build]

- **WHEN** an automatic cached histogram refresh starts on a document whose
  cached level has missing tiles
- **THEN** the GUI thread builds no tile, the worker folds the missing tiles
  into a local snapshot, and its result matches the cached level

### Requirement: A brush release on a large document returns to the event loop

After a Brush stroke release on a 16507×16196 document, the synchronous frame
refresh and the debounced panel refresh SHALL complete without a visible stall,
so the next stroke can start immediately.

#### Scenario: Brush release on a large document [pr_brush_release_manual]

- **WHEN** `profile-tools.py` runs a brush stroke on a 16507×16196 document with
  `PICTURA_PAINT_TIMING=1`, and on a real display the user paints and moves the
  pointer out after the release
- **THEN** the `filter.filter.gallery` refresh line and every
  `cxx_refreshPanels` line are within 30 ms, and the brush becomes available
  again without a 1–2 s stall

### Requirement: A large-document histogram refresh never composites the document

When a cached whole-level histogram snapshot is unavailable, the automatic
histogram refresh SHALL start a snapshot job only if some finer pyramid level is
fully current and cached so the job can fold the missing tiles without
compositing the document. If no such finer level exists, the refresh MUST NOT
start a job that falls back to compositing the document, and MUST leave the
previously landed histogram in place. Small documents and explicit uncached
refreshes retain their existing behavior.

#### Scenario: Missing tiles without a cached finer level skip the snapshot job [pr_hist_no_source_build]

- **WHEN** an automatic cached histogram refresh runs on a large document whose
  cached level has missing tiles and no finer level is fully cached
- **THEN** no snapshot job is started, no document-level composite runs for the
  histogram, and the histogram panel keeps its previous data
