# ui/smart-filter-context-menus Specification

## Purpose
The Layers-panel context menus for the "Smart Filters" group row and each
smart-filter row.

## Requirements

### Requirement: The Smart Filters group row's context menu

Right-clicking the Smart Filters group row SHALL open a menu with exactly Disable Smart Filters (or Enable Smart Filters when the group is disabled), Delete Filter Mask when the object carries a mask or Add Filter Mask when it does not, and Clear Smart Filters, in that order. Each item SHALL act on the group's layer and refresh the panel. Add Filter Mask SHALL create an enabled mask using the active selection's coverage when present or white coverage otherwise, as one undoable edit.

#### Scenario: The group menu [sfcm_group_menu]

- **WHEN** the group menu is opened on a layer with two filters and a mask
- **THEN** the items are Disable Smart Filters, Delete Filter Mask, and Clear Smart Filters, in that order

#### Scenario: Delete Filter Mask follows the mask [sfcm_mask_gate]

- **WHEN** the mask is deleted and the group menu is opened again
- **THEN** Add Filter Mask is enabled in the former position of Delete Filter Mask

#### Scenario: The group toggles and clears [sfcm_group_actions]

- **WHEN** Disable Smart Filters and then Clear Smart Filters are chosen
- **THEN** the group is disabled and then every filter is removed

#### Scenario: Add Filter Mask restores a white mask [sfa_add_white_mask]

- **WHEN** Add Filter Mask is chosen with no selection on a stack whose mask was deleted
- **THEN** a white mask is shown and one Undo restores the absent-mask state

#### Scenario: Add Filter Mask uses the active selection [sfa_add_selected_mask]

- **WHEN** Add Filter Mask is chosen with only the left half selected
- **THEN** the mask is white on the left half and black on the right half

### Requirement: A smart filter row's context menu

Right-clicking a smart filter row SHALL open a menu with exactly `Edit Smart
Filter Blending Options…`, `Edit Smart Filter…`, `Disable Smart Filter` (or
`Enable Smart Filter`), and `Delete Smart Filter`. `Edit Smart Filter Blending
Options…` SHALL be enabled for an existing filter row and SHALL open the Smart
Filter Blending Options dialog for that filter. `Edit Smart Filter…` SHALL be
enabled only for a filter whose dialog we can reopen (Camera Raw, Lens
Correction, a generic filter with dialog parameters, or a Filter Gallery
stack); choosing it SHALL reopen that filter's dialog and replace the entry.
Double-clicking a smart filter row SHALL do the same as `Edit Smart Filter…`.

#### Scenario: The filter menu [sfcm_filter_menu]

- **WHEN** `tst_layers_smart_filters::smartFilterRowMenu` opens a filter row's
  menu
- **THEN** the items are Edit Smart Filter Blending Options…, Edit Smart Filter…,
  Disable Smart Filter, Delete Smart Filter, in that order, and Edit Smart
  Filter Blending Options… is enabled

#### Scenario: Edit is gated on the filter kind [sfcm_edit_gate]

- **WHEN** `tst_layers_smart_filters::editSmartFilterIsGatedOnKind` opens the
  menu on a camera-raw filter and on an unmodeled filter
- **THEN** Edit Smart Filter… is enabled for the camera-raw filter and disabled
  for the unmodeled one

#### Scenario: Edit reopens the dialog [sfcm_edit]

- **WHEN** `tst_layers_smart_filters::editSmartFilterRequestsTheDialog` chooses
  Edit Smart Filter… on a Lens Correction filter
- **THEN** the Lens Correction dialog opens prefilled and OK replaces the entry

#### Scenario: A double-click edits a generic filter [sfcm_double_click]

- **WHEN** `tst_smart_filter_apply::doubleClickReopensTheFilterDialog`
  double-clicks a generic filter row
- **THEN** that filter's dialog opens prefilled

#### Scenario: The filter toggles and deletes [sfcm_filter_actions]

- **WHEN** `tst_layers_smart_filters::filterRowDisablesAndDeletes` chooses
  Disable Smart Filter and then Delete Smart Filter
- **THEN** that filter is disabled and then removed

