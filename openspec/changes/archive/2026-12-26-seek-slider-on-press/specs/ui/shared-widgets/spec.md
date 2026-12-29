## ADDED Requirements

### Requirement: Direct slider positioning

Standard single-value sliders SHALL move their handles immediately on a left track press and follow the pointer until release, respecting orientation, layout direction, inverted appearance and tracking settings. Handle grabs SHALL retain their original offset.

#### Scenario: Match Color follows a continuous gesture

- **WHEN** a user presses a Match Color track and drags without releasing
- **THEN** the pointer and linked numeric field follow the press and drag together

#### Scenario: Direction follows the style

- **WHEN** the user drags across a horizontal or vertical track in a right-to-left layout
- **THEN** the endpoints follow the style's direction including inverted appearance

#### Scenario: Handle drag keeps its offset

- **WHEN** the user presses near the edge of a handle and drags
- **THEN** pressing preserves the value and dragging moves by the pointer displacement

#### Scenario: Deferred tracking

- **WHEN** tracking is disabled and the user seeks and drags
- **THEN** the handle moves immediately and the value commits on release
