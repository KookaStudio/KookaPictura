## ADDED Requirements

### Requirement: Repeatable effect groups

On supported styles the dialog SHALL let users add and independently edit additional Stroke, Inner Shadow, Color Overlay, Gradient Overlay, and Drop Shadow effects. Move commands SHALL stop at the selected type's boundaries, and deletion SHALL remove only the selected instance, including when it is the original singleton. Compositing SHALL follow the order within each type. The footer effects menu SHALL expose effect visibility without discarding effect settings. All instances SHALL participate in scaling, global light, bounds, cache invalidation, rasterization and Create Layers as applicable.

Repeat authoring SHALL be visibly unavailable on a legacy-only `lrFX` style or a style with an opaque imported `lmfx` multi-effect block; opening and cancelling SHALL leave those blocks byte-for-byte intact. Pictura SHALL preserve its authored instances through PSD and PSB save and reopen and SHALL save a compatibility composite that includes them. Pictura-owned repeated effects do not claim Adobe multi-effect interchange or editable appearance in other applications.

#### Scenario: Same-type edit and ordering [style-repeat-edit]
- **WHEN** an extra Color Overlay is added, edited, reordered across the original, hidden using the footer menu, shown and deleted, and the original is moved or deleted
- **THEN** preview, row state and compositing reflect each operation independently and other effect kinds remain unaffected

#### Scenario: Existing styles and save round trip [style-repeat-save]
- **WHEN** each of the five singleton effect families gains an independently edited repeat and the document is saved and reopened as PSD and PSB
- **THEN** the ordered instances remain editable in Pictura and the saved compatibility composite includes their appearance

#### Scenario: Legacy and opaque lists are preserved [style-repeat-opaque]
- **WHEN** a legacy-only style or an opaque imported multi-effect list is opened in the dialog and cancelled
- **THEN** repeat authoring is visibly unavailable and the original blocks remain byte-for-byte unchanged

#### Scenario: Repeats participate in rendering paths [style-repeat-paths]
- **WHEN** repeated effects are scaled, use global light, affect bounds, are edited after caching, or are materialized by rasterizing or Create Layers
- **THEN** every applicable instance participates and the resulting appearance agrees with the composited style

### Requirement: Style preset and preview workflow

The dialog SHALL offer a Styles page for applying presets and a New Style command to save the current staged effect settings to the Styles library. Preview off SHALL show the opening appearance while preserving staged values. OK SHALL commit changed staged values in one history state and Cancel SHALL restore the opening appearance and style. An unchanged visit SHALL record no history state.

#### Scenario: Preview off, commit and cancel [style-staged-preview]
- **WHEN** the user edits with Preview off and then enables it or presses OK
- **THEN** staged edits become visible, OK records one undoable state, and cancelling another visit restores the opening values

#### Scenario: Named style reuse [style-preset-save]
- **WHEN** a named style is saved from the dialog and selected from Styles
- **THEN** the enabled effects and their settings, including repetitions, are restored

### Requirement: Bevel texture subpage

The dialog SHALL expose Texture as a Bevel & Emboss subpage. The Texture controls SHALL choose a built-in relief pattern, scale, depth and inversion. Texture SHALL affect the rendered bevel while enabled and preserve its adjustable values through save and reopen.

#### Scenario: Texture modifies bevel relief [style-bevel-texture]
- **WHEN** a visible bevel has Texture enabled and its controls are changed
- **THEN** the canvas shows the adjusted relief, and the choices survive the native style and PSD round trip

## MODIFIED Requirements

### Requirement: Layer Style dialog

`Layer ▸ Layer Style ▸ Blending Options…` and each effect entry (`Drop
Shadow…` … `Stroke…`) SHALL open a Layer Style dialog on the Layers panel's
current layer when it can carry a style. The dialog SHALL list Blending Options
then the ten effect families in CS6's order (Bevel & Emboss, Stroke, Inner Shadow,
Inner Glow, Satin, Color Overlay, Gradient Overlay, Pattern Overlay, Outer
Glow, Drop Shadow), each effect with a checkbox reflecting `<effect>.on`, and
SHALL show one settings page per row. Opening from an effect entry SHALL show
that page and switch the effect on. With Preview enabled, controls SHALL write their values live and
recomposite without a history state; with Preview disabled, they SHALL edit the
staged style while the opening appearance remains on the canvas. The nested
contour editor and gradient editor SHALL apply their value to the staged style when
accepted; their own Cancel SHALL leave the style as it was before the editor
opened. OK SHALL record one "Layer Style" state when anything changed and none
otherwise; Cancel, Escape and the close box SHALL drop every live or applied
edit. The Pattern Overlay page SHALL offer the built-in patterns in a Pattern
menu. A group SHALL open on Blending Options; its effect rows SHALL be visible
but disabled until the compositor renders group effects.

#### Scenario: Opening on an effect and cancelling

- **WHEN** Preview is enabled and the dialog opens on Color Overlay over a white square on white, Opacity is set to 0, and the dialog is cancelled
- **THEN** the Color Overlay row is current and checked, the square shows red until Opacity reaches 0, and after Cancel the layer has no style and the history count is unchanged

#### Scenario: Pattern Overlay picks a built-in pattern

