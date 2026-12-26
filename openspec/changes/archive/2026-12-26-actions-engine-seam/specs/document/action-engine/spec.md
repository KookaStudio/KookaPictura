## ADDED Requirements

### Requirement: Qt-free Actions panel engine

The system SHALL expose library mutations, function-key ownership, recording and playback state, palette operations and ordered panel rows through pictura-script without Qt. The bridge SHALL preserve the existing invokables and change notifications.

#### Scenario: Library edits and shortcut ownership [ae_panel_edits]

- **WHEN** actions and steps are edited across sets and a reserved or occupied shortcut is requested
- **THEN** the resulting step order and shortcut owner remain available and invalid edits report failure

#### Scenario: Recording and playback transitions [ae_panel_sessions]

- **WHEN** recording reserves a command and playback later encounters a resumable stop
- **THEN** playback waits for reservation resolution and the playback cursor distinguishes stops, waiting, continuation and completion

#### Scenario: Tree snapshots and facts [ae_panel_rows]

- **WHEN** the panel requests a snapshot containing conditional and disabled steps
- **THEN** ordered rows preserve node IDs, parent references, state summaries and branch targets, and branch selection follows document facts

#### Scenario: Restore a palette [ae_panel_restore]

- **WHEN** a palette is loaded during a session or invalid bytes are appended
- **THEN** the session ends and failed appends report the source without changing the existing sets
