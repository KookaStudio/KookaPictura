# ui/styles-panel Specification

## Purpose
Give users a dock panel over the shared Styles preset list: browse style
thumbnails, apply a style to the selected layers or by dragging it onto a
layer, capture a layer's effects as a new style, and manage `.asl` and native
style libraries.

## Requirements

### Requirement: Styles panel surface

The application SHALL expose `Window > Styles` as a checkable command that
shows and hides a Styles panel. The panel SHALL list the shared Styles preset
list in stored order. Each row SHALL show a thumbnail rendered from the
style's effects on a sample shape, and the style name as text or tooltip
depending on the display mode. The panel menu SHALL offer the display modes
Text Only, Small Thumbnail, Large Thumbnail, Small List and Large List, with
Small Thumbnail as the default. The thumbnail shape and backdrop SHALL be
documented as an approximation of CS6's swatch artwork.

#### Scenario: The Window command toggles the panel [sty_toggle]

- **WHEN** the user triggers `Window > Styles`
- **THEN** the Styles panel becomes visible and the command is checked, and triggering it again hides the panel

#### Scenario: The panel lists the presets with thumbnails [sty_list_thumbnails]

- **WHEN** the Styles list holds presets
- **THEN** the panel shows one row per preset in stored order, each with a non-blank thumbnail of its effects and its name

#### Scenario: Display modes change the presentation [sty_display_modes]

- **WHEN** the user picks each display mode from the panel menu
- **THEN** the list switches between text rows, small and large thumbnail grids, and small and large thumbnail-with-name rows, and the picked mode is checked in the menu

### Requirement: Apply a style from the panel

Clicking a style SHALL replace the layer style of every selected layer that
can carry a style with the preset's effects, embedding any patterns the style
carries, as one history state named "Apply Style". `Shift`-clicking SHALL add
the preset's effects to each layer's current style instead: an effect the
preset carries SHALL replace the same effect on the layer, and the layer's
other effects SHALL remain. A background layer or a group SHALL be left
unchanged, and when no selected layer can take the style nothing SHALL be
recorded.

#### Scenario: Click replaces the style on the selected layers [sty_apply_replace]

- **WHEN** two pixel layers are selected, one with a Stroke, and the user clicks a style holding a Drop Shadow
- **THEN** both layers carry exactly the preset's Drop Shadow, and one "Apply Style" history state is added

#### Scenario: Shift-click adds effects [sty_apply_append]

- **WHEN** a layer has a Stroke and the user Shift-clicks a style holding a Drop Shadow
- **THEN** the layer carries both the Stroke and the preset's Drop Shadow

#### Scenario: A background layer takes no style [sty_apply_refused]

- **WHEN** only the background layer is selected and the user clicks a style
- **THEN** the document and its history are unchanged

#### Scenario: A style with a pattern embeds it [sty_apply_pattern]

- **WHEN** the user applies a style whose Pattern Overlay references a pattern carried by the preset
- **THEN** the document holds that pattern and the layer's Pattern Overlay references it

### Requirement: Drag a style onto layers

Dragging a style out of the panel SHALL apply it to the layer it is dropped
on: a Layers panel row that can carry a style, or the topmost layer with
pixels under the pointer on that document's canvas. `Shift` held at the drop
SHALL add the effects instead of replacing them. A drop on a row or pixel that
cannot take a style SHALL be refused.

#### Scenario: Drop on a Layers row applies the style [sty_drag_layers_row]

- **WHEN** the user drags a style onto an unselected pixel layer's row in the Layers panel
- **THEN** that layer carries the style and the selection is unchanged

#### Scenario: Drop on the canvas applies to the layer under the pointer [sty_drag_canvas]

- **WHEN** the user drops a style on a canvas point covered by a pixel layer's content
- **THEN** that layer carries the style

#### Scenario: A drop on a background row is refused [sty_drag_refused]

- **WHEN** the user drags a style onto the background layer's row
- **THEN** the drop is refused and the document is unchanged

### Requirement: Create, clear, rename and delete styles

The panel SHALL offer Create New Style (footer button and menu), which SHALL
prompt for a name and append a preset holding the active layer's effects and
their patterns; it SHALL be unavailable when the active layer has no style.
Clear Style SHALL remove the effects from the selected layers as one history
state. Double-clicking a style SHALL prompt for a new name. The footer's Delete
Style button SHALL delete the current style, and `Alt`-clicking a style SHALL
delete it. The panel menu SHALL keep the panel-column inventory's entries. Every list change SHALL persist through the shared preset
store.

#### Scenario: Create New Style captures the active layer's effects [sty_create]

- **WHEN** the active layer has a Drop Shadow and the user creates a style named "Mine"
- **THEN** the Styles list ends with "Mine", and applying it to another layer gives that layer the same Drop Shadow

#### Scenario: Create New Style needs a style on the layer [sty_create_disabled]

- **WHEN** the active layer has no effects
- **THEN** Create New Style is unavailable in the footer and the panel menu

#### Scenario: Clear Style removes the effects [sty_clear]

- **WHEN** a styled layer is selected and the user clicks Clear Style
- **THEN** the layer has no effects and one history state is added

