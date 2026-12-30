# ui/layer-style-dialog Specification

## Purpose
The Layer Style dialog: author layer-style effects and their options.

## Requirements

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

### Requirement: Layer Style menu commands

`Copy Layer Style` SHALL be enabled when the current layer has a style and SHALL
copy it to an app-wide style clipboard; `Paste Layer Style` SHALL be enabled
with a copied style and a selection, and SHALL record "Paste Layer Style";
`Clear Layer Style` and `Scale Effects` (a 1–1000 % prompt) SHALL be enabled
when a selected layer has a style and SHALL record "Clear Layer Style" / "Scale
Effects"; `Hide All Effects` / `Show All Effects` SHALL be enabled when some
layer's effects are shown / hidden and SHALL record their own names.
`Global Light…` SHALL be enabled whenever a document is open and SHALL open the
Global Light dialog. `Create Layers` SHALL be enabled when the current layer has
a renderable style and SHALL record one "Create Layers" state. `Rasterize Layer
Style` SHALL be enabled when the current layer's style can be baked (a raster
pixel layer with at least one enabled and present effect, effects not hidden by
the master switch, no customized Blend If or knockout, and no clipped run above),
and SHALL record one "Rasterize Layer Style" state.

#### Scenario: Copy, paste, clear, hide and show

- **WHEN** a red overlay is put on one square, effects are hidden and shown, the style is copied and pasted onto a second square, and the first square's style is cleared and then undone
- **THEN** the overlay disappears and returns, the second square turns red, the first turns white then red again on undo, and each command records its named state

#### Scenario: Global Light and Create Layers are live commands [lsd_menu_global_create]

- **WHEN** a styled layer is current and Global Light… then Create Layers are chosen
- **THEN** the Global Light dialog opens, and Create Layers records one "Create Layers" state and leaves the base layer without a style

#### Scenario: Rasterize Layer Style is enabled only when it can bake [lsd_menu_rasterize]

- **WHEN** the current layer has a renderable style and then only disabled effects
- **THEN** Rasterize Layer Style is enabled in the first case and disabled in the second

### Requirement: Shadow distance and position

The Drop Shadow and Inner Shadow `Distance` controls SHALL range 0–30000 px on
an exponential slider, `v = a·(e^(k·t) − 1)` over the slider fraction `t`, with
61 px at the midpoint and 30000 px at the end; the number field SHALL stay in
step with the slider. While the dialog shows the Drop Shadow or Inner Shadow
page, a left drag on the canvas SHALL move that shadow: the shadow's offset at
the press plus the drag (in image pixels) SHALL set `Distance` and `Angle`
(the light comes from the opposite direction), and the page's controls SHALL
follow. Other pages SHALL take no canvas drag.

#### Scenario: The distance slider is exponential

- **WHEN** the Inner Shadow Distance slider is set to its midpoint
- **THEN** the field and the effect read 61 px, the field's maximum is 30000, and the slider's end is 30000 px

#### Scenario: Dragging on the canvas moves the shadow

- **WHEN** the Drop Shadow page is open and the canvas is dragged straight down by 10 image pixels from a zero offset
- **THEN** the Angle reads 90° and the Distance about 10 px, and on the Satin page the same drag is refused

### Requirement: Canvas zoom keys behind any dialog

While a dialog runs under the shared dialog runner, `Ctrl++` (also `Ctrl+=`,
`Ctrl+Shift+=`), `Ctrl+-`, `Ctrl+0` and `Ctrl+1` SHALL run View ▸ Zoom In,
Zoom Out, Fit On Screen and 100 % on the canvas behind it, unless the dialog's
own shortcuts take the key (a filter preview's zoom keys still zoom the
preview). The Layer Style dialog SHALL run under the shared runner, so the
canvas also takes the wheel and a middle-button pan while it is open.

#### Scenario: Ctrl+= zooms the canvas behind the Layer Style dialog

- **WHEN** the Layer Style dialog runs and Ctrl+= is pressed in it
- **THEN** the canvas zoom increases

### Requirement: Group Blending Options

The Layer Style dialog SHALL open for a group when the row menu's Blending
Options… is chosen. It SHALL open on the Blending Options page. The ten effect
rows SHALL remain visible but disabled, with a not-implemented tooltip, until the
compositor renders group effects.

#### Scenario: A group opens Blending Options only

- **WHEN** Blending Options… is chosen for a group
- **THEN** the dialog opens on page 0 and every effect row is disabled

### Requirement: Global Light dialog

`Layer ▸ Layer Style ▸ Global Light…` SHALL open a dialog holding the document's
master **Angle** (0–359 degrees) and **Altitude** (0–90 degrees), initialised
from the document's current global light. Accepting the dialog SHALL apply both
values to the document, recomposite the canvas, and record exactly one "Global
Light" history state when either value changed; accepting with unchanged values
or cancelling SHALL record nothing. The dialog SHALL refuse no document: it is
enabled whenever a document is open.

