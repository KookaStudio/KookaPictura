# Design

## The crash

`preview()` (`crates/pictura-app/src/cxxqt_object/impl_selection/refine/imp.rs`)
used to call `current_buffer(doc, gpu)` and shrink the whole composite to 220 px.
On a large document that builds a document-sized RGBA buffer, plus the
compositor's working canvas, which is unbounded relative to the preview. #1274
replaced it with `preview_picture(doc, rust, side)`, which reads the coarsest
view-pyramid level whose longer side still reaches the preview size and shrinks
that. The proxy is at most 220 px, so the preview's working set is bounded.

## Verification

The Qt Test suite runs offscreen and cannot measure heap directly; the
`preview_picture` path is already heap-guarded by the memory harness
(`tests_profiles::memory::readers::preview_heap_holds_no_composite`). This
change adds the end-to-end Refine Edge guard: the dialog preview is asserted to
be the 220 px proxy (not the 4000 px document), which would fail if the preview
again returned the document size, and the run completes and applies. A second
test asserts the preview and commit agree at the reduced level.

## Why 4000 px

The smoke test in #908/#869 used a 4000 px document at Radius 10; 4000 px also
gives `preview_level(4000, 4000, 220) == 4`, so the test exercises the reduced
level path. A 400 px document returns level 0 and would not cover it.

## Risks

- The two tests add about two seconds to `tst_refine_edge`; they create and
  close a 4000² document, below the suite timeout and the memory harness's
  4250² guard.
