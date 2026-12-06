# Design

## Context

The panel projects the shared `PresetStore` into `SwatchGrid`. The grid owns hit testing and color application. The Preset Manager already stages library data before publication and uses the existing ACO and ASE codecs.

## Goals / Non-Goals

**Goals:** Use one grid for all panel views. Retain the shared list and existing Adobe library codecs as the source of truth.

**Non-goals:** A new codec, new bundled color books, and changes to standalone Preset Manager selection or save behavior.

## Decisions

- Add a display mode to the existing grid. The geometric helpers drive paint, hit testing, and scrolling together. The layout menu updates its checked item when shown, and its preference lives with other panel display settings.
- Rename by the live preset ID, changing only the shared row's name. The durable preset record keeps its native color data and is encoded with the updated name. Refresh the grid with the previous selected ID when it still exists. Keep standalone panel use available for the grid and picker paths.
- Route library actions through the existing Preset Manager. Before publishing a readable panel replacement, accept Discard, or complete an atomic ACO save of the previous full list. Cancel and save errors stop replacing. Capture the current rows and recheck the import request after every nested chooser and at staged commit. The store advances that request counter for any list mutation or competing import. Reset keeps its independent replace, append and cancel prompt.
- Force the extension on the panel's explicitly formatted saves. The Preset Manager's general selection-aware Save Set keeps using the chosen export filter.

## Risks / Trade-offs

- A pre-save needs a definitive result before replacing, so only this short save is synchronous. The existing background reader and staged publication remain shared.
- Repainting the item list is bounded to the visible area. Large imported libraries retain their existing ability to scroll.
