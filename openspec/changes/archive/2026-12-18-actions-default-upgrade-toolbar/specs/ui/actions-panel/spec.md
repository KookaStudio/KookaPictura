## ADDED Requirements

### Requirement: Toolbar follows tree selection immediately

Changing the Actions tree selection SHALL update the bottom toolbar enablement
without waiting for another panel refresh. Selecting an action, step, or set
SHALL enable Play; clearing the selection SHALL disable it.

#### Scenario: Selecting a row enables Play [ap_toolbar_selection]

- **WHEN** the Actions tree has no selection and the user selects an action row
- **THEN** the Play button becomes enabled immediately, and clearing the
  selection disables it again
