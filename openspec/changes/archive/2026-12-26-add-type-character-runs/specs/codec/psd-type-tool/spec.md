# codec/psd-type-tool Specification Delta

## MODIFIED Requirements

### Requirement: Re-author preserves unmodeled EngineData keys

When the author rewrites a type block that already exists on a layer, it SHALL
parse the existing EngineData and overwrite only the modelled keys of the text's
style runs and single paragraph sheet, so every other key of that block
survives with its value. Each written style run SHALL start from the existing
run at its position when the count is unchanged, else from the run that covered
its first character. When the layer carries no existing EngineData, the
author SHALL emit a complete skeleton with the documented defaults. Per-paragraph properties beyond the first
paragraph are collapsed, a documented ceiling.

#### Scenario: An unmodeled key survives a re-set

- **WHEN** a single-run type layer whose EngineData carries a key the model does not cover is re-set through the author
- **THEN** that key and its value are still present, valid, in the rewritten block

#### Scenario: A layer without EngineData is authored complete

- **WHEN** a new type layer is authored with no existing EngineData
- **THEN** the emitted block contains the full style and paragraph skeleton with documented defaults

#### Scenario: A multi-run block keeps its runs

- **WHEN** a type layer whose EngineData holds two style runs is re-set with one run edited
- **THEN** the result holds two style runs and the other run keeps its attributes and unmodeled keys

#### Scenario: A multi-run block is re-authored to the model's single run

- **WHEN** a type layer whose EngineData holds two style runs is re-set in one style
- **THEN** the result holds one style run
