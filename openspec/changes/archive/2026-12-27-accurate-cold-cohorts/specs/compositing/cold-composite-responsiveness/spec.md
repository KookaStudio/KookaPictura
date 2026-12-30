## MODIFIED Requirements

### Requirement: Backend and local-input reporting are honest and anonymous

Profiles SHALL report requested and executed backends and fallback reasons.
A fallback MUST NOT be labelled GPU execution. The executed backend MUST be
captured from the composite result or an equivalent execution observation, not
inferred from the requested configuration.

Optional explicitly requested local input SHALL be supplied only through an
environment variable, use the application protocol, and emit no asset names,
paths, layer names, or pixels, including failures. An unset variable SHALL use
a generated document. A set-but-missing or incompatible input MUST fail
explicitly with a redacted diagnostic rather than substitute a generated
document or skip. The profile SHALL prefer the topmost visible, unlocked,
unclipped non-background root pixel layer of positive area with opacity below 255 and
raise it to 255. Only when no such target exists may a local document
use the topmost otherwise eligible opaque root, lowering 255 to 128.
Read-only documents, absent targets and edits without visible effect
MUST fail without trial edits, source changes or disclosure.

The application SHALL time through the production picture read when full
rendering is deferred. Each warm region interval SHALL include the refresh
and the production read of the affected pixels. It MUST verify a visible change against the restored
state outside timing and preserve undo and save semantics. Both harnesses
SHALL emit version 2 reports with explicit checkout revision at collection and clean, dirty or
unknown state, actual Cargo configuration, pool size, backend observation,
metrics mode, stable content identity and edit direction where applicable.
Unlike inputs or builds, incomplete cohort fields, mixed revisions within one
batch, attribution samples and legacy reports MUST fail timing comparison.
The opt-in application profile SHALL compare the first edited CPU frame against
a supplied independent raw planar reference in every child. Reference bytes
and paths MUST remain private.

#### Scenario: An opaque local document has a reversible edit [cfc_opaque]

- **WHEN** a writable local document has eligible opaque roots only
- **THEN** the first edit lowers the topmost eligible root to 128 and undo
  restores the original pixels with no preliminary changes

#### Scenario: Collection identifies the workload and binary [cfc_identity]

- **WHEN** reports differ by input content or build configuration
- **THEN** the comparator rejects the mismatch even when rendered output matches

#### Scenario: A requested GPU falls back [cfc_backend]

- **WHEN** a GPU request is unsupported or no device is available
- **THEN** its report identifies the decline/unavailability, the executed CPU
  backend, and the fallback reason, and retains a separately collected
  forced-CPU result

#### Scenario: Local-input failures are redacted [cfc_private_input]

- **WHEN** an explicitly supplied local input is missing or incompatible, or
  its profile child fails
- **THEN** the profile fails with a generic diagnostic and no input identifiers,
  does not substitute a synthetic result, and preserves no input content in reports
