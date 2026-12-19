# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| `mx_dab_size_input` | Paint dry dabs with low and high input for each configured device size control. | The stronger input paints a wider dab in both modes. | `pictura-paint::mixer_dab_size_uses_device_control` |
| `mx_load_tip_coverage` | Alt-click with a narrow tip covering transparent pixels and opaque color outside the tip. Repeat over a covered color beside an uncovered color. | The first sample preserves the load and the second contains only the covered color. | `tst_mixer_brush::loadUsesTipCoverage` |
| `mx_load_banded` | Alt-click a large tip over an opaque image. | The carried load is at most 64 pixels per side and retains the sampled color. | `tst_mixer_brush::largeLoadRemainsCompact` |
