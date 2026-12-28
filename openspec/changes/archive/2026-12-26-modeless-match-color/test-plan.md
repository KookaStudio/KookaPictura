# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| Interact with Info during Match Color | Trigger the menu, scroll Info, open its readout menu, sample and change preview | Panel responds while dialog remains open, readout reflects preview | `tst_match_color::modelessInfo`, `tst_match_color::canvasFeedback`, `tst_match_color::tiledSourceClickKeepsTarget` |
| Match layers within one document | Select the current document and switch between Merged and a named layer while previewing | Unchanged source statistics and independent target commit | `tst_match_color::currentDocumentSource` |
| Invalidate a modeless target | Edit, switch, replace or close a previewing target | Sampler and preview end, edits and other documents survive | `tst_match_color::targetLifetime`, `tst_match_color::otherToolTakesOver`, `tst_match_color::cancelRestoresExactly` |
| Render the Info scroll area | Render the viewport and content | Background matches the panel token | `tst_match_color::infoSurface` |
