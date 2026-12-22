## ADDED Requirements

### Requirement: A coarsest request with no finer cache expands to the level below

When a worker tile job requests a coarsest-level tile, the job SHALL include the
tiles one level below it in the request so those finer tiles are built and
cached before the coarsest tile folds from them.

#### Scenario: A coarsest key expands to its children [ctf_coarsest_expand]

- **WHEN** a worker tile job is asked for a coarsest-level key
- **THEN** its request includes the level-below child keys as well as the
  coarsest key
