# Design

## Context

Engine codecs already cover the formats that Qt reads only through optional
plugins: WebP, PICT, PCX and JPEG 2000. JPEG 2000 is the closest model for
AVIF:

- `is_jpeg2000` detects the signature before the probe.
- `decode_jpeg2000_document` builds an 8-bit or 16-bit Gray or RGB document
  with native source planes.
- The open job applies the incoming profile policy.
- `SaveKind::Jp2` writes from `doc.source.planes()` after the save path's
  `refresh_native_composite`.

Save As routes through the format catalog (`save/format.rs`), the typed
`SaveOptions`, and a C++ options dialog keyed by `SaveFormatKind`.

AVIF is an HEIF (ISOBMFF) container holding AV1 intra frames. The CR3 reader
has a private box walker. The AVIF reader needs `meta`-box semantics that CR3
does not use (`iloc`, `iinf`, `iref`, `iprp`), so it gets its own small walker.

## Goals / Non-Goals

**Goals**

- Open still AVIF files at native depth:
  - 8-bit opens as 8-bit;
  - 10-bit and 12-bit open as 16-bit, scaled exactly with
    `v * 65535 / max`, rounded.
  - Gray or RGB, with straight alpha.
- Save Gray or RGB at 8 bits, or at 10 bits from a 16-bit document, with
  quality 0–100, speed, near lossless, and 4:4:4 or 4:2:0 chroma.
- Carry ICC, EXIF and XMP both ways.
- Use no Qt plugin and no C library, and build without `nasm`.

**Non-Goals**

- Image sequences (`avis` files that have no still primary item).
- Layered or progressive selection: the decoder outputs the highest layer.
- Depth, gain-map and HDR tone mapping.
- Writing grids or 12-bit output, and Export As.

PQ and HLG files keep their code values. They are tagged with a
transfer-curve profile and are not tone mapped.

## Decisions

### Container read (`avif/container.rs`)

- **Brand check.** `ftyp` must carry the major or a compatible brand `avif`,
  or `avis` together with a still `pict` primary item.
- **Boxes parsed.**
  - `meta`: `hdlr` must be `pict`, plus `pitm`, `iloc` (versions 0–2,
    construction methods 0 `file` and 1 `idat`), `iinf`/`infe` (versions 2–3),
    and `iref` (`auxl`, `prem`, `dimg`, `cdsc`).
  - `iprp`/`ipco`/`ipma` properties: `ispe`, `pixi`, `av1C`, `colr` (`nclx`,
    `prof`, `rICC`), `auxC`, `irot`, `imir`, `clap`.
- **Bounds.** Every offset and length is checked. Box nesting is bounded. Item
  extents are bounded by the file. Unknown essential properties are refused.
- **Alpha.** The alpha item is the `auxl` reference whose `auxC` URN is
  `urn:mpeg:mpegB:cicp:systems:auxiliary:alpha` or
  `urn:mpeg:hevc:2015:auxid:1`. With `prem`, colour is un-premultiplied after
  decode.
- **Grid.** A `grid` primary item is decoded tile by tile through its `dimg`
  references and stitched into the output size. Every tile must share one
  format.
- **Metadata.** Exif items (`cdsc`, with the 4-byte TIFF header offset) and
  `mime` XMP items (`application/rdf+xml`) become image resources, through
  the same `frame_image_resource` path JP2 uses.
- **Budget.** Dimensions are checked against `ImageBudget` from `ispe` (or the
  grid output size) before any decode allocation, and again after decode.

### AV1 decode (`avif/decode.rs`)

- `rav1d` is reached through its dav1d-compatible C ABI: `dav1d_open`,
  `dav1d_send_data`, `dav1d_get_picture` and `dav1d_picture_unref`. The calls
  sit in one module, each `unsafe` block with a `// SAFETY:` note.
- Settings: `max_frame_delay = 1`, `all_layers = 0`, `n_threads = 0` (auto),
  `apply_grain = 1`.
- The picture planes (I400, I420, I422 or I444, at 8 or 16 bits per sample)
  are copied out, and then the picture is unreferenced.
- Colour conversion:
  - YUV to RGB uses the `nclx` matrix (BT.601, BT.709 or BT.2020 NCL;
    identity for GBR) and its range. Unspecified uses BT.601 full range, as
    libavif does.
  - Chroma is upsampled bilinearly, with centred 4:2:0 positions.
  - Alpha range comes from its own sequence header.

### Colour

- An ICC profile from `colr prof` or `rICC` is handled by the incoming profile
  policy, as for JP2; the JP2 policy code is shared.
