## ADDED Requirements

### Requirement: Purge settles pending edits

Edit > Purge > Undo, Histories and All SHALL finish any pending Move or transform commit in each affected document before discarding undo and redo states.

#### Scenario: Histories runs during a deferred Move [purge_pending_move]

- **WHEN** a large Move is waiting for its composite and the user invokes Purge > Histories
- **THEN** the committed Move is the sole current state, no composite is pending and neither undo nor redo is available
