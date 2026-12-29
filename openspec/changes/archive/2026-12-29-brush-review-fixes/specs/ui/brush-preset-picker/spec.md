# ui/brush-preset-picker

## ADDED Requirements

### Requirement: New Brush keeps a bristle tip

New Brush Preset SHALL save a bristle tip as a bristle preset with its Shape,
Bristles, Length, Thickness, Stiffness, angle, and spacing. Capture Brush Size in
Preset, Include Tool Settings, and Include Color SHALL apply to it as to other
presets. The Dual Brush tip list SHALL NOT offer it. Tip previews SHALL show the
whole of a bristle tip's tracks.

#### Scenario: A bristle tip is saved as a preset [bpb_author]

- **WHEN** bristle presets with and without size and tool settings are created, saved, read back, and chosen
- **THEN** both restore the bristle settings, only the first restores size and opacity, and neither is a Dual Brush tip

#### Scenario: Long bristles fit the preview [bpb_preview]

- **WHEN** a 200 px bristle tip at 500 % Length is drawn as an icon in each shape
- **THEN** no track touches the icon's edge

### Requirement: Group order and reserved names

Moving a brush SHALL NOT change the order of the remaining groups, also when the
library interleaves them or the brush was the first of its group. A stored group
with the name of the recent section SHALL be listed as an ordinary group under a
different name.

#### Scenario: A group's first brush moves away [bpg_order]

- **WHEN** the first brush of a group, or every built-in brush of a family that holds other brushes, is moved to another group
- **THEN** the groups keep their order

#### Scenario: A file is named like the recent section [bpg_reserved]

- **WHEN** `Recent Brushes.abr` is imported and its group is renamed
- **THEN** the group is listed as `Recent Brushes 2` and then under its new name
