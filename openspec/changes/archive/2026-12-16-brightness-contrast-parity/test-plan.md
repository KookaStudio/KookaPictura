# Test plan

Oracle: the owner's Photoshop output of `bc-ramp.png` (a 256-level grey ramp
plus three colour ramps) at 26 settings, and `bc-layers.psd`. These are
Photoshop-authored, so they are not committed (CONTRIBUTING). The always-on tests
assert hand-picked levels from those tables. The corpus tests read the files
from `PICTURA_BC_CORPUS` and skip when it is unset.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `bc_legacy_math` | Apply 16 of the 21 probed legacy settings (incl. −100/−100, 100/100, 16/100, 0/99, 40/90) to a grey ramp; check listed levels | Each equals Photoshop's value | `pictura-adjust::legacy_matches_photoshop_points` |
| `bc_legacy_pivot` | Legacy 100/66 at pivot 93 and as a layer (127); 100/100 at 93; pivots of ramp, green, subset, nothing | Photoshop's photo values; all white; 128, 117, 5, 128 | `pictura-adjust::legacy_pivot_follows_route`, `pictura-adjust::pivot_is_rounded_mean_luma_of_counted_pixels`, `pictura-adjust::apply_with_pivot_maps_planar_colour_only` |
| `bc_pivot_target` | Legacy 0/50 on a 40/200 layer: right-half section, right-half selection, left half transparent | Section turns white (pivot 120); selection and transparent keep 200 | `pictura-render::legacy_brightness_contrast_pivots_on_the_target_mean` |
| `bc_photo_corpus` | `PICTURA_BC_CORPUS`; legacy 100/66 on `flower.jpg` via dialog, layer, selection | Pivots 93/73; over 90 % exact | `pictura-adjust::legacy_pivot_matches_photoshop_on_a_photo` |
| `bcui_dialog_pivot` | Flat 100 grey; dialog legacy contrast 50; OK | Preview and result stay 100 | `tst_image_adjustments::brightnessContrastLegacyPivotsOnImageMean` |
| `bc_modern_points` | Apply normal settings from −150 to 150 and contrast −50…100 to a ramp; check listed levels | Within each point's tolerance (1; 3 at +110/+150) | `pictura-adjust::modern_matches_photoshop_points` |
| `bc_modern_shape` | Build brightness curves for −150…150 step 5 | Monotone, endpoints fixed, lowering inverts raising within 1 | `pictura-adjust::modern_brightness_is_monotone_and_inverse` |
| `bc_corpus` | `PICTURA_BC_CORPUS=…/bc-probe`; apply each file's setting to `bc-ramp.png` | Legacy exact; normal ≤3 levels, slope-aware | `pictura-adjust::brightness_contrast_matches_photoshop_corpus` |
| `bc_ranges` | 0/0 both modes; legacy 100/−100; normal 150/−50; out-of-range per mode | Identity; in-range applies; out-of-range refused | `pictura-adjust::brightness_contrast_ranges_follow_mode` |
| `bc_native_depth` | Normal and legacy settings on a 16-bit ramp and on the 8-bit ramp | 16-bit scaled to 8 within 1 of 8-bit | `pictura-adjust::brightness_contrast_native_follows_8bit` |
| `bc_gpu_lut` | Ask the GPU router about normal and legacy B/C layers; compare the table to the CPU ramp | Lookup-table route; table equals CPU | `pictura-render::brightness_contrast_routes_through_the_lut` |
| `psdbc_read_cged` | Read layers with zeroed `brit` + `CgEd` (useLegacy false, then true) | `CgEd` values and flag; no `CgEd` left unmodelled | `pictura-codec::cged_brightness_contrast_reads_values_and_flag` |
| `psdbc_read_legacy` | Read a layer with only `brit` 35/0 | 35/0 legacy | `pictura-codec::brit_only_brightness_contrast_reads_as_legacy` |
| `psdbc_photoshop_file` | `PICTURA_BC_CORPUS`; open `bc-layers.psd` | Normal 0/29, legacy 35/0 | `pictura-codec::photoshop_brightness_contrast_layers_decode` |
| `psdbc_write_modern` | Save normal 40/20; read the raw blocks | Zeroed `brit`, then `CgEd` with Brgh 40, Cntr 20, useLegacy false | `pictura-codec::modern_brightness_contrast_writes_zeroed_brit_and_cged` |
| `psdbc_write_legacy` | Save legacy −28/75; read the raw blocks | `brit` −28/75, no `CgEd` | `pictura-codec::legacy_brightness_contrast_writes_brit_only` |
| `bcui_page` | Build the editor page for normal and legacy blocks | brightness, contrast, useLegacy; ranges by mode | `pictura-render::brightness_contrast_page_has_use_legacy` |
| `bcui_toggle` | Set useLegacy on a normal 150/−50 block, then off again | Legacy `brit` 100/−50, then normal `CgEd` 100/−50 | `pictura-render::use_legacy_toggle_switches_form_and_clamps` |
| `bcui_dialog_legacy` | Open the dialog on grey, Brightness 150, check Use Legacy, OK | Clamped to 100, ranges ±100, preview changes, one history state | `tst_image_adjustments::brightnessContrastUseLegacyToggles` |
| `bcui_dialog_labels` | Open the dialog | Labels share a left edge | `tst_image_adjustments::brightnessContrastLabelsAligned` |
| `bcui_panel_legacy` | Add a B/C layer, check Use Legacy in Properties, Undo | Range ±100, legacy layer, Undo restores normal | `tst_properties_panel::brightnessContrastUseLegacyInProperties` |
| Each encoder round-trips through the decoder | Encode every subset kind, decode | Matching variant and values | `pictura-render::encode_decode_round_trips` |
| Out-of-range inputs are clamped | Encode out-of-range values, decode | Boundary values | `pictura-render::encode_decode_round_trips` |
| Visual match against Photoshop | Open flower2.jpg; Brightness/Contrast at 150/100 normal, −28/75 and 94/75 legacy | Looks like the owner's Photoshop screenshots in #1871 | manual: a side-by-side visual check against Photoshop screenshots on the owner's photo |
