# Persistent colour HUD test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| hud_invocation | Send the shortcut press, right motion over a control and image, following release and native-style mouse context events | HUD stays visible and candidate, foreground, and document are unchanged | `tst_color_picker::hudOpeningGestureDoesNotPick` |
| hud_commit | Left-click shade, left-drag to hue, release and repeat the same pick | Foreground updates once per distinct pick, HUD stays open, and no canvas input or history is emitted | `tst_color_picker::hudGestureCommitsForeground` |
| hud_dismissal | Exercise left outside, right inside, and native-style right outside press, release and context event | All close the HUD and only the outside right click opens the actual brush popup once at the original position | `tst_color_picker::hudDismissalRoutesBrushMenu` |
| hud_eligibility | Invoke with the Move tool and use ordinary right-click with Brush | HUD stays hidden and ordinary events reach the canvas | `tst_color_picker::hudIgnoresOtherInput` |
| hud_native | On Wayland and XCB with GPU compute off, release shortcut, pick by left drag in both modes, hold Space, then open the brush menu with an outside right click | No opening pick, paint or pan, both modes pick while HUD stays open, and a single native brush popup appears | manual: the headless QPA driver does not produce native window-system mouse context and grab timing |
| hud_preference | Choose Hue Wheel in Preferences, reopen Preferences, then exercise the HUD wheel | Choice persists and changes hue by angle | `tst_color_picker::hudWheelPreferencePersists` |
| hud_mode_switch | Press the small switch, pick from the wheel, switch to strip and pick again, and reopen | Both layouts update foreground, switch preserves focus and colour, reopen shows the saved mode | `tst_color_picker::hudModeSwitchKeepsColor` |
| hud_lock | Hold Space across left-drag changes in both axes | The selected component holds and Space causes no pan | `tst_color_picker::hudSpaceLocksLastAxis` |
| hud_sample | Re-press Alt while left dragging to a canvas pixel | Scoped sample is previewed, commits on left release, and leaves HUD open | `tst_color_picker::hudAltSamplesCanvas` |
| hud_cancel | Commit a pick, then cancel a pending new pick with Escape, ungrab, or tool change | Last completed pick remains and cancelled release is consumed | `tst_color_picker::hudCancellationDiscardsCandidate` |
| hud_missing_release | Lose focus with an owned button held, skip its release, then click and rebind | HUD closes and fresh input routes normally | `tst_color_picker::hudMissingReleaseDoesNotBlockNextPress` |
