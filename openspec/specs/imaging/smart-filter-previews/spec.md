# imaging/smart-filter-previews Specification

## Purpose
Define how Filter Gallery and Shear preview a pending effect on an existing Smart Filter chain within the preview memory and sampling budget.

## Requirements

### Requirement: Smart Filter chain previews

For a supported Smart Filter chain that can be rendered within the preview memory budget, the Filter Gallery canvas and the Shear below-input pane SHALL preview the pending effect on the active Smart Object after its existing enabled chain, respecting the filter mask and layer compositing. A cold filtered-chain entry MAY be staged when the decoded source is ready and the preview meets admission limits. A cold decoded source or over-budget request SHALL NOT cause an unbounded full-layer allocation; it MAY use an already-rendered display crop without requesting tiles or recompositing; otherwise it SHALL clear and indicate that the preview is unavailable. The admitted scope excludes visible layer effects, live type and other nonfaithful layer routes. An enabled unknown record SHALL retain an already-rendered baked fallback without claiming that the pending effect was rendered, or indicate that the preview is unavailable if no such crop exists; disabled unknown records SHALL NOT block a supported chain, and re-editing SHALL consider only the retained prefix. Re-editing SHALL preview the replacement after the filters below it and omit filters above it. For a warm supported unmasked chain, Shear MAY use a reduced whole-layer approximation within the sampling and allocation admission limits; cropped previews with insufficient filter context MAY differ from the full-resolution composite. Previewing and cancellation SHALL leave the document and history unchanged.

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

- **WHEN** the decoded source is cold or evicted, or staging exceeds its budget
- **THEN** the preview uses only an already-rendered display crop without recomposition, or clearly indicates an unavailable preview, leaving the document unchanged

#### Scenario: Unsupported records preserve baked fallback

- **WHEN** an enabled unknown record remains in the preview chain
- **THEN** an already-rendered baked image remains visible without a claim that the pending effect rendered, or the unavailable preview is indicated; a disabled or truncated unknown record does not block a supported prefix

#### Scenario: Colored Pencil keeps its paper colour

- **WHEN** a seeded Colored Pencil with nonwhite paper is previewed in a mixed gallery stack on a supported Smart Filter chain
- **THEN** its full seven-slot record, including paper colour and seed, is used with the same scaling rules as the existing gallery preview
