## ADDED Requirements

### Requirement: Filter availability checks do not materialize layer channels

A filter availability check that only asks whether a layer has a colour channel
SHALL decide it from channel metadata without materializing a tiled channel
plane. The answer MUST equal whether that channel exists, and native-depth
target refusal MUST be unchanged.

#### Scenario: Filter Gallery availability checks a tiled layer without materializing [crr_filter_channel_presence]

- **WHEN** an 8-bit document's active layer has tiled, diverged colour channels
  and Filter Gallery availability is checked
- **THEN** no channel plane is materialized and the filter stays enabled, while
  a layer with authoritative native-depth channels is still refused
