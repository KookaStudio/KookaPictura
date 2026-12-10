## REMOVED Requirements

### Requirement: Target a supported raster surface

### Requirement: Publish a single raster edit

## ADDED Requirements

### Requirement: Target a supported layer surface
Edit > Puppet Warp SHALL open for one unlocked, visible supported surface: an 8-, 16-, or 32-bit RGB or Grayscale raster layer, its targeted ordinary raster user mask, its active vector mask, or an embedded Smart Object. A native-depth raster SHALL have a retained store at the document depth whose rect and planes match the layer. It SHALL reject Background, groups, adjustments, type, shapes, unsupported color modes, linked layer sets, active pixel selections, Smart Objects that cannot carry a Smart Filter, and surfaces outside the workspace limits.

#### Scenario: Warp an imported 8-bit raster or its mask [puppet-native]
- **WHEN** an eligible 8-bit RGB or Grayscale layer has retained native samples
- **THEN** the layer or its mask is editable, and applying preserves authoritative color and mask data without stale retained samples

#### Scenario: Warp a retained 16- or 32-bit raster [puppet-native-depth]
- **WHEN** a 16- or 32-bit layer has a retained native store matching its rect and depth
- **THEN** the command is enabled, the preview shows the deformation, and applying writes warped native samples at the same depth

#### Scenario: Warp a layer with a linked raster mask [puppet-linked]
- **WHEN** a supported layer with a linked raster mask is warped
- **THEN** its color and mask deform with the same mesh and one undo restores both, including when their bounds differ

#### Scenario: Warp an active vector mask [puppet-vector-mask]
- **WHEN** the active Paths row is a layer's vector mask and the user applies a deformation
- **THEN** the mask's subpath points follow the mesh, the mask stays vector, and the layer color is unchanged

#### Scenario: Warp a Smart Object non-destructively [puppet-smart-object]
- **WHEN** an embedded Smart Object is the active target and the user applies a deformation
- **THEN** the object gains one enabled Puppet Warp Smart Filter, its embedded source remains, and earlier Smart Filters still apply

#### Scenario: Enable the command for the selected surface [puppet-target]
- **WHEN** the user selects a supported raster, mask, vector mask, or Smart Object, then a locked or unsupported surface
- **THEN** the menu enables the operation for the supported surface and disables it for the unsupported surface

### Requirement: Publish a single edit
The editor SHALL leave source pixels, path points, Smart Filters, and history untouched until Apply. A changed result SHALL become one undoable edit of the targeted surface. Cancel, stale targets, identity, and refused output SHALL leave history and content untouched.

#### Scenario: Cancel, apply, and undo a mesh edit [puppet-transaction]
- **WHEN** the user cancels a preview, applies a changed mesh, and undoes the operation
- **THEN** cancel leaves the original intact, apply commits one history entry, and undo restores the original

#### Scenario: Warp a raster mask without modifying layer color [puppet-mask]
- **WHEN** the user applies a deformation to a targeted ordinary raster user mask
- **THEN** the mask alone changes and undo restores its original geometry and samples

#### Scenario: Preserve native depth and samples [puppet-native-commit]
- **WHEN** the user applies a changed mesh to a 16- or 32-bit raster
- **THEN** the layer keeps its depth, its 8-bit channels narrow the warped native planes, and 32-bit float values outside the display range are not clamped

#### Scenario: Undo a vector-mask deformation [puppet-vector-commit]
- **WHEN** the user applies a changed mesh to a vector mask and undoes it
- **THEN** one history entry records the edit and undo restores every subpath point

#### Scenario: Undo a Smart Object deformation [puppet-smart-commit]
- **WHEN** the user applies a changed mesh to a Smart Object and undoes it
- **THEN** one Smart Filter is appended, undo removes it, and the embedded source is unchanged

#### Scenario: Refuse oversized or identity output [puppet-bound]
- **WHEN** the source or output exceeds the workspace limits, or the user applies an identity mesh
- **THEN** no partial edit or history entry is created

#### Scenario: Refuse a stale target [puppet-stale]
- **WHEN** the source document, target binding, revision, or eligibility changes before Apply
- **THEN** Apply leaves pixels, geometry, Smart Filters, and history untouched

## MODIFIED Requirements

### Requirement: Edit Puppet Warp in the workspace
Edit > Puppet Warp SHALL enter a pending session on the current document canvas. It SHALL render a live composite preview in document coordinates with the active layer's stacking, transparency, raster-mask behavior, vector-mask outline, or Smart Filter result. The preview and overlay SHALL follow the current viewport on pan, zoom, and view rotation. The options bar SHALL offer Mode, Density, Expansion, Show Mesh, Pin Depth, Rotate, angle, Reset, Cancel, and Apply while the session is active. Reset SHALL clear pins and restore the starting settings without committing. The initial Expansion SHALL be 2 pixels when its padded mesh fits the area limit and otherwise 0, shown in the options bar; Reset SHALL restore the value chosen at entry. Preview replacement and teardown SHALL remove stale prior preview pixels. Feather and effects outside target bounds SHALL be included in the displayed composite.

#### Scenario: Start a workspace session [puppet-workspace]
- **WHEN** the user invokes Edit > Puppet Warp on an eligible surface
- **THEN** the active document canvas hosts the mesh and the options bar offers Puppet Warp controls without opening an editing dialog

#### Scenario: Preview a Smart Object or vector mask [puppet-preview-target]
- **WHEN** a pending mesh deforms a Smart Object or an active vector mask
- **THEN** the canvas shows the warped Smart Filter result or vector-mask outline in the layer stack without changing the document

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