- **WHEN** Preview is enabled and the dialog opens on Pattern Overlay over a white square and the Pattern menu is set to its second entry
- **THEN** the row is checked, the menu lists the eight patterns starting with Checkerboard, the checkerboard shows on the square, and the overlay then reads pattern 1

#### Scenario: OK records one state

- **WHEN** the dialog opens on Stroke, Size is set to 4 then 2, and OK is pressed, and an idle dialog is then accepted
- **THEN** exactly one "Layer Style" state is added, a 2 px black stroke shows outside the square, and the idle dialog adds none

### Requirement: Bevel contour controls

The Bevel & Emboss page SHALL show a Gloss Contour control with its
Anti-aliased box, and a Contour subpage SHALL show a checkbox, a contour control, a
Range control (1–100 %) and an Anti-aliased box, in CS6's order. The contour
control SHALL show the current curve and open the nested contour editor with a
small preset list and a draggable custom curve; the editor's value SHALL apply
when it is accepted. Turning the subpage's checkbox off SHALL disable its
other controls. Edits SHALL recompose live without a history state only while
Preview is enabled; otherwise they SHALL remain staged; OK SHALL record one "Layer
Style" state and Cancel, Escape and the close box SHALL drop the edits. For a group, effect rows SHALL remain disabled and the Contour and Texture subpages SHALL be omitted.

#### Scenario: A preset contour changes the canvas and Cancel drops it [dialog-contour-editor]

- **WHEN** Preview is enabled and the Layer Style dialog is open on Bevel & Emboss over a beveled square, a bent contour is picked in the contour editor and accepted, and the Layer Style dialog is then cancelled
- **THEN** the square's bevel shows the bent contour before Cancel and returns to its opening appearance after Cancel, with no history state added

#### Scenario: The gloss contour control writes the effect [dialog-gloss-contour]

- **WHEN** Preview is enabled and the Gloss Contour control is set to a bent curve and the contour editor is accepted
- **THEN** the bevel's gloss contour reads the same points and the canvas shading differs from the linear contour

#### Scenario: The contour checkbox gates the sub-controls [dialog-contour-gate]

- **WHEN** Preview is enabled and the Contour checkbox is unchecked
- **THEN** the contour, Range and Anti-aliased controls are disabled and the bevel renders as if the edge contour were off

### Requirement: Gradient Overlay gradient editor

The Gradient Overlay page SHALL replace the two colour swatches with one
gradient control showing the effect's gradient. Opening it SHALL show the shared
Gradient Editor in a solid-only form: the Noise type and the Smoothness control
SHALL be unavailable, stop locations SHALL stay strictly rising, and the colours
SHALL be opaque. Accepting the editor SHALL write the staged stop list and recomposite only while Preview is enabled;
cancelling it SHALL leave the effect's gradient unchanged. The page's Reverse,
Style, Align With Layer, Angle, Scale and Dither controls SHALL keep their
current behaviour.

#### Scenario: The editor writes the overlay's stops [dialog-gradient-editor]

- **WHEN** Preview is enabled and the Gradient Overlay page opens, its gradient editor is set to three colour stops, and it is accepted
- **THEN** the swatch shows the new gradient, the effect's stops read the new list, and the canvas recomposites

#### Scenario: Cancelling the editor keeps the gradient [dialog-gradient-cancel]

- **WHEN** the gradient editor is opened and cancelled after changing a stop
- **THEN** the effect's gradient is unchanged

#### Scenario: Stop locations stay strictly rising [dialog-gradient-strict]

- **WHEN** two stops are dragged onto the same location
- **THEN** the editor keeps their locations strictly rising and the accepted list is valid

#### Scenario: The editor is solid-only [dialog-gradient-simple]

- **WHEN** the Gradient Overlay gradient editor opens
- **THEN** its type is Solid, the Noise type and Smoothness control are unavailable, and only a solid gradient can be accepted

#### Scenario: A transparent preset is made opaque [dialog-gradient-opaque]

- **WHEN** the editor's Foreground to Transparent preset is accepted
- **THEN** the effect's stops are written opaque and the swatch matches the written gradient

### Requirement: Channels Include checkboxes

On an RGB document the Blending Options page SHALL show one "Include" checkbox
per working colour plane, checked when the channel is included, after Knockout
and before the group toggles. A document in another colour mode SHALL show no
Include checkboxes in this change. Toggling a checkbox SHALL write that
channel's staged `blending.includeN` restriction and recompose when Preview is enabled, and
SHALL work for a group as well as a layer. OK SHALL record the changes in the
single "Layer Style" state and Cancel SHALL drop them.

#### Scenario: Unchecking a channel changes the composite and Cancel restores it [dialog-channel-include]

- **WHEN** Preview is enabled and the Blending Options page opens on a coloured layer over a differently coloured backdrop, the second channel is unchecked, and the dialog is cancelled
- **THEN** the composite loses that channel's contribution while the dialog is open and returns to its opening appearance after Cancel, with no history state added

#### Scenario: Only RGB shows the channel row [dialog-channel-modes]

- **WHEN** the Blending Options page opens on an RGB, a grayscale and a CMYK document
- **THEN** the RGB dialog shows three Include checkboxes and the grayscale and CMYK dialogs show none
