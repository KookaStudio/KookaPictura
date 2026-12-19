# Spec Delta

## ADDED Requirements

### Requirement: Status message banner hugs its message

A temporary status message banner SHALL be only as wide as its message needs:
its width SHALL be the single-line text width plus the banner padding and the
close control, clamped to the width available in the status bar. A message
that fits SHALL NOT be elided; a message wider than the available width SHALL
be elided within the clamped banner. The banner SHALL stay left-aligned at its
existing inset.

#### Scenario: A short message hugs its text [las_status_message_banner_hugs_text]

- **WHEN** a short temporary status message is shown in the status bar
- **THEN** the banner is narrower than the status bar, fits the full text without eliding it and the close control, and a longer message produces a wider banner

#### Scenario: A long message clamps to the footer [las_status_message_banner_clamps]

- **WHEN** a temporary status message is wider than the status bar
- **THEN** the banner is clamped to the available footer width and the message is elided inside it