#### Scenario: The dialog changes the document light [lsd_global_dialog]

- **WHEN** the Global Light dialog is opened with angle 30 and altitude 30, set to angle 90 and altitude 45, and accepted
- **THEN** the document reads 90/45, every effect with Use Global Light renders from it, and exactly one "Global Light" state is recorded

#### Scenario: Cancelling drops the edit [lsd_global_cancel]

- **WHEN** the Global Light dialog is opened, its angle is changed, and it is cancelled
- **THEN** the document keeps its previous light and no history state is added

### Requirement: Use Global Light in the effect pages

While an effect page's **Use Global Light** checkbox is checked, that page's
Angle control SHALL be disabled and SHALL show the document's global angle; on
the Bevel & Emboss page the Altitude control SHALL likewise show the global
altitude. Unchecking the checkbox SHALL restore the effect's stored local value
and re-enable the control. The stored local value SHALL NOT be overwritten while
the global light is on.

#### Scenario: The angle field follows the global light [lsd_global_page]

- **WHEN** Drop Shadow's Use Global Light is checked and the document's global angle is 90
- **THEN** the Drop Shadow page's Angle field reads 90 and is disabled, and unchecking it restores the effect's stored angle and enables the field

#### Scenario: The bevel altitude field follows the global light [lsd_global_altitude]

- **WHEN** Bevel & Emboss's Use Global Light is checked and the document's global altitude is 60
- **THEN** the bevel Altitude field reads 60 and is disabled, and unchecking it restores the effect's stored altitude and enables the field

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

### Requirement: Copy Layer Style captures a channel-only style

`Copy Layer Style` SHALL be enabled when the current layer carries a channel
restriction even without an `lfx2`/`lrFX` effect block, and pasting the copied
style SHALL carry that restriction. `Clear Layer Style` SHALL keep its
effect-block predicate.

#### Scenario: A channel-only style is copyable [dialog-copy-channel-only]

- **WHEN** a layer's only style is an Include restriction
- **THEN** Copy Layer Style is enabled, pasting it carries the restriction, and Clear Layer Style remains disabled

### Requirement: Repeatable effect groups

On supported styles the dialog SHALL let users add and independently edit additional Stroke, Inner Shadow, Color Overlay, Gradient Overlay, and Drop Shadow effects. Move commands SHALL stop at the selected type's boundaries, and deletion SHALL remove only the selected instance, including when it is the original singleton. Compositing SHALL follow the order within each type. The footer effects menu SHALL expose effect visibility without discarding effect settings. All instances SHALL participate in scaling, global light, bounds, cache invalidation, rasterization and Create Layers as applicable.

A style with a repeated type SHALL be saved as Photoshop CC's `lmfx` block, each repeatable type present as its `*Multi` list, and a style without one as `lfx2`; the two SHALL never both be written. An imported `lmfx` block SHALL be read, rendered and editable like an authored style, taking precedence over an `lfx2` beside it, and an `lfx2` carrying Pictura's earlier instance lists SHALL still read. Repeat authoring SHALL be visibly unavailable on a legacy-only `lrFX` style or an effects block that does not parse, and opening and cancelling SHALL leave those blocks byte-for-byte intact. Pictura SHALL preserve its authored instances through PSD and PSB save and reopen and SHALL save a compatibility composite that includes them.

#### Scenario: Same-type edit and ordering [style-repeat-edit]
- **WHEN** an extra Color Overlay is added, edited, reordered across the original, hidden using the footer menu, shown and deleted, and the original is moved or deleted
- **THEN** preview, row state and compositing reflect each operation independently and other effect kinds remain unaffected

#### Scenario: Existing styles and save round trip [style-repeat-save]
- **WHEN** each of the five singleton effect families gains an independently edited repeat and the document is saved and reopened as PSD and PSB
- **THEN** the ordered instances remain editable in Pictura and the saved compatibility composite includes their appearance

#### Scenario: Legacy and opaque lists are preserved [style-repeat-opaque]
- **WHEN** a legacy-only `lrFX` style or an effects block that does not parse is opened in the dialog and cancelled
- **THEN** repeat authoring is visibly unavailable and the original block remains byte-for-byte unchanged

#### Scenario: Repeats participate in rendering paths [style-repeat-paths]
- **WHEN** repeated effects are scaled, use global light, affect bounds, are edited after caching, or are materialized by rasterizing or Create Layers
- **THEN** every applicable instance participates and the resulting appearance agrees with the composited style

#### Scenario: A repeated type writes lmfx [style-repeat-lmfx-write]
- **WHEN** a second Inner Shadow is added to a style that also has a Drop Shadow, and later deleted
- **THEN** the layer carries only an `lmfx` block whose `innerShadowMulti` holds two entries and `dropShadowMulti` one, and after the deletion only the original `lfx2` bytes

