## ADDED Requirements

### Requirement: Parameter keys identify catalogue values across languages

Every filter parameter SHALL have a stable key unique within its row. Builders, runtime rules, Smart Filters and Qt dialog helpers SHALL resolve special-case parameters by key. The bridge SHALL publish these keys while preserving ordered defaults and existing record formats.

#### Scenario: Canonical values round-trip by key [fc_named_values]

- **WHEN** each parameterized row receives distinct values through its named interface
- **THEN** each control returns its own values including all compound components and unknown names are refused

#### Scenario: Qt receives the catalogue keys [fc_named_mirror]

- **WHEN** the menu reads the bridge descriptors
- **THEN** each parameter resolves to the same control and slot span as the engine specifies

#### Scenario: Lens Blur materializes the selected depth [fc_named_depth]

- **WHEN** Lens Blur applies a selected depth source
- **THEN** the resource id is written to its named field and unavailable sources remain refused
