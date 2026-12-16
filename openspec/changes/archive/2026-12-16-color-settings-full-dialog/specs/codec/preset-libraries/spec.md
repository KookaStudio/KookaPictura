## ADDED Requirements

### Requirement: Pictura's CSF extension tag round-trips as opaque data

The `.csf` codec SHALL expose a Pictura-private `PtCs` extension tag that
preserves its bytes across decode and encode, SHALL not report that tag as an
unsupported field, and SHALL continue to report genuinely unknown tags.

#### Scenario: The private extension survives a round trip [csf_private_extension]

- **WHEN** a decoded `.csf` carrying a `PtCs` extension and an unknown tag is encoded and decoded again
- **THEN** the extension bytes and the unknown tag survive and only the unknown tag is reported as unsupported
