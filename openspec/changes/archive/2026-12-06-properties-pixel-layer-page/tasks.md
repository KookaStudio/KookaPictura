# Tasks

## 1. Tests first

- [x] 1.1 Update `tst_properties_panel` for the new header title, the Mask tab,
      and the pixel-layer content page
- [x] 1.2 Add Transform tests: geometry readout, size with aspect lock,
      position, angle, mirror
- [x] 1.3 Add Align and distribute tests: enablement, apply, and the shared
      Align To state
- [x] 1.4 Add the collapsible-section and non-pixel summary tests
- [x] 1.5 Fill `test-plan.md` and check every scenario has a named test

## 2. Pixel-layer widgets

- [x] 2.1 Add `PropertiesPixelLayer`: header-less content with the Transform
      and Align and distribute disclosure sections
- [x] 2.2 Drive W/H/X/Y/Angle through the Free Transform session, label the
      commit "Transform", and add Mirror H/V through `applyTransformOp`
- [x] 2.3 Wire Align To to `MoveOptions::alignTo` and enable the buttons from
      `align_can` / `distribute_can`

## 3. Panel wiring

- [x] 3.1 Move the mask and vector-mask sections into `PropertiesMaskPage`
- [x] 3.2 Add the picture/Mask header tabs and the layer body stack; keep the
      summary for non-pixel layers
- [x] 3.3 Forward the panel's Align / Distribute signals to the Move tool's
      handlers and register the new sources in CMake

## 4. Verification

- [x] 4.1 Build once, run `tst_properties_panel`, the focused self-test, and the
      fast gate
- [x] 4.2 Update `docs/dev/STATE.md` and archive the change
