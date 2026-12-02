# ui/quick-fill Specification

## Purpose
Provide direct keyboard access to filling the current target with the foreground or background colour.

## Requirements

### Requirement: Quick fill uses the current colours

Alt+Backspace SHALL fill with the current foreground colour and Ctrl+Backspace SHALL fill with the current background colour, without a dialog. Adding Shift SHALL preserve the existing alpha, leaving fully transparent pixels unchanged. The fill SHALL use Normal mode at full opacity, respect the selection and active target, and follow the existing Fill command's target, lock, colour mode, depth, no-change and history policies. A successful edit SHALL create one undoable Fill state. Quick Mask SHALL take precedence over a layer mask target.

#### Scenario: Foreground and background selection [qf_colours]
- **WHEN** each shortcut is used with distinct current colours and a selection
- **THEN** the selected region takes its corresponding colour, the exterior is unchanged, and one undo restores it

#### Scenario: No selection [qf_whole]
- **WHEN** a shortcut is used without a selection on an editable pixel layer
- **THEN** the fill covers its eligible area and records one Fill state

#### Scenario: Preserve transparency [qf_preserve]
- **WHEN** Shift is added to either shortcut on a layer with opaque, partial and transparent pixels
- **THEN** the existing alpha is retained and fully transparent pixels stay unchanged

#### Scenario: Refused or unchanged target [qf_refusal]
- **WHEN** the shortcut is used with no document, an ineligible or locked target, or no changed pixels
- **THEN** no fill history state is recorded

#### Scenario: Layer mask target [qf_mask]
- **WHEN** a layer mask is the active target and a shortcut is used
- **THEN** the mask receives the selected colour as grayscale, layer pixels remain unchanged, and one undo restores the mask

#### Scenario: Quick Mask target [qf_quick_mask]
- **WHEN** Quick Mask is active, including with a layer mask selected, and a shortcut is used
- **THEN** Quick Mask receives the selected colour as grayscale and undo restores its coverage without altering layer pixels or the layer mask

### Requirement: Existing key owners retain precedence

Editable text fields, active text sessions and tools that own a key SHALL retain their existing handling. Unmodified Delete and Backspace SHALL retain their existing behavior. Shortcuts SHALL work from the workspace when no such owner claims them, without repeating while held.

#### Scenario: Editable field and type session [qf_text]
- **WHEN** a quick-fill chord is pressed in an editable field or active type session
- **THEN** the field or type session retains its existing handling and the document is not filled

#### Scenario: Tool key ownership [qf_tool]
- **WHEN** an active tool claims the Backspace chord
- **THEN** the tool handles it and no fill is recorded

#### Scenario: Workspace and unmodified keys [qf_routing]
- **WHEN** a quick-fill chord is used away from the canvas or unmodified Backspace is used
- **THEN** the chord fills once and the unmodified key keeps its existing Delete behavior

#### Scenario: Held shortcut [qf_repeat]
- **WHEN** a quick-fill chord is held and auto-repeat key events occur
- **THEN** it creates at most one Fill state, and one undo restores a successful fill
