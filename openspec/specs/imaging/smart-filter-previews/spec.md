# imaging/smart-filter-previews Specification

## Purpose
Define how Filter Gallery and Shear preview a pending effect on an existing Smart Filter chain within the preview memory and sampling budget.

## Requirements

### Requirement: Smart Filter chain previews

For a supported Smart Filter chain that can be rendered within the preview memory budget, the Filter Gallery canvas and the Shear below-input pane SHALL preview the pending effect on the active Smart Object after its existing enabled chain, respecting the filter mask and layer compositing. A cold filtered-chain entry MAY be staged when the decoded source is ready and the preview meets admission limits. For a cold embedded PSD or PSB with usable stored merged pixels and no active stack mode, the preview SHALL prepare the original source on a worker when both decode and staging fit their bounds. A refused, failed or over-budget request SHALL NOT trigger unbounded allocation or build display tiles; it MAY use an already-rendered display crop or an eligible bounded Gallery approximation. When neither is available, it SHALL clear and indicate that the preview is unavailable. Requests SHALL discard superseded and cancelled source preparations and rerender using the latest controls. Retained sources SHALL remain charged to the process memory governor until discarded. The admitted scope excludes visible layer effects, live type and other nonfaithful layer routes. An enabled unknown record SHALL retain an already-rendered baked fallback without claiming that the pending effect was rendered, or indicate that the preview is unavailable if no such crop exists; disabled unknown records SHALL NOT block a supported chain, and re-editing SHALL consider only the retained prefix. Re-editing SHALL preview the replacement after the filters below it and omit filters above it. For a warm supported unmasked chain, Shear MAY use a reduced whole-layer approximation within the sampling and allocation admission limits; cropped previews with insufficient filter context MAY differ from the full-resolution composite. Previewing and cancellation SHALL leave the document and history unchanged.

#### Scenario: Gallery previews a new stack over a chain

- **WHEN** a Smart Object with a supported, eligible Smart Filter chain is previewed in the Filter Gallery at scale 1 over the whole document within the staging memory budget
- **THEN** the preview matches the composite with the gallery stack appended as a Smart Filter and the document remains unchanged

#### Scenario: Shear previews over a chain

- **WHEN** a Smart Object with a supported, eligible Smart Filter chain is previewed in the Shear below-input pane at scale 1 over the whole document within the staging memory budget
- **THEN** the pane matches the composite with Shear appended as a Smart Filter and the document remains unchanged

#### Scenario: Re-edit hides later filters

- **WHEN** an existing supported, eligible gallery or Shear Smart Filter is re-edited with later filters above it
- **THEN** the preview shows the replacement following only the earlier filters and cancelling restores the original chain and history

#### Scenario: Reduced preview retains the chain

- **WHEN** either preview of a supported, eligible chain is reduced below full scale
- **THEN** it includes the existing chain and the pending effect on the reduced copy while preserving its bounded dimensions

#### Scenario: Chain samples across the preview edge

- **WHEN** a supported, eligible scale-1 gallery preview is cropped through a Smart Filter's neighborhood and includes its required context
- **THEN** the visible preview agrees with the corresponding portion of the committed composite

#### Scenario: Selection, filter mask and layer composition

- **WHEN** a new or re-edited preview has a selection, an existing or absent Smart Filter mask, disabled records, or nontrivial layer blending
- **THEN** it follows the same mask, enablement and layer-compositing rules as the existing Smart Filter preview

#### Scenario: Pixel layer previews remain unchanged

- **WHEN** a gallery stack or Shear is previewed on a pixel layer
- **THEN** it follows the existing reduced-copy preview path

#### Scenario: Cold or oversized chain avoids an unbounded build

- **WHEN** the decoded source cannot be prepared within the bounded decode, or staging exceeds its budget
- **THEN** the preview uses only already-rendered display pixels for a current-image crop or eligible Gallery approximation, or clearly indicates an unavailable preview. No display tiles are built and the document remains unchanged

#### Scenario: Unsupported records preserve baked fallback

- **WHEN** an enabled unknown record remains in the preview chain
- **THEN** an already-rendered baked image remains visible without a claim that the pending effect rendered, or the unavailable preview is indicated; a disabled or truncated unknown record does not block a supported prefix

#### Scenario: Colored Pencil keeps its paper colour

