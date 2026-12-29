# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Match Color follows a continuous gesture | Press near the right end of each track and drag left | Slider and field agree before release and stop on release | `tst_match_color::slidersAreLaidOutWithTheirFields` |
| Direction follows the style | Seek between both ends for both orientations with RTL and each inversion setting | Values reach the corresponding limits | `tst_shared_widgets::grooveSeekingFollowsStyleDirection` |
| Handle drag keeps its offset | Press off-center and move by 25 pixels | No initial jump, correct displacement and normal key and wheel input | `tst_shared_widgets::grooveSeekingPreservesNativeHandleDrag` |
| Deferred tracking | Disable tracking, press and drag, then release | Handle moves while held and one value change occurs at release | `tst_shared_widgets::seekWithTrackingDisabled` |
