# Proposal

## Why

PSD layer content has separate key dispatch for compatibility calls and document imports. A new key can inadvertently send an import through an unlimited decoder, and current allocation failures depend on a final check of stored error state (#1853).

## What Changes

- Share adjustment, fill and vector-fill decoding across raw and parsed inputs, with one dispatch site per descriptor key.
- Pass the document budget through descriptor parsing and content allocation. Give compatibility calls a no-limit budget.
- Propagate allocation failures immediately while preserving optional results for unsupported or malformed input.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `codec/untrusted-input-limits` gains an explicit requirement for admission of PSD layer content and equivalence of admitted values across entry points. Existing plane limits stay unchanged.

## Impact

Changes are internal to pictura-codec and its tests. Public signatures, serialized PSD data, adjustment representation (#1851) and host budget policy stay unchanged. No new dependencies.
