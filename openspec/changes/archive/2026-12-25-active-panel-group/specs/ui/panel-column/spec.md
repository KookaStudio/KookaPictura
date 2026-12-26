## ADDED Requirements

### Requirement: Menu placement of hidden workspace panels

A Window or Type menu request to show a hidden workspace panel SHALL select it in the last active group of the active column, preserving other tabs. The system SHALL use its existing group if there is no live active group or the panel is already visible. Workspace save and restore SHALL preserve the resulting membership.

#### Scenario: Docked target
- **WHEN** the user activates a docked group and hides and reopens another group's panel from the menu
- **THEN** the panel leaves its old group and becomes the selected tab alongside the target's existing tabs

#### Scenario: Existing placement
- **WHEN** a panel is shown without a prior activation or an already visible panel is shown again after another group was activated
- **THEN** the panel is selected in its existing group

#### Scenario: Rail target
- **WHEN** the user opens a group from the icon rail and shows another group's hidden panel from the menu
- **THEN** the flyout selects the new tab and the rail reflects its placement

#### Scenario: Floating target
- **WHEN** the user activates a floating group and shows another group's hidden panel
- **THEN** the floating group hosts and selects that panel

#### Scenario: Workspace round trip
- **WHEN** a layout is saved and restored after a menu opening moved a panel between columns
- **THEN** the panel remains in the destination group and column
