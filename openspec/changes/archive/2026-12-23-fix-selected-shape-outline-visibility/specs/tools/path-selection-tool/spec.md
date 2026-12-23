## MODIFIED Requirements

### Requirement: Display selected shape layer outlines

When the layer path is the target, the canvas SHALL display the outlines of all selected visible shape layers. Path Selection and Direct Selection SHALL expose editable handles only for the focused path. An explicit Paths panel row SHALL suppress the shape-layer outlines. Turning off Target Path SHALL hide passive shape outlines while the focused editing overlay retains its curve, anchors and handles. Extras SHALL hide both overlays when Target Path is a member of Extras.

#### Scenario: Highlight several selected shape layers [path_selected_layer_outlines]

- **WHEN** a user selects two visible shape layers and switches between a drawing-independent tool and the path selection tools
- **THEN** both outlines SHALL be visible without editing either layer or recording history, and explicit path selection SHALL show the explicit path instead

#### Scenario: Control selected shape outlines [selected_shape_layer_passive_visibility]

- **WHEN** a user turns off Target Path in Move or Direct Selection with several shape layers selected
- **THEN** the passive outlines SHALL disappear and the focused Direct Selection overlay SHALL stay visible until Extras is turned off
