## ADDED Requirements

### Requirement: Compact end-of-group append drop

When a panel icon is dragged below the last icon of a compact group, the system
SHALL resolve an in-group append target at the group's end rather than a
flat-strip insertion or a new group. The end target SHALL be the lower half of
the group's last icon and the group container below that icon. The resolved
index SHALL be the group's tab count, so the panel becomes the group's final
panel, and the drawn drop indicator SHALL mark that append position. Dropping on
an icon's centre SHALL still insert at that icon's index. The inter-group gap,
above the top group, and below the bottom group SHALL still create a new group at
that boundary, and a whole-group drag SHALL keep the existing boundary grammar.

#### Scenario: Append below a non-last group [pc_icon_group_append]

- **WHEN** a panel icon is dragged below the last icon of a compact group that
  has another group after it and dropped
- **THEN** the panel is inserted as that group's final panel, no new group is
  created, and the drop indicator marks the position after the group's last icon

#### Scenario: Append below the last group [pc_icon_group_append_last]

- **WHEN** a panel icon is dragged below the last icon of the bottom compact
  group and dropped
- **THEN** the panel is inserted as that group's final panel rather than creating
  a new group

#### Scenario: Append within the same group [pc_icon_group_append_same]

- **WHEN** a panel icon is dragged below the last icon of its own group and
  dropped
- **THEN** it becomes that group's final panel

#### Scenario: The gap still creates a group [pc_icon_group_append_gap]

- **WHEN** a panel icon is dropped on the divider between two compact groups,
  above the top group, or below the bottom group
- **THEN** a new group is created at that boundary

#### Scenario: An icon centre still inserts at its index [pc_icon_group_append_center]

- **WHEN** a panel icon is dropped on the centre of another compact icon
- **THEN** it is inserted at that icon's position in its group
