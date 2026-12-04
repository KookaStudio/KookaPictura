# Tasks

## 1. Tests and fixtures

- [x] 1.1 Add independent OpenJPEG and ICC fixtures for 8/16-bit Gray/RGB/alpha, indexed alpha and extended palettes, plus malformed mapping samples; record provenance and add the named fixture tests in the test plan.
- [x] 1.2 Add the named codec and application native-depth, profile, palette, edit, alias, save and refusal tests in the test plan before their implementation.

## 2. Native and indexed codec

- [x] 2.1 Implement bounded Part 1 container, brand, palette, CDEF and ICC parsing and typed native decode; cover each import and malformed scenario in the plan.
- [x] 2.2 Retain native colour and alpha samples and complete indexed representation in the document while keeping PSD single-index transparency semantics; cover map consistency and extended palettes.
- [x] 2.3 Encode native Gray/RGB/alpha, white-matted J2K with resolved indexed colours and current indexed JP2 representations, with matching ICC/CDEF and atomic save; cover independent write and fallback tests.

## 3. App and integration

- [x] 3.1 Extend the 16-bit Gray-to-RGB profile transform and preserve alpha separately, covering all profile policies with the plan’s low-byte tests.
- [x] 3.2 Route normal Open, Place, headless decode and Save As through the native and profile-aware paths; cover exact 16-bit samples after an unrelated edit, all profile policies and the J2K palette/profile/transparency loss notice and cancellation.
- [x] 3.3 Recognise JP2 content under documented suffixes while refusing real JPX/JPM; preserve PDF and existing 8-bit behavior with the named regressions.
- [x] 3.4 Review and update ROADMAP and PARITY for the actual delivered scope, then archive the change after independent review.

Validation was not run: host checks, builds, tests, formatting and Docker are currently prohibited. The test plan records the required follow-up.
