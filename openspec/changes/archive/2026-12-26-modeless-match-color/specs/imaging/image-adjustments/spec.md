## ADDED Requirements

### Requirement: Modeless Match Color

Match Color SHALL allow normal application and Info interaction, isolate its preview from document edits and list the current document alongside None and other sources.

#### Scenario: Interact with Info during Match Color
- **WHEN** a user opens Match Color, scrolls Info and chooses a readout
- **THEN** the panel responds and shows sampled preview values while the dialog remains open

#### Scenario: Match layers within one document
- **WHEN** the current document is selected by name as Source
- **THEN** Merged and individual layers supply the original pixels even after a preview

#### Scenario: Invalidate a modeless target
- **WHEN** the target is edited, replaced, closed or switched away
- **THEN** the stale dialog releases its preview and sampler without rolling back edits or committing to a different target
