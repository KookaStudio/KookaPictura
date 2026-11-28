# Spec Delta

## ADDED Requirements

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
