# Tasks

## 1. Capture the decoding contract

- [x] 1.1 Add admitted_layer_content_matches_compatibility with independent expected values for all input forms in the plan.
- [x] 1.2 Add invalid_layer_content_stays_optional and assert the unknown key consumes no budget and malformed cases yield absence.
- [x] 1.3 Add layer_content_refusal_propagates and assert typed errors for both descriptor parsing and parsed pattern allocation.

## 2. Share allocation and dispatch

- [x] 2.1 Give compatibility entry points an explicit unlimited DecodeBudget and retain checked reservations. Check that the host-derived default and import budgets are unchanged.
- [x] 2.2 Convert allocating helpers and callers to immediate Result propagation, including growth, strings and cube parsing. Adapt existing unit tests and confirm the deferred error slot, finish step and duplicate cube path are gone.
- [x] 2.3 Consolidate raw, parsed and vector dispatch. Inspect that each descriptor key has one handler selection site and no import arm calls an unlimited decoder. Check that public signatures remain stable.

## 3. Integration

- [x] 3.1 After implementation, run `bash scripts/with-build-lock.sh -- cargo nextest run -p pictura-codec` and confirm budget, untrusted-input and PSD layer-content checks pass.
- [x] 3.2 Review ROADMAP.md and PARITY.md for coverage changes, archive the completed change and run `openspec validate --all --strict`.