#### Scenario: Imported lmfx is read, rendered and edited [style-repeat-lmfx-read]
- **WHEN** a layer carries Photoshop CC's `lmfx` with two strokes beside a stale `lfx2`, and a stroke instance is edited
- **THEN** both strokes are listed, read and rendered, repeat authoring is available, and the edit leaves a single `lmfx` block

#### Scenario: Earlier Pictura instance lists still read [style-repeat-pictura-lists]
- **WHEN** an `lfx2` carries a Pictura instance list and one of its instances is edited
- **THEN** every instance reads and renders, and the edited style is saved as `lmfx` without the Pictura list

#### Scenario: Other applications see every instance [style-repeat-interchange]
- **WHEN** a style with two Inner Shadows is saved as PSD and opened with psd-tools
- **THEN** psd-tools lists both Inner Shadows with their own opacities

#### Scenario: Style commands carry lmfx [style-repeat-commands]
- **WHEN** an `lmfx` style is copied and pasted onto another layer, cleared, or its shape stroke is replaced or removed
- **THEN** the pasted layer has every instance, clearing leaves no effects block, and the shape stroke edits only the first Stroke instance, promoting the next on removal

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

### Requirement: Numeric slider track seeking

The Layer Style dialog's linear and exponential numeric sliders SHALL seek immediately on a left press on the track outside the handle, then follow the pointer until the matching release. Track input SHALL use the current Qt style's handle travel, orientation and inversion, and SHALL quantize and clamp to the existing slider range. Direct handle drags, keyboard and wheel input SHALL retain native behavior. The slider SHALL use its existing number-field and preview bindings. Blend If handles are outside this requirement.

#### Scenario: Track press and held move seek the live value [style-slider-seek]

- **WHEN** the user presses on an opacity track away from the handle, moves while held, and then releases
- **THEN** the handle, number field and live preview follow the quantized position from press onward, movement after release does not edit the value, and Cancel restores the opening style and history

#### Scenario: Distance seeks on its existing scale [style-slider-distance]

- **WHEN** the user presses and drags on the shadow Distance track and then edits the numeric field
- **THEN** the slider clamps at its travel limits, the numeric field follows the existing exponential mapping, and the field can still move the slider

#### Scenario: Native handle offset and track direction [style-slider-native]

- **WHEN** the user starts on an off-center point of an opted-in slider handle or seeks on a vertical or reversed slider track
- **THEN** a handle press leaves its value unchanged and the drag preserves its grab offset, while track seeks follow the active style's direction

### Requirement: Effect list control bar

The dialog SHALL show, under the effect list, an icon bar with an `fx` menu button, an add-instance button, move-up and move-down buttons and a trash button, each with a tooltip; it SHALL not be shown for a group. The `fx` menu SHALL list the Show Effects master toggle and one toggle per effect row, then `Show All Effects`, `Delete Hidden Effects` and `Reset to Default List`. `Show All Effects` SHALL switch the master switch and every effect instance the style carries on. `Delete Hidden Effects` SHALL remove every effect instance that is off. `Reset to Default List` SHALL remove the second and later instances of a type that are off. Each list command SHALL be disabled when it would change nothing, and SHALL leave a legacy-only or unparsed effects block untouched. The move buttons SHALL never move an instance into another effect type. Every list command SHALL be a staged edit that OK commits in one "Layer Style" state and Cancel drops.

#### Scenario: Show All Effects turns every effect on [style-bar-show-all]
- **WHEN** a style with a Color Overlay and a Drop Shadow, both switched off, and its master switch off is opened and `Show All Effects` is chosen
- **THEN** both effects and the master switch are on and the canvas shows the overlay

#### Scenario: Delete Hidden Effects removes only the off instances [style-bar-delete-hidden]
- **WHEN** a style with two Color Overlays, the first off and the second on, and an off Drop Shadow has `Delete Hidden Effects` chosen
- **THEN** one Color Overlay remains, holding the second instance's settings, and no Drop Shadow remains

#### Scenario: Reset to Default List drops off extras [style-bar-reset-list]
- **WHEN** a style with three Strokes, the second off, has `Reset to Default List` chosen
- **THEN** the first and third Strokes remain, in that order, and the menu entry is then disabled

#### Scenario: Commands that change nothing are disabled [style-bar-enablement]
- **WHEN** the fx menu opens on a style whose effects are all on, with no extra instances
- **THEN** `Show All Effects`, `Delete Hidden Effects` and `Reset to Default List` are disabled

#### Scenario: Unparsed blocks stay untouched [style-bar-opaque]
- **WHEN** a list command runs on a legacy-only `lrFX` style
- **THEN** it reports no change and the block stays byte-for-byte the same

