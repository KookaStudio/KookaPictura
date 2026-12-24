| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| [heal_live] | Alt-sample a texture, press, move, cancel with Escape, switch tools and repeat through release. Continue across several preview tiles. | Live repair appears, cancellation restores pixels and release records one state. | tst_healing_options::liveSampledRepair, tst_healing_options::longRepairKeepsEarlyPatches |
| [heal_distant] | Sample a distant donor and compare it with a contiguous reference solve. | All output pixels match. | pictura-paint::distant_healing_matches_contiguous_window, pictura-paint::healing_solver_matches_serial_sweeps |
