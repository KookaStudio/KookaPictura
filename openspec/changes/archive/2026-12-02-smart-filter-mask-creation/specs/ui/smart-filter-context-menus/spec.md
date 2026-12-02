## MODIFIED Requirements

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

## ADDED Requirements

### Requirement: The Smart Filters row previews its filter mask

With Layers thumbnails enabled, the Smart Filters group row SHALL show one grayscale thumbnail when the stack has a filter mask, reflecting the mask coverage. The thumbnail SHALL sit between the eye and the name, with the nested-row name gap on each side. Deleting the mask SHALL remove the thumbnail and restore the direct eye-to-name gap. Individual filter rows SHALL continue to show no thumbnail.

#### Scenario: The group shows the shared mask [sfa_group_mask_thumbnail]

- **WHEN** a Smart Filter is first applied without a selection and its mask is then deleted
- **THEN** the group shows one white thumbnail between its eye and name after applying the filter, individual filter rows have no thumbnail, and deleting the mask restores the direct eye-to-name gap
