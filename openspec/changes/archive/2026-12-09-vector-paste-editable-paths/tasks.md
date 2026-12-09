# Tasks

## Tests

- [x] Codec unit tests for the path reader: operators, CTM, forms, clips, limits.
- [x] Bridge unit test for the resolution scale and centring.
- [x] `tst_vector_paste` cases for Paths, Shape Layer and the disabled state.

## Implementation

- [x] `pdf::import::artwork_paths` in `pictura-codec`.
- [x] `paste_pdf_paths` bridge (Paths and Shape Layer, one "Paste" state).
- [x] Enable and dispatch the Paths and Shape Layer choices in Paste As.

## Spec and tracking

- [x] `interop/vector-paste-as` delta and `test-plan.md`.
- [x] Tick the ROADMAP.md row and refresh PARITY.md.

## Verification

- [x] fmt, clippy, the codec and app unit tests, `tst_vector_paste`, `openspec validate --all --strict`, `check-test-plan.py`.