- Without an ICC profile, a CICP pair that is not sRGB builds a profile with
  the new `pictura_color::Profile::from_cicp(primaries, transfer)`:
  - primaries 1, 9 or 12 (BT.709, BT.2020, Display P3);
  - transfers 1, 6, 14 and 15 (BT.709 curve), 4 (gamma 2.2), 5 (gamma 2.8),
    8 (linear), 13 (sRGB), 16 (PQ, tabulated) and 18 (HLG inverse OETF,
    tabulated).
- Unspecified or unsupported CICP values open as untagged.

ponytail: the HLG system OOTF and the PQ mastering metadata are ignored, so HDR
content is tagged, not tone mapped.

### Encode (`avif/encode.rs`, `avif/writer.rs`)

- `rav1e` runs with `still_picture = true`, at the chosen speed (0–10, default
  6). Quality q maps linearly to quantizer `255 * (100 - q) / 100`.
- Chroma sampling is 4:4:4 or 4:2:0. A Gray document is monochrome (4:0:0).
- RGB is converted to BT.601 full-range YCbCr, with box-filtered 4:2:0 chroma
  when 4:2:0 is chosen.
- **Near Lossless.** The finest quantizer with the identity matrix (`nclx`
  MC 0, GBR) and 4:4:4; a Gray document uses 4:0:0. rav1e 0.8 clamps the
  quantizer index to at least 1 and codes no lossless AV1, so round trips are
  within one step per sample at the written depth, not exact. The owner chose
  to ship this as Near Lossless; true lossless waits for an encoder with
  quantizer index 0 (#1838).
- **Depth.** An 8-bit document writes 8-bit. A 16-bit document writes 10-bit
  from its native planes, rounded as `(v * 1023 + 32767) / 65535`. Other
  depths and modes write the 8-bit RGB composite, as WebP does.
- **Alpha.** Encoded as a separate monochrome item at the same depth, quality
  and speed, linked by `auxl`, with straight alpha.
- **Container.**
  - `ftyp` brands: `avif`, `mif1`, `miaf`, and `MA1B` (or `MA1A` with 4:4:4
    10-bit).
  - `meta` boxes: `hdlr`, `pitm`, `iloc`, `iinf`, `iref`, and `iprp` holding
    `ispe`, `pixi`, `av1C` (from the sequence header), `colr nclx` (full
    range) and `colr prof` (when a profile is embedded), plus `auxC`.
  - The payloads go in `mdat`.
- **`nclx` primaries and transfer.** sRGB values (1/13) when the embedded
  profile, or with none embedded the working profile, is sRGB or absent.
  Unspecified (2/2) otherwise. Pixels are not converted for the label.
- **Metadata items.** EXIF and XMP from the document's image resources are
  written as `Exif` and `mime` items linked by `cdsc`.
- The profile follows the existing Embed Color Profile choice: the AVIF row
  has `FLAG_OFFERS_PROFILE`.

ponytail: a single coded item is written at any size. A decoder that enforces
AV1 level limits may refuse frames larger than 16384 × 8704; writing grids
lifts this.

### Routing

- `pictura_codec::is_avif` is checked before the probe in the open job, the
  revert path and `decode_import` (Place), as JPEG 2000 is.
- The source format is `avif`.
- Save goes through `SaveKind::Avif` (wire code 15) and `SaveFormat::Avif`
  (catalog id 18, aliases `avif`).
- `SaveOptions` gains `avif_quality`, `avif_speed`, `avif_lossless` and
  `avif_chroma444`, parsed from the dialog JSON key `avif`.
- The save memory gate charges the encoder's working set: source planes, YUV
  planes and the encoded output.
- In C++: `SaveFormatKind::Avif` and an `AvifOptionsDialog` (Quality slider
  and spin box, Speed slider, Near Lossless check box that disables quality and
  chroma, and Chroma 4:4:4/4:2:0), plus an Open dialog filter and an Open As
  row.
- `import_save_save.cpp` sits at its 1200-line cap, so the options-dialog
  switch moves unchanged into `import_save_format_dialog.cpp` first.

## Risks / Trade-offs

- **Untrusted container and AV1 data.** Bounded parsing, the budget is checked
  before allocation, rav1d is a memory-safe Rust port, and malformed and
  truncated fixtures are tested.
- **`unsafe` C-ABI calls.** They sit in one module, use owned buffers only,
  and the picture is always unreferenced on every path.
- **Encode speed.** rav1e without assembly is slower than libaom. The default
  speed is 6, and saves already run on the save worker with progress.
- **Oracle independence.** Fixtures are made by ffmpeg with libaom, a
  different encoder, from formula PNGs. Pillow (libavif with dav1d or aom)
  decodes our output when it supports AVIF. The tests self-skip otherwise.
