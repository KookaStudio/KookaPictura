## ADDED Requirements

### Requirement: Gallery distinguishes ready display fallback from filtered previews

Filter Gallery SHALL keep its catalog thumbnails independent of main candidate admission. If the exact thumbnail seed is unavailable, the Gallery MAY filter a bounded sample of ready current display pixels to illustrate each effect. It SHALL retry seeding when an allowed source arrives. For a new Smart Filter request whose candidate cannot be rendered, the Gallery MAY show an already-rendered current image only with an explicit unavailable status. A baked fallback SHALL use ready, non-stale tiles without starting a tile build. A baked image containing a re-edited or pending effect SHALL NOT stand in for the required preview prefix. Closing or changing source SHALL discard the old thumbnail work.

#### Scenario: Oversized new Smart Filter keeps the Gallery informative [gallery-ready-fallback]

- **WHEN** a 1600×1200 Smart Object with Gaussian Blur opens Filter > Filter Gallery at a 21.9% fit and the current display is already ready
- **THEN** the Gallery shows the current image with a preview-unavailable label, renders filtered catalog thumbnails, and leaves the document and history unchanged

#### Scenario: Raster and admitted Smart Objects show actual previews [gallery-actual-previews]

- **WHEN** a raster layer or a supported warm Smart Object fits the Gallery limits
- **THEN** the Gallery displays the pending filter and renders its catalog thumbnails

#### Scenario: Cold preview and thumbnail readiness are independent [gallery-cold-thumbnails]

- **WHEN** the embedded source starts cold for a supported preview and the display or worker produces an allowed seed after the dialog opens
- **THEN** catalog thumbnails become available without waiting for canvas admission, and the canvas uses the latest eligible pending filter

#### Scenario: Baked complete chain cannot substitute for a re-edit [gallery-reedit-fallback]

- **WHEN** a Smart Filter re-edit or transient preview has no admissible candidate and the current display contains the full chain
- **THEN** the Gallery reports Preview unavailable and does not use a baked image that could contain the effect being edited

#### Scenario: Missing and stale display tiles never start fallback work [gallery-no-tile-build]

- **WHEN** the display cache lacks a current covering tile for the fallback, or a temporary edit owns the display
- **THEN** the fallback returns unavailable without building tiles or using temporary pixels

#### Scenario: A source replacement discards old thumbnail work [gallery-thumbnail-lifetime]

- **WHEN** the picture changes before or during thumbnail initialization
- **THEN** queued work uses the new source, and previously generated icons from the old picture are cleared
