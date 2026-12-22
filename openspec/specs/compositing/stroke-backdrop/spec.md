# compositing/stroke-backdrop Specification

## Purpose
Keeps the composite of the layers below a painted root layer in document
blocks while a stroke is live, so brush-frame refreshes and display tile
rebuilds composite only the painted layer and the layers above it (#1944).

## Requirements

### Requirement: A live stroke reuses the composite below the painted layer

While a layer stroke on an unclipped root layer of an 8-bit RGB document is
live, and through its commit refresh, a CPU region refresh and a display tile
job's level-0 reads SHALL take the composite of the layers below the painted
layer from blocks cached across refreshes and SHALL composite only the painted
layer and the layers above it. The pixels MUST be byte-identical to the plain
region composite, and the GUI thread MUST NOT wait for the tile worker to
release the blocks.

#### Scenario: Backdrop plus suffix equals the region composite [sb_exact]

- **WHEN** a document whose lower layer carries several layer effects is
  composited through an armed backdrop over regions that cross block borders
- **THEN** every region is byte-identical to the plain region composite

#### Scenario: Later frames reuse the blocks [sb_reuse]

- **WHEN** the painted layer changes and an overlapping region is refreshed
  again
- **THEN** no backdrop block is rebuilt and the region still matches the plain
  composite

#### Scenario: A stroke refresh is served from the backdrop [sb_app_refresh]

- **WHEN** a live layer stroke on the top layer of a styled document refreshes
  a display region, or a tile job rebuilds the tiles it made stale
- **THEN** the backdrop serves it and the presented tiles match a whole rebuild

### Requirement: The backdrop invalidates and refuses safely

The backdrop SHALL discard every block when anything below the painted layer
changes, and SHALL decline (leaving the plain composite to run) when it is not
armed, the painted layer is the bottom layer, clipped, nested, or the document
is not 8-bit RGB, the region is the whole document, or the blocks the region
needs exceed the backdrop budget or leave the document.

#### Scenario: A change below invalidates [sb_invalidate]

- **WHEN** a layer below the painted layer changes between two refreshes
- **THEN** the blocks are rebuilt and the region matches the plain composite

#### Scenario: Unsupported requests decline [sb_decline]

- **WHEN** the backdrop is asked to resume at the bottom layer or a clipped
  layer, for the whole document or a rectangle leaving it, or given a budget
  smaller than the region's blocks, or the view's backdrop is disarmed
- **THEN** it returns no frame
