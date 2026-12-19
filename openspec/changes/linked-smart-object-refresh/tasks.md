# Tasks

## 1. Test source

- [x] 1.1 Add the Qt cases for scoped consent, nested links, uncertain revisions, changed shared links, failure, eligibility, safe export, shared conversion and row targeting listed in test-plan.md. Retain existing repair and row-menu coverage.
- [x] 1.2 Add the codec PSD/PSB conversion and preservation round-trip regression listed in test-plan.md.

## 2. Implementation

- [x] 2.1 Implement consent-gated inspection on reopen for supported direct local links. Show recorded paths and unknown status before consent, and bind consent to exact paths and document generation for one open, never follow nested links, and report Missing, Unreadable, Changed or Unknown only after consent.
- [x] 2.2 Stage same-path refresh through existing compatibility and projection checks, update matching instances in one history step per source, and preserve explicit Relink.
- [x] 2.3 Enforce conservative source and per-instance eligibility; stage usable previews and a locally round-trippable version-4 external record, then export via temporary file and atomic no-replace publication before publishing the document state.
- [x] 2.4 Wire row eligibility, conversion, inspection, and refresh through the application. Cover unsupported and read-only documents with their existing fallback.
- [x] 2.5 Expose the full Layer > Smart Objects submenu, the smart-object row block, and the Layers panel flyout with registry-backed states, labels, and enablement.

## 3. Verification and shipment

- [ ] 3.1 Run the planned Rust and Qt checks, OpenSpec validation, and verify-fast.sh in an authorized verification phase.
- [ ] 3.2 Obtain locally Photoshop-authored CS6, CC 14.x, CC 2015, current, and previous supported desktop specimens required by document/document-version-policy. Include PSD and PSB with compatibility composites on and off, linked objects where supported, artboards, and modern adjustments. Record provenance, exact builds and options, and actual open/edit/native save/Photoshop reopen results. Keep this task pending until the full required matrix is covered.
- [ ] 3.3 Review ROADMAP.md and PARITY.md, update coverage supported by evidence, and archive the implemented change before the shipping PR.
