# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Inspect a target pixel | Select Hand, open Match Color from the menu, hover and click the canvas | Eyedropper cursor replaces Hand and the sampler tracks position and RGB with unchanged history and active tool | `tst_match_color::canvasFeedback` |
| Adjust a sampled pixel | Toggle Neutralize and Preview without moving | RGB follows the preview composite and original | `tst_match_color::canvasFeedback` |
| Finish sampling | Cancel and repeat with OK | Hand cursor and panning return, readout matches final pixels and only OK adds history | `tst_match_color::canvasFeedback` |
