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
