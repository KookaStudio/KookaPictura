# ui/telemetry-consent Specification

## Purpose
Define the privacy controls expected of optional diagnostics if Pictura ships them.

## Requirements

### Requirement: Telemetry respects explicit consent and the process override

If optional telemetry is shipped, it SHALL default to off. Automatic collection and transmission SHALL be suppressed without consent or when `KOOKA_PICTURA_NO_TELEMETRY=1` is set. Withdrawing consent SHALL stop collection and transmission and clear pending events.

#### Scenario: Consent is absent or overridden [telemetry_disabled]
- **WHEN** consent is absent, or stored consent is on and the environment override is set
- **THEN** the app does not collect or transmit telemetry

#### Scenario: Consent is withdrawn [telemetry_withdrawn]
- **WHEN** the user turns off previously enabled telemetry
- **THEN** pending events are cleared and no further events are collected or transmitted

### Requirement: Pending events are bounded, inspectable, and content-free

An approved collection path SHALL accept only documented event names and allowlisted fields. Image and document content, paths, filenames, layer names, clipboard content, and free-form user text SHALL be excluded. Users SHALL be able to inspect queued events. A remote destination SHALL only be enabled after project approval and disclosure.

#### Scenario: An approved event is queued [telemetry_inspection]
- **WHEN** a consenting user inspects an event from an approved collection path
- **THEN** the displayed data matches the queued fields and excludes user content

#### Scenario: No remote destination is approved [telemetry_no_destination]
- **WHEN** telemetry has no approved remote service
- **THEN** the app makes no telemetry network request

### Requirement: Remote upload requires consent for the purpose and destination

Remote transmission SHALL require explicit opt-in for the disclosed purpose and approved destination. Local-only consent authorizes collection on the device. Changing the purpose or destination SHALL require fresh opt-in before transmitting under the new scope. An event SHALL be eligible for automatic upload only if it was collected under consent for the intended purpose and destination and that consent is still active.

#### Scenario: An approved destination becomes available after local consent [telemetry_local_to_remote]
- **WHEN** a user has enabled local-only diagnostics and an approved remote destination becomes available
- **THEN** the app makes no telemetry network request until the user opts in to the disclosed purpose and destination
- **AND** events collected under local-only consent remain ineligible for automatic upload after the remote opt-in

#### Scenario: The purpose or destination changes [telemetry_remote_scope_changes]
- **WHEN** the purpose or destination changes after a user opts in to remote telemetry
- **THEN** the app makes no telemetry network request under the new scope until the user explicitly opts in to it
- **AND** events collected under the prior scope remain ineligible for automatic upload under the new scope
