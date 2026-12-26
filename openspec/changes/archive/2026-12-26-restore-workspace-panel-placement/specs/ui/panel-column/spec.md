## MODIFIED Requirements

### Requirement: Default panel groups

A fresh session SHALL use the Essentials factory groups, including the hidden tabs of each group. Registered panels outside the visible defaults SHALL remain accessible through the Window menu.

#### Scenario: Default groups match CS6 Essentials [m41_groups]
- **WHEN** a fresh session starts
- **THEN** the panel columns use the Essentials arrangement

#### Scenario: A folded panel stays reachable [m41_groups]
- **WHEN** Navigator is opened for the first time in Essentials
- **THEN** it opens from its rail group with Histogram and Info

### Requirement: Menu placement of hidden workspace panels

Window and Type SHALL select visible panels in place and restore hidden panels in their previous group and tab slot. Workspace defaults SHALL take precedence over the last active group. Only an unassigned panel lacking both SHALL use the active group, falling back to its registered location without an active group. Workspace layout and session storage SHALL preserve reopening information.

#### Scenario: Existing placement
- **WHEN** another group is active and a visible or individually hidden panel is requested
- **THEN** it becomes current at its existing position without moving siblings

#### Scenario: Group close
- **WHEN** any previously visible member of a closed group is opened
- **THEN** the formerly visible tabs return together in order with the requested tab selected and individually hidden tabs still hidden

#### Scenario: Removed rail
- **WHEN** closing a group removes its column and the layout is saved and restored
- **THEN** reopening restores the original column slot and presentation with an attached flyout for an icon rail

#### Scenario: Floating group
- **WHEN** a closed floating group is reopened after a layout reload
- **THEN** its members return to a floating overlay at the remembered geometry within screen bounds

#### Scenario: Unassigned fallback
- **WHEN** an unassigned panel with no default is requested after an explicit activation
- **THEN** it joins that group and retains this placement through a workspace round trip

#### Scenario: Empty primary
- **WHEN** the last visible primary tab closes and the workspace is reloaded or panel chrome toggled
- **THEN** the primary pane stays hidden until a panel is shown

#### Scenario: Workspace isolation
- **WHEN** the user switches away and back and then resets a built-in workspace
- **THEN** the saved placement returns on switching back and reset restores the factory placement

#### Scenario: Docked target
- **WHEN** an unassigned panel without a workspace default is requested after a docked group is activated
- **THEN** the panel joins the docked group and becomes current there

#### Scenario: Rail target
- **WHEN** an unassigned panel without a workspace default is requested after a rail flyout is activated
- **THEN** the flyout hosts the panel and selects its tab

#### Scenario: Floating target
- **WHEN** an unassigned panel without a workspace default is requested after a floating group is activated
- **THEN** the floating group hosts and selects the panel

#### Scenario: Workspace round trip
- **WHEN** an unassigned panel joins an active group and its workspace is saved and restored
- **THEN** that panel retains its assigned group and column
