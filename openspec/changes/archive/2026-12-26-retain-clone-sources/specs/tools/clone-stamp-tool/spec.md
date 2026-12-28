## ADDED Requirements

### Requirement: Clone source lifetime and donor selection

Clone Stamp SHALL keep a local sample through snapshot restore and Revert while rejecting a replacement document. External sources SHALL require the original donor generation. All Layers SHALL sample and preview the visible stack without requiring a selected layer. Other scopes SHALL require a single donor layer and identify donor selection failures.

#### Scenario: Local source survives in-place restore [clone_restore]

- **WHEN** a sampled local document restores a named snapshot or reverts
- **THEN** its source still paints, but replacing the document invalidates it

#### Scenario: Composite donor has no single selection [clone_all]

- **WHEN** an external donor has zero or multiple layers selected
- **THEN** All Layers can paint and preview while layer-dependent sampling reports a donor selection refusal
