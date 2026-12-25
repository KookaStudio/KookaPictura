# meta/bridge-helper-modules Specification

## Purpose

Define which Rust modules own the bridge helpers and which pixel operations must run independently of Qt.

## Requirements

### Requirement: Explicit bridge dependencies

Bridge consumers SHALL import layer codecs, damage geometry, image views and hit testing by name from their respective modules, preserving existing outcomes.

#### Scenario: Damage and hit ordering

- **WHEN** a diagonal stroke damages tiles and a point overlaps multiple visible layers
- **THEN** damage retains tile decomposition and picking returns the topmost covering layer

### Requirement: Engine pixel operations

The renderer SHALL expose planar conversion and sampling independently of Qt.

#### Scenario: Partial alpha

- **WHEN** a planar pixel has partial alpha
- **THEN** straight RGBA and ARGB sampling preserve color and display bytes premultiply it

### Requirement: Shared layer path decoding

The renderer SHALL expose canonical layer path parsing and bridge consumers SHALL preserve their existing acceptance rules.

#### Scenario: Numeric segments

- **WHEN** a nested path includes a leading zero
- **THEN** canonical parsing rejects it while previously permissive numeric consumers retain its index
