# Tasks

## 1. Tests first

- [x] 1.1 `tst_brush_outline`: opening at the last hover position; centre
      fallback; live Size/Hardness refresh; pointer leaving the canvas; close
      clearing the ring
- [x] 1.2 Fill `test-plan.md` and check every scenario has a named test

## 2. Controller

- [x] 2.1 Retain `lastHoverImagePos_` / `lastHoverValid_` in
      `handleMoved` and `handlePressed`; reset on unbind
- [x] 2.2 Add `setBrushPickerOpen(bool)` and draw from the retained position
      (or canvas centre) in `refreshBrushOutline` while open
- [x] 2.3 Refresh on `brushTipChanged` and re-refresh on canvas `mouseLeft`
      while the picker is open

## 3. Picker

- [x] 3.1 Emit `opened` / `closed` from `showEvent` / `hideEvent` and connect
      them to `setBrushPickerOpen`

## 4. Verification

- [x] 4.1 Build once, run `tst_brush_outline`, the focused self-test, and the
      fast gate
- [x] 4.2 Update `docs/dev/STATE.md` and archive the change
