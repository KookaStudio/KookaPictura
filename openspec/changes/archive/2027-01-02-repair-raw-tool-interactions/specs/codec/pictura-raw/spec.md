## ADDED Requirements

### Requirement: Extended Raw correction records
Extended PkOp records SHALL preserve correction order, geometry, masks and local effect values. Existing records MUST retain their previous rendering semantics.

#### Scenario: Settings replay [raw_tool_replay]
- **WHEN** mixed old and extended tool settings are loaded, edited and saved through the dialog and engine codecs
- **THEN** legacy gradients keep their direction and extended records retain correction relationships and stroke order through text and Fltr round trips
