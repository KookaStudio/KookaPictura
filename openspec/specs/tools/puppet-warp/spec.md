# tools/puppet-warp Specification

## Purpose
Deform raster content with a triangulated mesh and interactive pins while keeping the document intact until the user applies the result.

## Requirements

### Requirement: Deform a triangulated mesh with pins
The Puppet Warp editor SHALL let the user place, select, drag, and remove pins. Pin positions SHALL be hard constraints on the deformation. Density SHALL change mesh resolution, Expansion SHALL pad the mesh, and Mode SHALL change how nearby pins influence unpinned vertices. Show Mesh SHALL control mesh display independently of pins; holding H SHALL hide pins until release. The active pin SHALL support moving forward and backward in depth, Auto and manual rotation, and deletion by Delete or Alt-click on the pin. Alt-drag on its nearby rotation ring SHALL rotate it manually. Shift-click SHALL select multiple pins and Shift-drag SHALL move the selected pins together; Ctrl+A SHALL select all pins, Ctrl+D SHALL deselect them, and Ctrl+Z SHALL undo the last pin adjustment inside the editor.

#### Scenario: Drag one pin while another anchors the mesh [puppet-anchor]
- **WHEN** one pin is dragged while a second stays fixed
- **THEN** the moved and fixed vertices reach their exact requested positions and the rest of the mesh deforms

#### Scenario: Preserve the area around a stationary anchor [puppet-anchor-area]
- **WHEN** two pins are 100 pixels apart, both use manual zero rotation, and one moves 10 pixels while the other stays fixed in Normal mode
- **THEN** points within one pixel of the fixed pin move less than one pixel

#### Scenario: Change the visible mesh and pin options [puppet-controls]
- **WHEN** the user changes the mesh options, selects or rotates a pin with its Alt-drag ring, changes its depth, holds and releases H, selects and moves multiple pins, undoes a pin adjustment, and Alt-clicks a pin
- **THEN** the editor updates the preview without changing the document, H hides only pins until release, selection and local undo work, and Alt-click removes the pin

#### Scenario: Continue from automatic rotation [puppet-auto-gesture]
- **WHEN** the user Alt-drags the rotation ring of a pin with a nonzero Auto angle
- **THEN** manual rotation begins at the solved angle without a jump

#### Scenario: Solve automatic and manual rotation [puppet-rotation]
- **WHEN** pins move with Auto rotation or a pin is set to a manual angle
- **THEN** the pin-local rotations follow the documented solve and pin positions remain exact

#### Scenario: Render a folded mesh [puppet-fold]
- **WHEN** folded triangles overlap and the user changes their owners' pin depth
- **THEN** the front triangle wins with deterministic ties and preview and commit use the same ordering

#### Scenario: Sample a warped raster and mask [puppet-sampling]
- **WHEN** a mesh maps pixel centers across a translucent raster edge or outside a mask
- **THEN** the result uses premultiplied bilinear raster sampling, the mask's default exterior, and the transformed bounds consistently in preview and commit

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

### Requirement: Own and release workspace input
The pending Puppet Warp session SHALL own canvas pin gestures and its scoped shortcuts until applied, canceled, resolved by the normal pending transform decision, or invalidated. A pending layer or tool change SHALL use the normal transform decision. Different document content or an unbound canvas SHALL never receive a stale commit. Input and the options bar SHALL return to the active tool after teardown. Text input SHALL retain its ordinary editing keys.

#### Scenario: Commit or cancel using workspace controls [puppet-workspace-transaction]
- **WHEN** the user cancels a pending transformation and then applies a changed one using workspace controls or shortcuts
- **THEN** cancellation leaves the original intact, Apply records one edit, and the tool options and mouse handling return to their normal state

#### Scenario: Leave a pending session [puppet-leave]
- **WHEN** the user requests another tool or layer or leaves the document with a pending Puppet Warp
- **THEN** the pending decision or document teardown handles the original session and subsequent input cannot change a different document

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

### Requirement: Record and replay Puppet Warp in Actions
Applying a changed Puppet Warp session while an action records SHALL append one `edit.puppet.warp` step whose app-native parameters carry a format version, Mode, Density, Expansion in pixels, and every pin's rest point, target point, manual angle or Auto, and ordinal in depth order. Pin points SHALL be stored relative to the target's bounds. Cancel, refusal, and identity SHALL record nothing. Playback with the step's modal control off SHALL apply the recorded mesh to the current eligible target without opening the workspace, as one undoable edit. Playback with the modal control on SHALL open the workspace seeded with the recorded pins and options; Apply SHALL continue playback with the confirmed values and Cancel SHALL stop it. A step that cannot apply because no eligible target exists, its parameters are malformed or of an unknown version, its pins do not fit the target mesh, or its result is identity SHALL fail with a named reason and leave pixels, geometry, Smart Filters, and history untouched.

#### Scenario: Record an applied mesh [puppet-action-record]
- **WHEN** the user applies a changed Puppet Warp session while recording, then cancels a second session
- **THEN** exactly one step is appended and it carries the options and the pins relative to the target bounds

#### Scenario: Replay a recorded mesh without UI [puppet-action-replay]
- **WHEN** a recorded step plays with its modal control off on the same document state
- **THEN** the result matches the interactively applied deformation and one history entry is added

#### Scenario: Replay on a differently sized target [puppet-action-relative]
- **WHEN** a recorded step plays on a target whose bounds differ from the recording target
- **THEN** each pin maps to the same fraction of the new bounds

#### Scenario: Replay with the modal control on [puppet-action-modal]
- **WHEN** a recorded step plays with its modal control on and the user applies, then plays again and cancels
- **THEN** the workspace opens with the recorded pins and options, Apply commits and returns the confirmed values, and Cancel stops playback without editing the document

#### Scenario: Refuse an unusable step [puppet-action-refuse]
- **WHEN** a step plays with no eligible target, a malformed or newer payload, a pin outside the target mesh, or an identity mesh
- **THEN** playback fails with a named reason and the document and history are unchanged
