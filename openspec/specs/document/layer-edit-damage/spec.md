# document/layer-edit-damage Specification

## Purpose

Define how layer edits determine display damage and when refreshing the whole document is required.

## Requirements

### Requirement: Named layers determine damage

The transaction SHALL refresh the union of the known old and new layer influence for a bounded change and use a full composite if any required influence is unknown.

#### Scenario: Type colour preview [type_tick]
- **WHEN** a bounded type layer changes colour in a live preview
- **THEN** the composite matches a CPU render without running a full composite

#### Scenario: Style toggle [style_toggle]
- **WHEN** an effect on a bounded layer is toggled
- **THEN** the old and new effect reach are refreshed without a full composite

#### Scenario: Multiple targets [many_layers]
- **WHEN** several layers change together
- **THEN** the transaction covers all targets including their old positions

#### Scenario: Missing path [unknown_layer]
- **WHEN** a required path cannot be resolved
- **THEN** the transaction performs a full composite

#### Scenario: History outside visible bounds [history_extent]
- **WHEN** a layer rewrite changes pixels outside the displayed influence
- **THEN** undo and redo preserve the entire rewrite

#### Scenario: Solo mask replacement [solo_mask]
- **WHEN** a raster mask changes in solo view
- **THEN** the entire mask display is refreshed

#### Scenario: Fixed stack [fixed_stack]
- **WHEN** an in-place edit changes a bounded base below a clipped adjustment
- **THEN** the clipped run and existing knockout layers do not force a full composite

#### Scenario: Distant targets [sparse_targets]
- **WHEN** a named edit changes distant layers
- **THEN** their refresh regions remain separate

#### Scenario: Large placement [placed_region]
- **WHEN** a bounded structural transform meets the move deferral threshold
- **THEN** it follows the same deferral policy as a regional move
