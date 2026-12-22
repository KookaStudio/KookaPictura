## ADDED Requirements

### Requirement: A styled document declines the layer-backed solid probe

The layer-backed solid-block probe SHALL decline a document that has a visible
or hidden layer carrying a layer style, so building the probe MUST NOT build
whole-document effect passes. The stored-composite probe and unstyled layered
probes MUST keep their existing solid-block answers. Declining the probe MUST
leave tile pixels unchanged.

#### Scenario: A styled document declines the layer probe [utc_styled_probe]

- **WHEN** `CompositeSolid::new` is asked for a document with a styled layer
- **THEN** it returns `None` without building effect passes, while an unstyled
  or stored-composite document still answers its solid blocks
