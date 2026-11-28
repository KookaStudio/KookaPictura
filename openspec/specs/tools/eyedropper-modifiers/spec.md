# tools/eyedropper-modifiers Specification

## Purpose

Eyedropper modifier gestures select the colour destination and provide temporary sampling from eligible painting tools.

## Requirements

### Requirement: Eyedropper colour destination

The Eyedropper SHALL sample the foreground by default and the background when Alt is held at press. The destination SHALL remain fixed for a held drag, which SHALL sample continuously using the current Eyedropper size and scope. Sampling SHALL leave the other colour and document history unchanged.

#### Scenario: Alt samples background [eye_background]
- **WHEN** the Eyedropper Alt-drags across differently coloured pixels
- **THEN** the background follows the sampled colours, the foreground is unchanged, and no history state is added

#### Scenario: Plain sampling remains foreground [eye_foreground]
- **WHEN** the Eyedropper drags without modifiers
- **THEN** the foreground follows the sampled colours and the background is unchanged

### Requirement: Temporary Eyedropper for painting tools

Alt-press with Brush, Pencil, Color Replacement, Pattern Stamp, History Brush or Art History Brush SHALL start a temporary foreground Eyedropper gesture using the Eyedropper's sample size and scope. The gesture SHALL sample continuously until mouse release, even if Alt is released first, leave the selected tool and its options unchanged, create no stroke or history state, and keep the temporary cursor until mouse release. After mouse release, the cursor SHALL reflect the current modifiers. A gesture already in progress SHALL retain its owner. Existing Alt gestures for Clone Stamp, Healing Brush, Eraser and Mixer Brush SHALL remain available. Temporary sampling SHALL also work in Quick Mask for all six eligible tools, using the same document sampling as the Eyedropper and leaving the mask unchanged.

#### Scenario: Temporary sampling uses Eyedropper settings [eye_temporary]
- **WHEN** each eligible tool Alt-drags over an image with non-default Eyedropper sampling settings
- **THEN** the foreground follows the scoped samples, the selected tool and options remain unchanged, and no stroke or history state is created

#### Scenario: Temporary cursor and gesture restore [eye_restore]
- **WHEN** Alt is released while the mouse remains held during temporary sampling
- **THEN** sampling and the temporary cursor continue until mouse release without starting a stroke, after which the normal cursor and subsequent stroke behavior are restored

#### Scenario: Cancel temporary sampling [eye_cancel]
- **WHEN** the temporary sampling session is cancelled
- **THEN** the selected tool's cursor and subsequent normal stroke behavior are restored

#### Scenario: Temporary sampling in Quick Mask [eye_quick_mask]
- **WHEN** each eligible tool Alt-drags in Quick Mask
- **THEN** the foreground follows the same scoped document samples as the Eyedropper, while the mask, selected tool, and history remain unchanged

#### Scenario: Existing Alt gestures remain [eye_reserved]
- **WHEN** Alt is used with Clone Stamp, Healing Brush, Eraser or Mixer Brush
- **THEN** the tool's existing source, history, or reservoir gesture operates instead of temporary foreground sampling

#### Scenario: Mid-stroke Alt does not steal the stroke [eye_stroke]
- **WHEN** Alt is pressed after a painting stroke begins
- **THEN** the stroke retains its ownership through release and no temporary sampling starts

### Requirement: Temporary Eyedropper suppresses the paint outline

When an eligible painting tool's temporary Eyedropper owns the pointer on Alt hover or a sampling press, the brush outline SHALL be hidden. The outline SHALL remain hidden for the held sampling gesture even after Alt release, until the initiating left button releases or the gesture is cancelled. A non-left button release while the left button remains held SHALL NOT end that gesture. On ending the override, the current tool's ordinary outline SHALL return if the pointer is over the canvas and the tool normally displays one; otherwise it SHALL remain cleared. Focus loss SHALL cancel temporary sampling ownership so later pointer motion cannot sample without a new press. Pointer leave SHALL clear the outline but retain a captured left-button sampling gesture through re-entry until left release or cancellation. Focus loss, pointer leave, canvas or document switch, cancellation, and tool switch SHALL NOT leave a stale outline. An existing paint stroke and tools whose Alt is reserved SHALL retain their normal ownership and outline behavior.

#### Scenario: Eligible hover and release [eso_hover]
- **WHEN** Alt is pressed and released over the canvas with an eligible painting tool idle
- **THEN** the outline hides while the temporary Eyedropper owns hover and returns on release of Alt

#### Scenario: Held sample survives modifier and other button release [eso_held]
- **WHEN** an eligible Alt-sampling drag continues after Alt and a non-left button are released while left remains held
- **THEN** sampling continues and the outline stays hidden until the left button is released

#### Scenario: Focus loss cancels sampling [eso_focus]
- **WHEN** focus is lost during temporary sampling before the left button is released
- **THEN** sampling ownership is cancelled, later pointer motion does not sample, and a subsequent normal press starts the selected tool's ordinary gesture

#### Scenario: Captured sampling leaves and re-enters [eso_leave]
- **WHEN** the pointer leaves and re-enters the canvas during a captured temporary sampling drag with the left button held
- **THEN** the outline is cleared outside, sampling ownership remains until left release or cancellation, and sampling continues after re-entry

#### Scenario: Lifecycle clears stale outline [eso_lifecycle]
- **WHEN** focus is lost, the pointer leaves, the canvas or document changes, or the gesture is cancelled or tool changes during temporary sampling
- **THEN** no stale outline remains and ordinary outline behavior resumes only for an eligible current pointer and tool

#### Scenario: Existing gesture owns outline [eso_reserved]
- **WHEN** Alt is used by a reserved tool or pressed after a paint stroke starts
- **THEN** its existing gesture and outline behavior remain in effect
