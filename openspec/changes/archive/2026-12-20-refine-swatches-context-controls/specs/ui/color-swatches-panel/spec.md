## ADDED Requirements

### Requirement: Swatches footer icon assets

The Swatches footer SHALL use the same icon catalogue assets as the Layers footer for New Group, New, and Delete.

#### Scenario: Swatches uses the shared footer icons [sw_footer_shared_icons]

- **WHEN** the Swatches footer is constructed
- **THEN** its three creation and deletion buttons use those catalogue icons with the corresponding actions

### Requirement: Swatches item context actions

The Swatches item context menus SHALL list Append Default Swatches, Import Swatches, Export Selected Swatches, and Export Swatches for Exchange first, followed by the applicable Rename and Delete commands, a separator, New Swatch Preset, and New Swatch Group. Rename SHALL address the item under the pointer. Export and delete SHALL address the current selection after selecting the clicked item when necessary.

#### Scenario: Group and swatch menus use the clicked target [sw_context_clicked_item]

- **WHEN** a user opens an item context menu on a group or a swatch outside the current selection
- **THEN** that item becomes selected and its menu shows the library, item, and creation actions in order

#### Scenario: Context actions preserve the selection [sw_context_selection]

- **WHEN** a user opens an item context menu on one of several selected swatches and deletes the selection
- **THEN** the menu preserves the selection and deletion removes each selected item