- **WHEN** a seeded Colored Pencil with nonwhite paper is previewed in a mixed gallery stack on a supported Smart Filter chain
- **THEN** its full seven-slot record, including paper colour and seed, is used with the same scaling rules as the existing gallery preview

#### Scenario: Gallery prepares an eligible cold source [cold-gallery-source]

- **WHEN** the embedded source and filter-chain pixels are cold for an eligible Gallery preview
- **THEN** preparation makes the preview available and the pending stack matches the warm path at scale one, leaving the document and history unchanged

#### Scenario: Shear prepares an eligible cold source [cold-shear-source]

- **WHEN** the embedded source pixels are cold for the Shear below-input pane and the request fits the existing limits
- **THEN** the pane and its canvas proxy use the current candidate after preparation and keep the existing preview dimensions and cancelling behavior

#### Scenario: Cold source follows the host colour mode [cold-host-colour]

- **WHEN** an eligible cold source is prepared for a CMYK document
- **THEN** its colours are mapped through the document's profile as the warm source's are, and a source prepared for another colour state is not reused

#### Scenario: Cold decode obeys allocation and format admission [cold-decode-admission]

- **WHEN** a cold embedded payload exceeds the decode allowance, carries no usable stored merged source, uses stack mode or fails to decode
- **THEN** preparation declines without warming the shared render source cache or mutating the document

#### Scenario: Preview ignores cancelled or superseded work [cold-preview-lifetime]

- **WHEN** preparation is in flight and the dialog cancels, the active target changes, or the user requests newer parameters
- **THEN** late work cannot display a cancelled or stale candidate, and the current eligible request uses the latest controls

#### Scenario: Charge the retained decode across concurrent views [cold-resident-budget]

- **WHEN** a prepared source remains available while another view requests cold decode, or the first source is dropped
- **THEN** the shared governor accounts for retained and transient bytes, declines allocation beyond available room, and releases a discarded source's reservation

### Requirement: Gallery distinguishes ready display fallback from filtered previews

Filter Gallery SHALL keep its catalog thumbnails independent of main candidate admission. If the exact thumbnail seed is unavailable, the Gallery MAY filter a bounded sample of ready current display pixels to illustrate each effect. It SHALL retry seeding when an allowed source arrives. For a new Smart Filter request whose staged candidate cannot be rendered, the Gallery SHALL preview the selected visible effects in order on a bounded whole-image mip of ready pixels when they represent only the active Smart Object. The pane SHALL identify this preview as approximate. The Gallery MAY show other eligible already-rendered current pixels only with an explicit unavailable status. A baked fallback SHALL use ready, non-stale tiles without starting a tile build. A baked image containing a re-edited or pending effect SHALL NOT stand in for the required preview prefix. Closing or changing source SHALL discard the old thumbnail work.

#### Scenario: Oversized new Smart Filter keeps the Gallery informative [gallery-ready-fallback]

- **WHEN** an oversized new Smart Filter request has ready display pixels that include other visible layers or cannot safely approximate the affected layer
- **THEN** the Gallery shows the current image with a preview-unavailable label, renders filtered catalog thumbnails, and leaves the document and history unchanged

#### Scenario: Oversized Gallery responds to the selected effect and its controls [gallery-interactive-proxy]

- **WHEN** the sole visible document-sized opaque Smart Object with Gaussian Blur opens Filter > Filter Gallery at 21.9% on a 1600×1200 document, and the user selects Cutout and changes its options
- **THEN** both changes update the main viewport pixels, panning and zooming within the approximation keep filter positions anchored, one label fixed to the bottom of the pane marks the preview approximate while the picture pans, and cancelling leaves the document and history unchanged

#### Scenario: Approximate preview uses the ordered visible stack within budget [gallery-proxy-stack]

- **WHEN** an eligible ready crop previews several supported effects, and the user reorders or hides an effect
- **THEN** the approximation reflects only the visible effects in order, within the preview bounds

#### Scenario: The ready approximation respects source and work admission [gallery-proxy-admission]

- **WHEN** an oversized request has a selection, masks or blend modifiers, an enabled unsupported Smart Filter record, or exceeds the bounded proxy work allowance
- **THEN** a filtered approximation is unavailable and any shown ready current image carries the unavailable status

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
