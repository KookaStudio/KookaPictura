# ui/shape-pen-style-picker Specification

## Purpose

The Shape tools' and Pen tools' options-bar style picker, its persistence, and
applying the chosen style preset to newly drawn shape layers.

## Requirements

### Requirement: Options-bar style picker

The Shape tools' options bar and the Pen and Freeform Pen options bars in Shape
mode SHALL show a pop-up style picker over the shared Styles preset list. The
picker SHALL offer No Style as the default followed by one row per Styles preset
in stored order, each showing a rendered thumbnail of the preset and its name.
The picker SHALL be hidden outside Shape mode. The chosen preset SHALL be
stored in the Shape and Pen tool options independently and SHALL survive a
session restart.

#### Scenario: Shape and Pen bars show the picker over the Styles list [sty_pick_surface]

- **WHEN** a Shape tool or the Pen tool is active in Shape mode and the Styles list holds presets
- **THEN** the options bar shows the style picker, its popup lists No Style first and one row per preset in stored order with a non-blank thumbnail and the preset name, and choosing a row stores that preset's native bytes in the tool options and updates the button's icon and tooltip

#### Scenario: The picker follows Shape mode [sty_pick_mode]

- **WHEN** the tool's mode is changed from Shape to Path or Pixels and back to Shape
- **THEN** the style picker is hidden outside Shape mode and visible again in Shape mode

#### Scenario: Shape and Pen keep their chosen styles across a restart [sty_pick_persist]

- **WHEN** the Shape tools choose one style and the Pen tools choose another, and the session is saved and restored
- **THEN** each options group restores its own chosen style preset and the options bar shows it

### Requirement: Apply the chosen style to newly drawn shape layers

When a Shape tool or the Pen or Freeform Pen in Shape mode creates a new shape
layer while a style preset is selected, the new layer SHALL carry that preset's
effects and any patterns it carries, and the creation and the style SHALL be
one history state. With No Style selected the new layer SHALL have no effects.
Path mode, Pixels mode, and path operations that edit an existing shape SHALL
NOT apply the selected style.

#### Scenario: A Shape tool styles the new shape layer [sty_pick_shape_draw]

- **WHEN** a Shape tool in Shape mode with a Drop Shadow style selected draws a new shape
- **THEN** the new shape layer carries the Drop Shadow, one new history state is added with the tool's label, and undoing it removes both the shape and its style

#### Scenario: The Pen in Shape mode styles the new shape layer [sty_pick_pen_draw]

- **WHEN** the Pen in Shape mode with a Drop Shadow style selected closes a path
- **THEN** the new shape layer carries the Drop Shadow as one new "Pen Tool" history state

#### Scenario: No Style leaves the new layer unstyled [sty_pick_no_style]

- **WHEN** No Style is selected and a Shape tool or the Pen in Shape mode draws a new shape
- **THEN** the new shape layer has no effects

#### Scenario: A style carrying a pattern embeds it on the new layer [sty_pick_pattern]

- **WHEN** a style preset whose Pattern Overlay references a pattern it carries is applied to a newly drawn shape layer
- **THEN** the document holds that pattern and the new layer's Pattern Overlay references it
