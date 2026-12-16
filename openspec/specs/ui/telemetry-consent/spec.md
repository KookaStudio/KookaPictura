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
