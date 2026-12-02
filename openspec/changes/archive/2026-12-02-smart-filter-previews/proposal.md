# Proposal

## Why

The Filter Gallery canvas and Shear's below-input pane filter a reduced layer's channels, but Smart Object compositing reads the Smart Filter chain instead. Their previews therefore omit the pending effect over an existing chain.

## What Changes

- Render those two previews from the existing Smart Filter chain with the pending effect, respecting its mask and the active layer's admitted composite context. Use the existing rendered cache where applying the pending effect there is equivalent; otherwise stage the chain.
- When re-editing a Smart Filter, preview the replacement after the filters below it, omitting filters above it, without changing the document.
- Preserve the existing reduced-preview behavior for ordinary pixel layers and the gallery's bounded preview dimensions. A warm unmasked Shear preview may use a whole-layer reduced approximation; cold decoded sources, oversized work and nonfaithful layer routes may show Preview unavailable. No Photoshop parity is claimed.

## Capabilities

### New Capabilities

- `imaging/smart-filter-previews`: chain-aware Filter Gallery and Shear previews.

### Modified Capabilities

None.

## Impact

Filter preview construction in the application and reduced document rendering in pictura-render; automated regression coverage. No new dependencies.
