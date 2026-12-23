# Tasks: psd-color-samplers

## 1. Tests first

- [x] 1.1 Codec unit tests in `color_sampler_resources.rs` for `psd_cs_read`, `psd_cs_legacy`, `psd_cs_cap`, `psd_cs_malformed`, `psd_cs_round_trip`, `psd_cs_verbatim`, `psd_cs_extras`, `psd_cs_cleared`.
- [x] 1.2 psd-tools oracle `tests/psd/color_sampler_resource_oracle.rs` (`psd_cs_oracle`).
- [x] 1.3 `tst_info_panel`: rewrite `samplerCellsSettings`; add `samplerSettingsSurviveSave`; adjust `samplerCellsModes` / `samplerCellsDepth` for the Actual Color default.

## 2. Core and codec

- [x] 2.1 `pictura-core`: `SamplerReadout`, `SamplerSpace`; `Marker.readout`; `Annotations::set_sampler_readout`; a unit test that the readout follows the sampler on removal.
- [x] 2.2 `color_sampler_resources.rs`: decode 1073 v3 / 1038 v1, `resolve`, `resources_for_output` with verbatim and extras rules; hook into `resolve_document_resources` and the PSD write chain; drop the annotations `ponytail:` note.

## 3. App

- [x] 3.1 Bridge: `sampler_readout(view, index) -> [space, depth]` and `set_sampler_readout(view, index, space, depth)` (no history state).
- [x] 3.2 `InfoPanel`: sampler menu writes through the bridge; `refreshSamplers` reads each sampler's readout from the document.

## 4. Docs and trackers

- [x] 4.1 `docs/02-ui-ux/panels/info-panel.md`, `docs/07-color-painting/histogram-and-info.md`: record the resource layout and close the serialization-key open question (separate `TASK-ALLOWS-DOCS` commit).
- [x] 4.2 `docs/dev/doc-code-parity-gaps.md` PAN-8: note sampler persistence shipped; review `PARITY.md` / `ROADMAP.md`.

## 5. Verification

- [x] 5.1 One build, then `bash scripts/verify-fast.sh`.
- [x] 5.2 Archive the change (`openspec archive psd-color-samplers`).
