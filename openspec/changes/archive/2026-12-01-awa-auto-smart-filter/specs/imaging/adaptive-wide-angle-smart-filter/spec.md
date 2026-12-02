# imaging/adaptive-wide-angle-smart-filter Specification

## Purpose
Adaptive Wide Angle as a re-editable Smart Filter whose constraint list is
stored in the record. The keys are Pictura-only; no cross-app interop is
claimed.

## ADDED Requirements

### Requirement: Constraints in the Smart Filter record

A generic Pictura filter step SHALL carry an optional list of resource lists
of doubles, written under `Rsrc` only when non-empty, so a step without
resources encodes exactly as before. An Adaptive Wide Angle constraint SHALL
encode as `[polygon, orientation, angle, x0, y0, …]` (orientation 0 Unfixed,
1 Horizontal, 2 Vertical, 3 Fixed at `angle` radians; points as layer
fractions) and decode back unchanged; a list too short, with an odd number of
coordinates, or too few points SHALL not decode. Adaptive Wide Angle SHALL be
smart-capable, and a stored step SHALL build with its own constraints.

#### Scenario: Step resources round-trip [awa_smart_record]

- **WHEN** `pictura-codec::step_resources_round_trip` encodes a step with two
  resource lists and decodes it
- **THEN** the step's kind, slots and resources come back unchanged

#### Scenario: Steps without resources encode as before [awa_smart_record_compat]

- **WHEN** `pictura-codec::steps_without_resources_encode_as_before` encodes
  a step with no resources
- **THEN** the bytes carry no `Rsrc` key and decode with empty resources

#### Scenario: Constraint records round-trip [awa_constraint_record]

- **WHEN** `pictura-filters::constraint_records_round_trip` encodes a line of
  each orientation and a polygon, then decodes them, and decodes malformed
  lists
- **THEN** the constraints come back equal, and the malformed lists are
  refused

#### Scenario: Adaptive Wide Angle is smart-capable [awa_smart_capable]

- **WHEN** `pictura-filters::smart_capable_excludes_cs6_list` asks which
  kinds can be Smart Filters
- **THEN** `adaptive-wide-angle` can, and Liquify, Vanishing Point, Lens Blur
  and Displace still cannot

#### Scenario: A stored step renders with its constraints [awa_smart_render]

- **WHEN** `pictura-render::awa_smart_record_carries_its_constraints` builds a
  record for an Adaptive Wide Angle step with one constraint and decodes it
- **THEN** the decoded filter holds that constraint, and the chain renders
  differently from the same record without it

### Requirement: Adaptive Wide Angle on a Smart Object

On an embedded Smart Object, OK SHALL attach one Smart Filter named
`Adaptive Wide Angle` carrying the constraints, as one history state, leaving
the object's source untouched. The workspace SHALL read the Smart Object's
source with the enabled filters below the insertion point applied (the
re-edited filter's index, else the chain's end). Re-editing the Smart Filter,
also after the document is saved and reopened, SHALL reopen the workspace
with its settings and constraints, and OK SHALL replace it in place.

#### Scenario: The workspace reads the chain below [awa_smart_source]

- **WHEN** `pictura-render::smart_chain_input_applies_filters_below` asks
  for the input at index 0 and at the end of a one-filter chain
- **THEN** the first is the unfiltered source and the second the source with
  that filter applied

#### Scenario: OK attaches a Smart Filter [awa_smart_apply]

- **WHEN** `tst_adaptive_wide_angle::smartObjectAttachesASmartFilter` draws a
  constraint over a Smart Object and presses OK
- **THEN** the object has one Smart Filter named `Adaptive Wide Angle`, one
  history state was added, and the composite changed

#### Scenario: Re-edit survives save and reopen [awa_smart_reopen]

- **WHEN** `tst_adaptive_wide_angle::smartFilterSurvivesSaveAndReopen` saves
  that document as PSD, reopens it, and re-edits the Smart Filter
- **THEN** the workspace opens with the stored constraint, and OK leaves one
  Smart Filter