#### Scenario: Moves stay inside the effect type [style-bar-reorder-guard]
- **WHEN** the first instance of a repeated Color Overlay is selected, or the last one
- **THEN** move up, or move down respectively, is disabled, and a singleton effect's row enables neither

#### Scenario: The bar is icon-only with tooltips [style-bar-icons]
- **WHEN** the dialog opens on a pixel layer
- **THEN** the fx, add, up, down and trash buttons carry an icon and a tooltip and no text

#### Scenario: Effect names show as written [style-bar-menu-names]
- **WHEN** the fx menu opens
- **THEN** its Bevel & Emboss entry reads "Bevel & Emboss", with the ampersand shown and not taken as a mnemonic

#### Scenario: A removed selection stays on its effect type [style-bar-selection-fallback]
- **WHEN** the selected Stroke 3 is off and `Reset to Default List` removes it
- **THEN** the first Stroke row becomes the selected row and page

### Requirement: Effect defaults

Each effect page SHALL offer `Make Default` and `Reset to Default`; the other pages SHALL not. `Make Default` SHALL store the current instance's settings as the default for that effect type, kept across sessions. An effect the style does not yet carry SHALL start at the stored default when it is switched on (its row checkbox, its Layer Style menu entry, or the fx menu) or when its first instance is added; a further instance SHALL copy the selected one. `Reset to Default` SHALL set the current instance's settings to the stored default, or to CS6's factory default when none is stored, as a staged edit that OK commits and Cancel drops; on the page of an effect the style does not carry it SHALL change nothing. Contour shapes, inner gradient stops and the pattern are not part of a default.

#### Scenario: A stored default is restored [style-defaults-roundtrip]
- **WHEN** a Drop Shadow's size is set to 40 and Make Default is pressed, then the size is set to 2 and Reset to Default is pressed
- **THEN** the size is 40 and the page's control shows 40

#### Scenario: Factory defaults without a stored default [style-defaults-factory]
- **WHEN** no default is stored for Color Overlay, its opacity is 30, and Reset to Default is pressed
- **THEN** the opacity is 100 and the colour is red

#### Scenario: Defaults survive a new dialog [style-defaults-persist]
- **WHEN** a default is made in one dialog, the dialog is closed, and Reset to Default is pressed in a new one
- **THEN** the stored value is applied

#### Scenario: New effects start at the stored default [style-defaults-seed]
- **WHEN** defaults are stored for Drop Shadow, Color Overlay and Stroke, and the dialog opens on Drop Shadow from its menu entry, Color Overlay's checkbox is ticked, and Stroke's first instance is added
- **THEN** each starts at its stored values, a second Stroke copies the selected one, and an existing effect switched off and on keeps its own values

#### Scenario: Reset leaves an absent effect absent [style-defaults-absent-reset]
- **WHEN** a Drop Shadow default is stored and Reset to Default is pressed on the Drop Shadow page of a layer without one
- **THEN** the layer still has no Drop Shadow and no effects block

#### Scenario: Only effect pages show the buttons [style-defaults-pages]
- **WHEN** Blending Options, Styles, or the Bevel Contour subpage is current
- **THEN** Make Default and Reset to Default are hidden, and they show on the Drop Shadow page

### Requirement: New Style dialog and Styles page Blending Options

The Layer Style dialog's New Style command SHALL open the shared New Style
dialog with Include Layer Effects and Include Layer Blending Options, both
defaulting on. Applying a style preset from the dialog's Styles page SHALL use
the same path as the Styles panel and apply the preset's Blending Options when
it carries them.

#### Scenario: New Style dialog checkboxes from the Layer Style dialog [style_new_style_dialog]

- **WHEN** the user opens New Style from the Layer Style dialog and unchecks Include Layer Blending Options
- **THEN** the saved style carries the effects only and leaves another layer's Blending Options unchanged when applied

#### Scenario: Styles page applies Blending Options [style_preset_blend_options]

- **WHEN** the user applies from the Styles page a preset carrying a Drop Shadow and Multiply/50%
- **THEN** the staged layer takes the Drop Shadow and Blending Options, OK commits one history state, and Cancel restores the opening style and Blending Options

### Requirement: Position and reset style patterns

The dialog SHALL allow canvas dragging and Snap To Origin on Pattern Overlay and enabled Bevel Texture. Reset SHALL clear both offsets relative to the existing linked layer or unlinked document anchor and preserve other style settings.

#### Scenario: Reset a moved overlay [overlay-origin]
- **WHEN** the user drags a Pattern Overlay then clicks Snap To Origin
- **THEN** the overlay returns to its anchor with its scale and link unchanged

#### Scenario: Reset bevel relief [texture-origin]
- **WHEN** the user enables Texture, moves the pattern and clicks Snap To Origin
- **THEN** the relief returns to its anchor without changing its depth or link and Cancel restores the prior offset
