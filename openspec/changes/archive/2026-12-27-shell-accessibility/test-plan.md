# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| Control semantics | Inspect a form, dock, tool slots and editor panels against surfaces.md | Named controls retain roles and state | `tst_accessibility::controls`, `tst_accessibility::paintedControls` |
| Canvas information | Open a document, choose Brush, select a rectangle, focus and zoom | Document exposes updated structured details | `tst_accessibility::canvas` |
| Desktop bridge | Follow surfaces.md with Orca under Wayland and X11 at 100% and 200%, reviewing painted controls and light glyph details | Speech follows focus and changes, custom controls are reachable and details stay distinct | manual: requires live desktop assistive bus and speech |
| Visual modes | Toggle Interface options and inspect Tab traversal, focus, button policies before and after toggling, palette, cues and motion. Render selected layer names with active and inactive palettes and Quick Mask | Independent persistent options and legible output | `tst_accessibility::modes`, `tst_accessibility::selectedLayerContrast`, `pictura-app::warning_pattern_preserves_transparency_and_crop_phase` |
| Light artwork | Render all glyphs and bindings against light controls at every level, check the stylesheet assets and switch retained icons through light families, high contrast and back | Complete variants and contrasting foreground on theme surfaces | `tst_accessibility::lightArtwork` |
