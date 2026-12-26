# verification/layers-test-access Specification

## Purpose

Keep the Layers panel production interface independent of test drivers while preserving access to live widget behavior.

## Requirements

### Requirement: Explicit Layers panel test access

The production LayersPanel header SHALL contain no ForTest hooks. A dedicated accessor header SHALL declare these hooks for Qt Test and the shipped self-test, and the three Layers test units SHALL implement accessor methods.

#### Scenario: Production header stays clean
- **WHEN** a ForTest declaration appears in the production header
- **THEN** the build configuration test fails

#### Scenario: Tests operate on the live panel
- **WHEN** a test uses the accessor to toggle visibility in the gutter
- **THEN** visibility changes on the original panel and selection stays unchanged
