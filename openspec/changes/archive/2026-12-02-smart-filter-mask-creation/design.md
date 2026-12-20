# Design

## Context

The codec maintains both the typed Smart Object and its preserved filter descriptor. The existing native writer emits any typed filter mask as FEid/FMsk data. Generic Filter menu entries, Lens Correction, and Pictura Raw have separate entry points that all attach through the codec.

## Decisions

- Initialize the first white mask inside the common staged attachment. An explicit selection carried by an apply operation takes precedence when coverage is absent. Re-edit paths preserve the current mask state. Keep the existing behavior for applying with a selection to a stack without a mask.
- Reuse the filter mask rectangle and the descriptor's white extension flag. Skip the unfiltered compositing pass for this uniform mask. A one-pixel white rectangle with white exterior represents uniform coverage with constant storage and compression work, even for large canvases. Author the enable and extension flags with the mask in the staged codec edit. Selected masks keep their document-sized coverage with a black exterior.
- Use the existing Smart Filters group context menu. The middle action is Delete Filter Mask when a mask exists and Add Filter Mask when absent. The action uses the clicked layer's path and takes the active document selection, when present. Record one edit through the existing damage and history path.
- Show a compact grayscale thumbnail on the synthetic group row using the existing positioned mask-thumbnail sampling. The card shares Layers panel thumbnail preferences. The filter stack and mask remain separately identifiable in the row model.

## Risks and verification

- Import older documents with filter stacks and absent masks as-is. The user can add a mask through the group menu. Appending with no selection to an existing maskless stack keeps it maskless.
- Verify exact native round-trip and full render coverage for the white extension. Photoshop's rendering of authored generic filters and authored FEid records remains an external compatibility check.
