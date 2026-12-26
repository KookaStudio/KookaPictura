# ui/panel-layout-model Specification

## Purpose

Define how the plain panel model owns layout changes independently of shell events.

## Requirements

### Requirement: Applicationless panel layout
The shell SHALL use a plain model for ordered panel state, drop decisions and session data, testable without realizing widgets.

#### Scenario: Tab and boundary drops
- **WHEN** a panel moves between tabs or a group crosses a boundary
- **THEN** the destination reflects the insertion index and preserves unrelated tabs

#### Scenario: Floating groups
- **WHEN** a group tears off and docks again
- **THEN** its panels stay together and the overlay leaves the layout

#### Scenario: Column adoption
- **WHEN** a new edge column adopts a group and the empty column is removed
- **THEN** side and relative order survive the move

#### Scenario: Iconic transition
- **WHEN** a column switches to icons and back
- **THEN** the remembered normal width survives

#### Scenario: Layout round trip
- **WHEN** the layout is encoded and restored
- **THEN** the existing session shape preserves panel order, visibility, collapse and float geometry
