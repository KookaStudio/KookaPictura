## ADDED Requirements

### Requirement: Keep paint integration tests independent of the app

Both scripted pattern tests SHALL run under pictura-paint in the existing workspace invocation. The app optimization trial SHALL affect only the test profile of pictura_app.

#### Scenario: Scripted pattern cases remain covered [patterns]
- **WHEN** workspace nextest completes
- **THEN** the paint integration suite reports both the bounds and geometry cases without skips or failures

#### Scenario: App test optimization trial [profile]
- **WHEN** the app test optimization is reduced for measurement
- **THEN** the change applies only to the app test build and preserves the engine settings

### Requirement: Report bridge build evidence without rebuilding

The workspace job SHALL report available build script duration and bridge artifact milestones after nextest without another build or new generated-output cache. Unavailable measurements SHALL remain distinct from measured durations and SHALL NOT fail the job.

#### Scenario: Build evidence is available [evidence]
- **WHEN** Cargo timings and relevant bridge artifacts are present
- **THEN** CI records the build script duration and available milestone bounds in the job summary and JSON artifact

#### Scenario: Evidence is incomplete [missing]
- **WHEN** timing inputs or matching outputs are absent, stale or incomplete
- **THEN** unavailable evidence is identified without changing the test result
