# Proposal

## Why

Issue #915 reports Refine Edge crashing on a large-document preview. The
original `preview()` built a whole-document composite (`current_buffer`) and
shrank it to the 220 px preview; on a large document that allocation crashed the
app. #1274 replaced it with `preview_picture`, which reads a reduced
view-pyramid level, but no Refine Edge test covers the large-document path, so
the fix is unguarded and #915 stayed open with no bounded repro.

## What Changes

- Add a Qt Test that opens Refine Edge on a 4000 px document, sets Radius 10,
  asserts the preview is the 220 px proxy, and applies; it exercises the exact
  manual repro that crashed.
- Add a Qt Test that checks preview and commit agree at the reduced-level proxy
  on the same large document.
- Record the large-document preview contract in `tools/refine-edge`: the
  preview SHALL be computed from a reduced-level proxy, so its buffers are the
  proxy's, not the document's.

No production behavior changes: the crash was fixed by #1274. This change adds
the missing regression coverage and the spec requirement that guards it.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/refine-edge`: adds a requirement that the preview is computed from a
  reduced-level proxy on a large document.

## Impact

- `crates/pictura-app/cpp/tests/tst_refine_edge.cpp`: two large-document tests.
- `openspec/specs/tools/refine-edge/spec.md`: the new requirement (on archive).
- No engine or bridge code changes.
