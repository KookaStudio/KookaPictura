# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| qf_colours | Set distinct colours, select a region, invoke each chord and undo; record a shifted foreground fill. | Corresponding colour inside only; one state and undo; action recording retains fill parameters. | `tst_quick_fill::coloursAndSelection`, `tst_quick_fill::recordsFill` |
| qf_whole | Invoke a chord on a layer without a selection. | Eligible area fills and one state records. | `tst_quick_fill::wholeLayer` |
| qf_preserve | Invoke both shifted chords on opaque, partial and empty pixels. | Alpha remains unchanged and empty pixels stay empty. | `tst_quick_fill::preserveTransparency` |
| qf_refusal | Invoke on missing, locked, invalid and unchanged targets. | No history entry. | `tst_quick_fill::refusedTargets` |
| qf_mask | Select a layer mask, invoke both chords with distinct colours and undo. | Expected grayscale values, untouched layer, and restored mask. | `tst_quick_fill::layerMask` |
| qf_quick_mask | Enter Quick Mask with a layer mask selected, invoke both chords with distinct colours and undo. | Expected grayscale coverage restores; layer and mask unchanged. | `tst_quick_fill::quickMask` |
| qf_text | Send chords to an editable field and an active type session on tabbed and floating canvases. | Field and type session perform their existing key behavior; no document fill. | `tst_quick_fill::textOwnership`, `tst_quick_fill::floatingOwnership` |
| qf_tool | Send a claimed chord to a real active tool gesture on tabbed and floating canvases. | Tool performs its existing key action; no fill. | `tst_quick_fill::toolOwnership`, `tst_quick_fill::floatingOwnership` |
| qf_routing | Invoke a chord from a panel and a floating document, send unmodified Backspace, and attempt to assign a reserved chord or load and then remove a pre-existing conflicting assignment. | Fill reaches both workspace contexts; existing deletion behavior and saved assignment are retained, removing it restores the shortcut, and new conflicting assignments are refused. | `tst_quick_fill::workspaceRouting`, `tst_quick_fill::floatingDocument`, `tst_keyboard_shortcuts::workspaceKeysAreRefused`, `tst_keyboard_shortcuts::staleOverrideKeepsKeyUnambiguous` |
| qf_repeat | Send a press followed by auto-repeat events for each chord on an editable target, then undo. | Exactly one Fill state per held chord; one undo restores the target. | `tst_quick_fill::noAutoRepeat` |
