## ADDED Requirements

### Requirement: Drag selected pixels into another document

When a Move-tool drag of selected pixels reaches another document's tab or
canvas (tab strip, tiled layout, or floating window), the in-document move
SHALL be cancelled, leaving the source pixels and selection as they were, and
the drag SHALL carry the selected pixels of the source's active layer. Released
on that tab or canvas, it SHALL add them to the document shown there as one new
layer named by the destination's next `Layer N`, sized to the selected
pixels' bounds with the selection coverage and the layer mask folded into its
transparency, every channel and native-depth or source-mode store of the layer
kept, placed by the
Move-tool placement rules of the Layers-panel requirement "Drag a layer into
another document" and converted to the destination's mode and depth by the
same rules, as one undoable step. That document SHALL become active with the
new layer selected. The source document SHALL be unchanged and record no state.
A drop on the source's own tab or canvas, or a selection that covers no pixel
of the active layer, SHALL copy nothing.

#### Scenario: Selected pixels become a layer in another document [scm_drag_to_document]

- **WHEN** a 4×4 selection over red pixels is dragged with the Move tool onto
  another document's canvas and released
- **THEN** that document gains one new layer `Layer 1` holding the 4×4 red
  pixels under the pointer as grabbed, in one undo step, and the source keeps
  its pixels, selection, and history

#### Scenario: Selected pixels on a tab are centred [scm_drag_to_document_tab]

- **WHEN** the same drag is released on another document's tab
- **THEN** the new layer's pixels are centred on that document's canvas

#### Scenario: An empty selection copies nothing [scm_drag_to_document_empty]

- **WHEN** the selection covers only transparent pixels of the active layer and the drag is released on another document
- **THEN** neither document changes
