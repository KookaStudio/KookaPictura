## Context

A converted CMYK document keeps RGB working planes and records CMYK as
`source.mode()`. `placed_rgba_in_document_mode` maps placed pixels through
`encode_source_mode(Cmyk, ..)` and kept only the decoded RGB. At save,
`cmyk_composite_planes` re-emits the retained composite plates only when their
forward conversion matches the whole working composite; otherwise it re-encodes
every pixel, a second profile round trip that drifts near the gamut edge.

## Decisions

- **A colour memo, not plates.** `SourceState` carries `CmykEncodings`, an
  `Arc`-shared map from a mapped RGB colour to the CMYK numbers it came from.
  `placed_rgba_in_document_mode` takes `&mut Document` and records the pairs it
  computes. Layer plates or CMYK compositing would be exact for blended pixels
  too, but need a CMYK compositing path.
- **The writer verifies, so the memo never goes stale.** Before use, the writer
  decodes each recorded CMYK through the document's current profile (or the
  profile-free rule) and keeps only the entries that decode to their RGB key.
  Emitting such an entry is lossless by construction, so Assign Profile, a mode
  round trip, or an undo needs no invalidation hook.
- **Per-pixel retained plates.** The composite keeps a retained pixel whose
  forward conversion equals the working pixel, instead of re-encoding all four
  plates when any pixel differs. This replaces the old all-or-nothing ponytail
  for the composite; layers keep their existing identity and forward checks.
- **The memo is not saved.** The reopened document reads the plates back as
  retained stores, which the next save re-emits, so the memo is not persisted.

## Risks

- The memo grows with the number of distinct placed colours (8 bytes each
  plus map overhead); a large photo can add a few MB per placement. It is
  shared by history snapshots through the `Arc`.
