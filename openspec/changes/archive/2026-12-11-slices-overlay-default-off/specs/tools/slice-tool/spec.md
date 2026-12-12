## MODIFIED Requirements

### Requirement: Slice tool

The Slice tool SHALL add a user slice from a drag of at least 1×1 pixel as one
"Slice" history state; a click SHALL add nothing. While the tool is active the
canvas SHALL show every resolved slice (user slices solid blue, auto slices
dotted grey, each with a numbered badge when it fits) and SHALL re-read them
after every edit or undo. `View > Show > Slices` SHALL be a checkable command,
off by default, persisted in the session, and applied to every canvas. With
another tool active, the same overlay SHALL remain visible while Show > Slices
and `View > Extras` are both on, and SHALL be hidden otherwise; leaving the
Slice tool SHALL NOT hide slices that Show > Slices keeps on.

#### Scenario: Drawing and undoing a slice

- **WHEN** the `crop_group` self-test drags a slice, clicks once, and undoes
- **THEN** the drag adds one "Slice" state and a numbered user slice, the click adds none, and after Undo the overlay shows the single auto slice

#### Scenario: The overlay follows the tool

- **WHEN** a user slice exists, another tool is selected with Show > Slices on, and the Slice tool is left
- **THEN** the slice overlay stays visible with the other tool and leaving the Slice tool does not hide it

#### Scenario: The overlay starts hidden [slice_show_default_off]

- **WHEN** a new document is opened with no stored View state and the Move tool active, then Show > Slices is turned on
- **THEN** the canvas first hides the slice overlay with the Show checkmark cleared, and after the toggle it shows the single auto slice

#### Scenario: Show and Extras hide the overlay [slice_show_off]

- **WHEN** Show > Slices is turned off with another tool active, then turned on, then Extras is turned off
- **THEN** the overlay hides, returns, and hides again with the Show checkmark unchanged

#### Scenario: Show > Slices persists [slice_show_persist]

- **WHEN** Show > Slices is turned off, the session is saved and reloaded, and two documents are open
- **THEN** both canvases keep the overlay hidden with the Show checkmark cleared
