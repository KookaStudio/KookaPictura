# Design: gray-spot-working-profiles

## Context

`PictureViewRust` already holds `cmyk_policy`, `gray_policy`, `working_gray`, and
`working_spot` (set by `set_color_settings_profiles`). `OpenOptions` carries one
`policy` and `working_cmyk`. `read/normalize.rs` returns Grayscale documents
untouched, and `icc::apply_icc_policy_with_options` only acts on RGB. Display
paths all call `pictura_codec::buffer_to_srgb(doc, buf)`, which converts an RGB
`working_profile` to sRGB through a cached transform. Grayscale documents
already store a Gray ICC in `source.working_profile` for JPEG 2000 and AVIF
saves. Multichannel plate previews are built by `multichannel_preview(doc)`,
called from open, channel edits, geometry refreshes, and the mode split.

## Decisions

- **Per-model policy.** `OpenOptions` gains `cmyk_policy: Option<Policy>`,
  `gray_policy: Option<Policy>`, and `working_gray: Option<Vec<u8>>`. `None`
  follows `policy`, so library callers keep their behaviour. The app fills all
  three from the view. The one-shot warning override (`open_policy_override`)
  replaces the policy of whichever model the file has. The raster path takes
  the same set.
- **A Grayscale document's profile.** It lives where an RGB one does:
  `source.working_profile` plus resource 1039. Preserve sets both from the
  embedded Gray profile. Convert transforms the composite, layer channels, and
  any 16-bit native store from embedded Gray to working Gray with lcms2
  (`convert_space` / `convert_space_16`), tags the working Gray, and records the
  original in `original_profile`. An untagged file under Convert is left
  untagged, as CS6 does. Off removes 1039 and records nothing.
- **Working spaces registered with the codec.** Display and ink previews run in
  codec and render code that has no view. Color Settings is application-wide,
  so the app registers the working Gray and Spot profiles once:
  `pictura_codec::set_working_spaces(gray, spot)`, a process-wide
  `RwLock` slot, like the colour-picker slot. An untagged Grayscale document
  displays through the registered working Gray, and `multichannel_preview` and
  the PDF writer read the registered dot gain. With nothing registered, the
  gray display is identity and the dot-gain curve is identity, so library
  behaviour and existing goldens are unchanged. Tests that register a space
  serialise on a test lock and restore the default afterwards.
- **Gray display.** A new `display_to_srgb` adds a Grayscale branch in front
  of `buffer_to_srgb`, and only the canvas and on-screen previews call it; save,
  export, GIF, Indexed preview, and print keep `buffer_to_srgb`, so written
  gray values do not change. A 256-entry lookup table maps the profile's gray
  to sRGB through lcms2 (relative colorimetric), applied to the gray plane of a
  flat document's one-plane stored composite or to the three equal channels of
  a composited frame. The table is cached by profile bytes, as the RGB
  transform is. The gray profile is the document's `working_profile`, else the
  registered working Gray.
- **Mode conversions.** `convert_mode_with_profiles` gains
  `working_gray: Option<&Profile>`. When it is present, RGB → Gray reads the
  RGB planes through the document's RGB profile (sRGB when untagged) into the
  working Gray, 8-bit by `convert_space` and 16-bit native by
  `convert_space_16`. Gray → RGB converts the gray plane from the document's
  Gray profile (else the working Gray) to sRGB. The result of RGB → Gray is
  tagged with the working Gray; Gray → RGB clears the profile, so the document
  is in the sRGB working space. Without `working_gray`, the luma and replication
  paths stay byte-identical. 32-bit stores and the Bitmap/Indexed thresholds
  keep luma.
  ponytail: approximate. ACE's gray conversion is unpublished; lcms2 relative
  colorimetric stands in.
- **Assign/Convert for Grayscale.** The dialog takes the document's model. For
  Grayscale it lists Gray profiles from the existing profile catalogue
  (`profiles.rs`, built-ins plus installed when present) by catalogue id.
  New bridges: `assign_profile_id` and `convert_profile_id_with_options`, plus
  a matching preview. The codec gains `assign_gray_profile` and
  `convert_gray_document_with`. A cross-model destination is refused.
- **Dot gain.** The Spot profile's curve gives a 256-entry lookup from ink
  amount `a` to `1 − S(1 − a)`, where `S` is the lcms2 conversion of the
  Spot profile's gray to sGray. The previews already blend in sRGB-encoded
  values, so Dot Gain 20% (gamma 2.2) is close to neutral, higher gains darken
  and lower gains lighten. The Multichannel preview applies it to each plate's
  ink amount before the filters multiply. The PDF writer applies it to the
  Duotone preview amount and leaves the spot `Separation` tint linear, because
  its lookup is the written ink. The stored samples and the PDF's ink values
  are never changed. The codec functions take the curve and the working Gray as
  explicit arguments in `_with` variants; the plain functions read the
  registry, and unit tests use the explicit variants.
  ponytail: approximate; Adobe's dot-gain display is unpublished.

## Risks / Trade-offs

- Changing the working Gray or Spot does not re-render the already-built
  Multichannel previews until their next refresh. The gray display reads the
  registered profile on each present, so it updates on the next repaint.
- App RGB → Gray results change: Gray Gamma 2.2 differs from luma. The app
  expectation in `tst_image_mode` moves to the colorimetric value; the library
  luma tests are unchanged.
- JPEG 2000/AVIF gray files under Convert now stay Grayscale. Their test
  expectation changes with this behaviour.
