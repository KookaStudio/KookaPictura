## MODIFIED Requirements

### Requirement: Smart Filter chain previews

For a supported Smart Filter chain that can be rendered within the preview memory budget, the Filter Gallery canvas and the Shear below-input pane SHALL preview the pending effect on the active Smart Object after its existing enabled chain, respecting the filter mask and layer compositing. A cold filtered-chain entry MAY be staged when the decoded source is ready and the preview meets admission limits. For a cold embedded PSD or PSB with usable stored merged pixels and no active stack mode, the preview SHALL prepare the original source on a worker when both decode and staging fit their bounds. A refused, failed or over-budget request SHALL NOT trigger unbounded allocation or build display tiles; it MAY use an already-rendered display crop, otherwise it SHALL clear and indicate that the preview is unavailable. Requests SHALL discard superseded and cancelled source preparations and rerender using the latest controls. Retained sources SHALL remain charged to the process memory governor until discarded. The admitted scope excludes visible layer effects, live type and other nonfaithful layer routes. An enabled unknown record SHALL retain an already-rendered baked fallback without claiming that the pending effect was rendered, or indicate that the preview is unavailable if no such crop exists; disabled unknown records SHALL NOT block a supported chain, and re-editing SHALL consider only the retained prefix. Re-editing SHALL preview the replacement after the filters below it and omit filters above it. For a warm supported unmasked chain, Shear MAY use a reduced whole-layer approximation within the sampling and allocation admission limits; cropped previews with insufficient filter context MAY differ from the full-resolution composite. Previewing and cancellation SHALL leave the document and history unchanged.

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
- **THEN** the preview uses only an already-rendered display crop without recomposition, or clearly indicates an unavailable preview, leaving the document unchanged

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
