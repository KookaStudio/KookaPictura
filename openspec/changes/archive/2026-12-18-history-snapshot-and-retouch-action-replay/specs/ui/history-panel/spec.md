## MODIFIED Requirements

### Requirement: History snapshots
The system SHALL let the user capture the current state as a named snapshot and
SHALL list snapshots separately from the linear states; selecting a snapshot
SHALL restore it. Capturing a snapshot while Actions recording is active SHALL
append a `panel.history.newSnapshot` step carrying the confirmed snapshot label.

#### Scenario: Capture a snapshot
- **WHEN** the user captures a snapshot with a name
- **THEN** it appears in the panel and can be selected later to restore that state

#### Scenario: Snapshot capture is recorded for Actions [hp_snapshot_action_record]
- **WHEN** Actions recording is active and the user clicks Create Snapshot
- **THEN** one action step records `panel.history.newSnapshot` with the snapshot label
