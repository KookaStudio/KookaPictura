# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| eso_hover | With each eligible tool, press and release Alt while hovering. | Outline hides only during temporary hover and returns. | `tst_eyedropper::temporaryOutlineHover` |
| eso_held | Alt-press, release Alt and a second button while left remains down, move, then release left. | Sampling continues, outline stays hidden until left release. | `tst_eyedropper::temporaryOutlineHeld` |
| eso_focus | Lose focus during a held sample, move after focus returns without another press, then begin a normal stroke. | Sampling is cancelled; motion does not sample, no outline is stale, and the normal stroke works. | `tst_eyedropper::temporaryOutlineFocus` |
| eso_leave | Leave and re-enter the canvas while left remains held during temporary sampling; move, then release. | Outline is cleared outside; ownership and sampling continue through re-entry until release. | `tst_eyedropper::temporaryOutlineLeave` |
| eso_lifecycle | Exercise focus loss, pointer leave, document/canvas switch, cancel and tool switch during sampling. | No stale outline, correct restoration on re-entry. | `tst_eyedropper::temporaryOutlineLifecycle` |
| eso_reserved | Use reserved Alt tools and press Alt during an existing stroke. | Existing gesture and outline remain owned by tool. | `tst_eyedropper::temporaryOutlineReserved` |
| isr_layout | Place one to four markers and resize panel across fitting threshold. | Correct count/order, two columns or one, no clipping. | `tst_info_panel::samplerCellsLayout` |
| isr_stable | Place different-colour markers; move pointer to another pixel and off canvas. | Values remain marker-specific; cursor values still change. | `tst_info_panel::samplerCellsStable` |
| isr_updates | Edit pixels, drag a marker across distinct colours while left remains held, inspect before release and after release, delete a marker, then switch and close documents. | Position and colour follow each live move and the final release; active document count, numbering and samples update. | `tst_info_panel::samplerCellsUpdate` |
| isr_outside | Show marker outside image bounds. | Position visible, colour blank. | `tst_info_panel::samplerCellOutside` |
| isr_modes | Place markers at distinct known colours; exercise every per-cell menu mode (Actual Color, RGB, Grayscale, HSB, CMYK, Lab and Total Ink), assigning different modes to cells and inspecting menus and cursor block. Compare each readout to independently computed expected values for its own marker. | Every offered conversion matches its marker; no Proof or Opacity entry is offered; cells and cursor controls remain independent. | `tst_info_panel::samplerCellsModes` |
| isr_depth | At distinct marker positions, read an 8-bit sample as 16-bit and 32-bit fallback, then read native HDR scene values as 32-bit Actual Color, RGB and Grayscale. Compare with independently computed expected values for each marker. | Scaled 16-bit and 32-bit fallback and native 32-bit values match their own positions and existing formatting. | `tst_info_panel::samplerCellsDepth` |
| isr_settings | Change settings, refresh, switch document, delete/add markers. | Settings follow numbered slot for panel session; cursor unchanged. | `tst_info_panel::samplerCellsSettings` |