### Requirement: The Smart Filters row previews its filter mask

With Layers thumbnails enabled, the Smart Filters group row SHALL show one grayscale thumbnail when the stack has a filter mask, reflecting the mask coverage. The thumbnail SHALL use the owning layer's thumbnail card size, the document's clamped aspect-ratio geometry, and the shared transparency background and outline, sitting between the eye and the name with the nested-row name gap on each side. A plain click on the thumbnail SHALL select the owning layer, make the filter mask the active edit target, draw the mask thumbnail's white corner brackets, and clear the owning layer content thumbnail's active selection, so painting and targeting route to the filter mask rather than the layer pixels. An Alt-click SHALL additionally toggle the filter mask's solo canvas view (selecting the row, keeping the mask edit target, and recording no history), and a second Alt-click SHALL restore the composite. Alt+Shift-click SHALL toggle the rubylith overlay on the filter mask without changing the edit target. Clicking the layer content thumbnail SHALL return the active selection to layer content and clear the filter mask target and solo. Painting the filter mask SHALL update the thumbnail to the new coverage. Deleting the mask SHALL remove the thumbnail and restore the direct eye-to-name gap. Individual filter rows SHALL continue to show no thumbnail.

#### Scenario: The group shows the shared mask [sfa_group_mask_thumbnail]

- **WHEN** a Smart Filter is first applied without a selection and its mask is then deleted
- **THEN** the group shows one white thumbnail between its eye and name after applying the filter, individual filter rows have no thumbnail, and deleting the mask restores the direct eye-to-name gap

#### Scenario: The group mask thumbnail matches the layer thumbnail [sfa_group_mask_geometry]

- **WHEN** the Smart Filters group mask thumbnail is shown on a non-square document
- **THEN** its card matches the owning layer thumbnail's clamped document-aspect geometry and row height

#### Scenario: The group mask thumbnail activates [sfa_group_mask_activation]

- **WHEN** the user clicks the Smart Filters group's mask thumbnail
- **THEN** the group mask thumbnail is active with white brackets, the owning layer's content thumbnail is inactive, and the filter mask is the edit target; clicking the layer content thumbnail clears the target

#### Scenario: Alt-clicking the filter mask toggles solo [sfa_group_mask_alt_solo]

- **WHEN** the user Alt-clicks the Smart Filters group mask thumbnail, then Alt-clicks it again
- **THEN** the row is selected, the filter mask is the edit target with white brackets, and the canvas shows the mask coverage; the second click restores the composite and keeps the target, with no history recorded

#### Scenario: Alt+Shift toggles the filter mask overlay [sfa_group_mask_alt_shift]

- **WHEN** the user Alt+Shift-clicks the Smart Filters group mask thumbnail twice
- **THEN** the rubylith overlay turns on for the filter mask target and then off, without changing the mask edit target

#### Scenario: Painting updates the filter mask thumbnail [sfa_group_mask_thumbnail_updates]

- **WHEN** a black Brush stroke paints the filter mask and the panel refreshes
- **THEN** the Smart Filters group thumbnail shows the painted dark region, and undo restores its previous appearance

### Requirement: Layer and Smart Filter mask targets have distinct indicators

The Layers panel SHALL mark the targeted raster layer mask or Smart Filter mask active on its own thumbnail and clear the other mask's indicator.

#### Scenario: The owning layer also has a raster mask [sfcm_distinct_mask_targets]

- **WHEN** the user clicks the Smart Filter mask thumbnail of a Smart Object with a raster layer mask
- **THEN** only the Smart Filter mask thumbnail has the active mask indicator

### Requirement: Shift-click independently bypasses the Smart Filter mask

Shift-clicking the filter mask thumbnail SHALL toggle its enabled state as one undoable edit, display a red cross while disabled, and leave the filter stack's enabled state and stored mask samples intact.

#### Scenario: A filter mask is disabled and re-enabled [sfcm_shift_mask_bypass]

- **WHEN** the user Shift-clicks a mask that hides part of an enabled filter stack and then Shift-clicks it again
- **THEN** the filter applies without the mask after the first click and the thumbnail shows the disabled state, and the second click restores the previous composite and removes the disabled state
