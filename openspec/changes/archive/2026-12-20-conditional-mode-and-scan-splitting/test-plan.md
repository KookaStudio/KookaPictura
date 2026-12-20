# Test plan

| Scenario | Steps | Expected result | Coverage |
| --- | --- | --- | --- |
| cm_record | Record a conditional change using a subset of source modes and a target. | Exactly one step retains the settings. | `tst_conditional_mode_change::recordSettings` |
| cm_match | Play the step with a matching document mode. | The target conversion is invoked. | `pictura-script::conditional_mode_match`, `tst_conditional_mode_change::matchingPlaybackConverts` |
| cm_skip | Play it with a nonmatching mode followed by another step. | Mode remains unchanged and playback continues. | `pictura-script::conditional_mode_skip` |
| cm_roundtrip | Save and reload a set containing the step, then play it against matching and nonmatching modes. | Source set and target survive and playback follows them. | `pictura-script::conditional_mode_roundtrip` |
| cs_split | Invoke on a generated scan containing two tilted photos with connected outlines, asymmetric textured interiors including disconnected foreground islands, and uniform gaps. | Separate outputs preserve markers, angle within 2 degrees and dimensions within 3 pixels. | `tst_crop_straighten_photos::splitPhotos`, `pictura-ops::detects_tilted_textured_photos` |
| cs_selected | Select one photograph on the generated scan and invoke with Alt/Option. | Only that photo is separated. | `tst_crop_straighten_photos::selectedPhoto` |
| cm_failure | Play a step with an unavailable target. | Playback reports error and the document is unchanged. | `tst_conditional_mode_change::unavailableConversion` |
| cs_ambiguous | Select both generated photos and invoke with Alt/Option. | Failure is reported and no output is opened. | `tst_crop_straighten_photos::ambiguousSelection` |
| cs_failure | Invoke on a uniform scan without candidates. | Failure is reported and source and tabs remain unchanged. | `tst_crop_straighten_photos::noCandidates` |
| cm_same | Play a matching step targeting the current mode. | It continues without changing the document. | `tst_conditional_mode_change::sameMode` |
| cm_no_document | Play the step without an active document. | Playback reports error. | `tst_conditional_mode_change::noDocument` |
| cm_refreshed | Play a mode-changing step followed by the conditional. | The conditional sees the new mode. | `tst_conditional_mode_change::refreshedFacts`, `tst_conditional_mode_change::existingConditionalUsesActualMode` |
| cm_special | Play conversions to Bitmap, Indexed and Multichannel on eligible documents. | Each uses its matching conversion path. | `tst_conditional_mode_change::specialModeDispatch` |
| cm_not_recording | Invoke the command without recording. | No action is changed. | `tst_conditional_mode_change::outsideRecording` |
| cs_no_selection | Invoke with Alt/Option without a selection and with a nonintersecting selection. | Both report failure and open no documents. | `tst_crop_straighten_photos::noSelection` |
| cs_rollback | Inject a failure while staging the second output. | Neither output opens and source and tabs remain unchanged. | `tst_crop_straighten_photos::stagingFailure` |
| cs_memory | Pin the governor with no room, then inject detector and second-output failures under adequate room; retry after each injection. | Each refusal leaves source and tabs unchanged; immediate retries produce both outputs. | `tst_crop_straighten_photos::memoryRefusal`, `tst_crop_straighten_photos::detectorMemoryRefusal`, `tst_crop_straighten_photos::outputMemoryRefusal` |
| cm_indexed_transparency | Play an Indexed target on a transparent RGB document. | Indexed output remains transparent. | `tst_conditional_mode_change::indexedPreservesTransparency` |
| cs_complex_stack | Add nested groups to a scan and constrain memory before preparation. | The command refuses the complex stack before rendering and preserves source and tabs. | `tst_crop_straighten_photos::complexStackRefusedBeforeComposite` |
| cs_candidate_limit | Detect generated scans with 256 and 257 separated threshold components. | Detection accepts all 256 candidates at the limit and refuses the 257th before pairwise containment. | `pictura-ops::rejects_excessive_candidate_count` |
