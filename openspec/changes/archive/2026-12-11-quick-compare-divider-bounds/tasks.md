# Tasks

## Tests

- [x] Add a both-axes clamp test that drags past each document edge and checks
  the visible side.
- [x] Add a chrome and grab-zone test that checks the line stops at the document
  and the margin drag pans.
- [x] Add a Rotate View clamp test with a non-square document.

## Implementation

- [x] Expose the document's widget-space rect from `ImageView`.
- [x] Clamp `dividerWidgetPos()` to that rect along the split axis.
- [x] Span the line and handle across the visible document.
- [x] Limit the grab zone to the document's perpendicular extent.

## Spec and tracking

- [x] Update the `ui/quick-compare` view-modes delta.
- [x] Write `test-plan.md` for every scenario.

## Verification

- [x] Build and run `tst_quick_compare`. The direct driver run passed 33/33;
  CTest's 120 s cap is exceeded on this host because every case's window setup
  takes ~14 s (the pre-existing cases too).
- [x] Run `python3 scripts/check-test-plan.py`, `openspec validate --all
  --strict`, `scripts/check-file-size.sh`, and `scripts/guard.sh`.
- [x] Archive the change with `openspec archive`.
