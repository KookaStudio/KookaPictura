# Tasks

## 1. Tests first

- [x] 1.1 Update the core invariant tests in
      `crates/pictura-core/src/layer_stack/tests.rs`: a clip above the
      Background is well formed, `insert` keeps its flag, `set_clipping`
      accepts it, and a structural edit does not release it.
- [x] 1.2 Update the render clipping tests in
      `crates/pictura-render/src/document_ops/layer_ops/clipping.rs`:
      `a_background_can_be_a_clipping_base` (create, nested base, New Layer),
      `reverse_keeps_a_clip_on_the_background`, and an adjustment-layer clip
      test.
- [x] 1.3 Rewrite the Qt regressions:
      `tst_layers_panel_fixes::canClipToBackground`,
      `tst_properties_panel::clipIsEnabledAboveABackground`, and add
      `tst_adjustments_panel::adjustmentClipsToRasterBase`,
      `adjustmentClipsToBackground`, and `adjustmentClipNeedsABase`.
- [x] 1.4 Run the plan check:
      `python3 scripts/check-test-plan.py`.

## 2. Engine

- [x] 2.1 In `crates/pictura-core/src/layer_stack.rs`, make
      `clipping_base_allowed` accept any non-clipped sibling below, stop
      `well_formed` from rejecting a Background base, and stop `normalize` from
      releasing a run above a Background while still clearing the Background's
      own clip flag.
- [x] 2.2 In `crates/pictura-render/src/document_ops/layer_ops/clipping.rs`,
      drop the Background-base term from `can_create_clipping_mask` and update
      the docs.
- [x] 2.3 In `crates/pictura-render/src/damage.rs`, bound a clipped layer above
      a Background by the Background's influence.

## 3. Verify and archive

- [x] 3.1 Run `bash scripts/verify-fast.sh`.
- [x] 3.2 Run `openspec validate --all --strict`.
- [x] 3.3 Review `ROADMAP.md` and `PARITY.md`; no feature row changes are
      expected for this bug fix.
- [x] 3.4 Archive the change with `openspec archive clipping-background-base`.
