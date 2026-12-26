## ADDED Requirements

### Requirement: Match Color sampling with tiled documents

Match Color SHALL keep the target active when the user clicks a different tiled canvas while sampling.

#### Scenario: Click the tiled source before accepting
- **WHEN** a user selects another tiled document as Source, clicks its canvas and accepts Match Color
- **THEN** the original target stays active and receives one adjustment while the source stays unchanged
