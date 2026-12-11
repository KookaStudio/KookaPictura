# Spec Delta

## ADDED Requirements

### Requirement: Docked group heights survive a session restore

The system SHALL persist each docked panel group's splitter height in the active
workspace layout and SHALL restore those heights when the session is reopened,
within the available column height. A restored height SHALL scale with the
available height instead of moving the dividers when the window is maximized
after its first layout. A user divider drag SHALL replace the stored heights and
SHALL be saved by the coalesced session write.

#### Scenario: A resized group keeps its height across a restart [dock_heights_restart]

- **WHEN** two vertically stacked groups are resized away from their defaults and
  the session is saved and reopened
- **THEN** the groups restore their resized heights within the available column
  height

#### Scenario: A maximized restart keeps the divider positions [dock_heights_maximized]

- **WHEN** a group is resized and the session is saved while the window is
  maximized, then reopened maximized
- **THEN** the group restores the height it had when maximized

#### Scenario: An iconic column keeps its normal-mode heights [dock_heights_iconic]

- **WHEN** a normal column with resized groups is switched to iconic mode, saved,
  reopened and expanded
- **THEN** the groups restore the heights they had before the iconic switch

#### Scenario: A divider drag saves once [dock_heights_drag_save]

- **WHEN** the user drags the divider between two groups and the coalescing
  timer elapses
- **THEN** the stored layout records the new group heights without an explicit
  save
