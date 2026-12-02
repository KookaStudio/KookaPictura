# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `sw_mode_layout` | Mark the first swatch and cycle the five menu modes, then Ctrl-click in a list | Each mode has the correct geometry and marks the same swatch, and the modifier still sets the background | `tst_swatches_panel::displayModesPreserveSelection` |
| `sw_mode_persists` | Select Large List from the panel menu and reconstruct the window from profile state | Large List is active and checked, with the same swatch order | `tst_swatches_panel::displayModePersists` |
| `sw_panel_rename` | Import a named non-RGB swatch, double-click it, edit its name, and reopen the store | The live ID stays stable, and the new name, color, order and native color data survive reopening | `tst_swatches_panel::renamePreservesNativeSwatch` |
| `sw_panel_rename_cancel` | Double-click a swatch, type another name, then cancel | The first swatch is unchanged | `tst_swatches_panel::renameCanBeCancelled` |
| `sw_library_append_replace` | Use panel library commands with distinct ACO and ASE fixtures and exercise Cancel and Discard | Load appends, Cancel preserves the list, Discard replaces it with the ASE entries | `tst_swatches_panel::librariesAppendAndReplace` |
| `sw_library_save_before_replace` | Choose Save before replacing, first cancel the save picker and then use a writable ACO destination | The cancelled save leaves the panel intact and the successful save contains the entire prior set | `tst_swatches_panel::replaceSavesPreviousLibrary` |
| `sw_library_save_formats` | Save Swatches and Save For Exchange, then decode the files | Correct extensions and readable ACO/ASE records with the same names and colors | `tst_swatches_panel::saveFormats` |
| `sw_library_named_reset` | Add a library while the window is open, reopen the panel menu, then try Reset from the panel and context menus | The library names expose both actions, Cancel keeps the list, and Append restores the defaults alongside it | `tst_swatches_panel::namedLibrariesAndReset` |

| `sw_library_stale_and_failed` | Change the live store while the save chooser is open, then force a save publication failure in a separate attempt | Neither replacement can overwrite the current list | `tst_swatches_panel::replaceRefusesStaleOrFailedSave` |

| Native application exchange | Open a saved ACO in Photoshop and a saved ASE in Photoshop or Illustrator, then inspect the swatch names and colors | Each file appears as a readable, usable swatch library | manual: requires Adobe applications and their native library readers |
