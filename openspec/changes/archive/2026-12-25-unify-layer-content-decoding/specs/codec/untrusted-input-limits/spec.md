# Spec Delta

## ADDED Requirements

### Requirement: PSD layer content respects the document budget

PSD and PSB imports SHALL charge descriptor storage, decoded strings, vectors including replacement storage, and lookup points against the caller's allocation and cumulative document limits before allocating them. A refusal SHALL propagate as a typed resource error without retrying outside those limits. Compatibility callers SHALL obtain the same admitted adjustment, fill and vector-fill values without a document quota.

#### Scenario: Admitted content agrees across callers [content_admitted]
- **WHEN** supported binary or descriptor-based content is decoded with sufficient budget and through the corresponding compatibility entry point
- **THEN** both produce the same typed value, including for vector fills and already parsed descriptors

#### Scenario: Unsupported or malformed content remains optional [content_absent]
- **WHEN** an unknown key or malformed content payload is supplied and no resource limit is exceeded
- **THEN** both callers return no decoded value and the import reports no resource error

#### Scenario: Refusal survives optional decoding [content_refused]
- **WHEN** valid content would exceed a single allocation limit or the remaining document total during parsing or value construction
- **THEN** import returns a typed resource error even when the affected field is optional
