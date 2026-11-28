## ADDED Requirements

### Requirement: Edit Puppet Warp in the workspace
Edit > Puppet Warp SHALL enter a pending session on the current document canvas. It SHALL render a live composite preview in document coordinates with the active layer's stacking, transparency, and raster-mask behavior. The preview and overlay SHALL follow the current viewport on pan, zoom, and view rotation. The options bar SHALL offer Mode, Density, Expansion, Show Mesh, Pin Depth, Rotate, angle, Reset, Cancel, and Apply while the session is active. Reset SHALL clear pins and restore the starting settings without committing. The initial Expansion SHALL be 2 pixels when its padded mesh fits the area limit and otherwise 0, shown in the options bar; Reset SHALL restore the value chosen at entry. Preview replacement and teardown SHALL remove stale prior preview pixels. Feather and effects outside target bounds SHALL be included in the displayed composite.

#### Scenario: Start a workspace session [puppet-workspace]
- **WHEN** the user invokes Edit > Puppet Warp on an eligible raster
- **THEN** the active document canvas hosts the mesh and the options bar offers Puppet Warp controls without opening an editing dialog

#### Scenario: Navigate and draw over the document preview [puppet-viewport]
- **WHEN** the user zooms, pans, and rotates the view with a pending mesh and drags a pin
- **THEN** the pin remains registered to the document and the preview shows the deformation in the layer stack, including transparent areas and raster masks

#### Scenario: Start and reset at the mesh area limit [puppet-near-limit]
- **WHEN** an eligible source fits the mesh limit at zero Expansion but not at two pixels, and the user starts and resets the session
- **THEN** the session starts with zero Expansion visibly selected and Reset restores zero without editing the document

#### Scenario: Replace successive preview footprints [puppet-preview-clear]
- **WHEN** successive deformations move the preview into disjoint regions, followed by Reset, a refused solve, or Cancel
- **THEN** no stale preview pixels remain outside the current complete presentation and refusal shows either the complete last valid presentation or the original

#### Scenario: Recover from a preview work limit [puppet-preview-budget]
- **WHEN** a visible preview would exceed the bounded level-zero recomposition budget
- **THEN** the original is shown with pin handles available, Apply is disabled, and zooming in permits a bounded retry

#### Scenario: Composite mask and effect reach [puppet-composite-reach]
- **WHEN** a targeted raster mask or linked mask has feather or the layer has an effect extending outside the target bounds
- **THEN** the visible preview includes the affected composite pixels and agrees with the committed document in the displayed viewport

#### Scenario: Reset and undo local edits [puppet-reset]
- **WHEN** the user changes an option, places pins, undoes a pin gesture, and invokes Reset
- **THEN** canvas input edits the pending mesh, Reset restores starting settings, and document history remains unchanged

### Requirement: Own and release workspace input
The pending Puppet Warp session SHALL own canvas pin gestures and its scoped shortcuts until applied, canceled, resolved by the normal pending transform decision, or invalidated. A pending layer or tool change SHALL use the normal transform decision. Different document content or an unbound canvas SHALL never receive a stale commit. Input and the options bar SHALL return to the active tool after teardown. Text input SHALL retain its ordinary editing keys.

#### Scenario: Commit or cancel using workspace controls [puppet-workspace-transaction]
- **WHEN** the user cancels a pending transformation and then applies a changed one using workspace controls or shortcuts
- **THEN** cancellation leaves the original intact, Apply records one edit, and the tool options and mouse handling return to their normal state

#### Scenario: Leave a pending session [puppet-leave]
- **WHEN** the user requests another tool or layer or leaves the document with a pending Puppet Warp
- **THEN** the pending decision or document teardown handles the original session and subsequent input cannot change a different document
