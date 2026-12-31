## ADDED Requirements

### Requirement: Bound performance preferences test observers
A test observer capturing a local change counter SHALL disconnect before the counter expires.

#### Scenario: Later history preference update [history]
- **WHEN** the history trimming case finishes and the persistence case changes history states
- **THEN** no callback accesses the previous case's counter

### Requirement: Isolate load-sensitive Qt suites
Parallel CTest runs SHALL schedule recovery, RTL interface layout and UI localization individually without increasing their timeouts.

#### Scenario: Parallel Qt execution [serial]
- **WHEN** CTest runs the Qt suite in parallel
- **THEN** each of the three suites runs alone with its existing deadline
