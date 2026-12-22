## ADDED Requirements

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