#### Scenario: Rename and delete change the shared list [sty_rename_delete]

- **WHEN** the user renames a style by double-clicking it and then deletes two others, one by the footer button and one by Alt-click
- **THEN** the shared Styles list shows the new name and no longer holds the deleted styles

### Requirement: Style libraries and defaults

The panel menu SHALL offer Preset Manager, Load Styles, Save Styles, Replace
Styles and Reset Styles, and SHALL list the style libraries found in the
preset folders at its bottom with Append and Replace. Load and Replace SHALL
read `.asl` and native sets. Save Styles SHALL offer the Photoshop `.asl`
format first and the native set second. The Styles list SHALL start from, and
Reset Styles SHALL restore, a small default set of original Pictura styles
(not CS6's library), each of which applies like any other style.

#### Scenario: Save Styles writes an .asl library [sty_save_asl]

- **WHEN** the user saves the Styles list as an `.asl` file and loads it back with Replace Styles
- **THEN** the list holds the same names in the same order, and each style applies with the same effects

#### Scenario: The default set ships and resets [sty_defaults]

- **WHEN** the Styles list is fresh, or Reset Styles is chosen with Replace
- **THEN** the list holds the default styles, each with at least one effect, and applying any of them changes a pixel layer's style

#### Scenario: Discovered libraries are listed in the menu [sty_library_menu]

- **WHEN** an `.asl` file is in the user Styles preset folder and the panel menu opens
- **THEN** the menu ends with that library's name, offering Append and Replace

#### Scenario: A styles library saved here opens in Photoshop CS6 [sty_asl_photoshop]

- **WHEN** a library saved by Save Styles is loaded in Photoshop CS6
- **THEN** Photoshop lists the same style names and the effects look the same

### Requirement: Style presets carry Blending Options in the panel

Clicking or dragging a style that carries Blending Options SHALL replace the
target layer's Blending Options as well as its effects. A style without
Blending Options SHALL leave the target's Blending Options unchanged.
`Shift`-clicking or Shift-dropping SHALL merge only the style's effects and
SHALL keep the target's Blending Options. All of these SHALL remain one
"Apply Style" history state when layers change.

#### Scenario: Click applies Blending Options [sty_apply_blending_options]

- **WHEN** a pixel layer has a Stroke and custom blending options and the user clicks a style carrying a Drop Shadow and Multiply/50% with a Blend If range and restricted channel
- **THEN** the layer has the preset's Drop Shadow and Blending Options, and one "Apply Style" history state is added

#### Scenario: Drag applies Blending Options [sty_drag_blending_options]

- **WHEN** the user drops a style carrying Blending Options on a pixel layer's row
- **THEN** the layer takes the style's effects and Blending Options

#### Scenario: Shift-click keeps the target's Blending Options [sty_apply_blending_append]

- **WHEN** a layer at opacity 40% with a Stroke Shift-clicks a style carrying a Drop Shadow and Blending Options
- **THEN** the layer carries both effects and keeps opacity 40% and its other Blending Options

#### Scenario: A style without Blending Options leaves them untouched [sty_apply_effects_only]

- **WHEN** a layer with Multiply and 50% opacity clicks a style carrying only effects
- **THEN** the layer keeps Multiply and 50% opacity

### Requirement: New Style dialog includes effects and Blending Options

The Styles panel's Create New Style and the Layer Style dialog's New Style
button SHALL open the same New Style dialog with Name, Include Layer Effects
and Include Layer Blending Options. Both checkboxes SHALL default on and at
least one SHALL be checked. Create New Style SHALL be available when the active
layer has effects or customized Blending Options.

#### Scenario: New Style defaults and validation [sty_new_style_dialog]

- **WHEN** the New Style dialog opens for a styled layer
- **THEN** both checkboxes are checked, and OK is unavailable for an empty name or with both boxes unchecked

#### Scenario: Save a blending-only style [sty_create_blending_only]

- **WHEN** a layer with effects and customized Blending Options opens New Style, Include Layer Effects is unchecked, Include Layer Blending Options stays checked, and the style is named "Blend Only"
- **THEN** the list ends with "Blend Only", applying it to another layer sets those Blending Options and removes its effects, and the style survives `.asl` save and load

#### Scenario: Save an effects-only style [sty_create_effects_only]

- **WHEN** Include Layer Blending Options is unchecked and a style is saved from a layer with effects and custom Blending Options
- **THEN** applying it to another layer sets the effects and leaves that layer's Blending Options unchanged

#### Scenario: Create New Style for a blend-only layer [sty_create_blend_only_enabled]

- **WHEN** the active layer has no effects but customized Blending Options
- **THEN** Create New Style is available, the New Style dialog disables Include Layer Effects, and a blending-only style can be created

### Requirement: Clear Style resets Blending Options

Clear Style SHALL remove the selected layers' effects and reset their Blending
Options to defaults as one history state.

#### Scenario: Clear Style resets effects and blending [sty_clear_blending_options]

- **WHEN** a styled layer with customized Blending Options is selected and the user clicks Clear Style
- **THEN** the layer has no effects, its Blending Options are at defaults, and one history state is added
