## Context

A converted CMYK document keeps `ColorMode::Rgb` as its working mode and records
CMYK as `source.mode()`. Place (`place_file` in `impl_layers_smart_object.rs`)
builds an RGB smart-object payload from the decoded pixels, so compositing shows
them unmapped. The save encodes the composite to CMYK through resource 1039, and
the reopened document displays the stored composite that encoding decodes to,
while a fresh composite (what `sample_argb` reads) still shows the unmapped
smart object. Both readings in the issue follow from that.

## Decisions

- **Map at Place, before the payload.** A new
  `pictura_render::placed_rgba_in_document_mode(doc, rgba)` round-trips the RGB
  through `encode_source_mode(Cmyk, ..)` with `document_cmyk_profile(doc)`, the
  function the mode conversion uses, so placed and converted pixels follow one
  rule. Alpha is unchanged. `place_file` calls it after the incoming-profile
  conversion.
- **The payload stays RGB.** A CMYK payload would need the smart-object
  renderer to decode CMYK, which is a wider change.
- **Conversion options.** Dither is off, as `ensure_stores` uses at save, so the
  mapping is deterministic.

## Risks

- Placed pixels lose their out-of-gamut values in the embedded source; Convert
  to Smart Object or a later mode change back to RGB cannot recover them. This
  matches what Image > Mode > CMYK does to existing layers.
- The profile round trip is not idempotent near the gamut edge: the save
  re-encodes the mapped composite, so the reopened stored composite sits one
  more round trip away (pure red: (228, 30, 22) before saving, (225, 38, 24)
  after reopening). It does not accumulate over later saves, because the smart
  object still renders the mapped colour. Exact parity needs retained plates
  for placed content and is tracked in #1962.
