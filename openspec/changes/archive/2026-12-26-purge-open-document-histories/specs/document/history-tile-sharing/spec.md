## MODIFIED Requirements

### Requirement: Purge releases history tiles

Edit > Purge > Undo, Histories and All SHALL release tiles held only by discarded states and SHALL retain named snapshots. The memory census SHALL continue to count tiles held exclusively by those snapshots. A purge SHALL NOT be undoable.

#### Scenario: Purge frees what it drops [hts_purge]

- **WHEN** a history with a tile unique to a state and a tile shared with a snapshot has its states purged
- **THEN** only the snapshot tile remains in the history census, the census agrees with a full recount and no undo or redo is available
