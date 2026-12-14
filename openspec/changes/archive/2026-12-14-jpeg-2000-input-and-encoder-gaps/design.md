# Design

## Context

`native.rs` reads the SIZ grid origin and refuses a nonzero whole-image origin
(`native.rs:73`), and its per-component geometry predicate refuses
`dx`/`dy != 1`, `x0`/`y0 != 0` and dimensions that do not match the image
(`native.rs:161-170`). `sample()` refuses `sgnd != 0`, a precision outside
1..=16, and out-of-range samples (`native.rs:21-46`). `boxes.rs::profile_color`
accepts only enumerated sRGB (16), grayscale (17), or a matching Gray/RGB ICC;
SYCC (18), CMYK (12) and CIELab (14) fall through to `None`.

`write.rs:73` derives `irreversible = !lossless && wavelet != 1`. The dialog
compensates by forcing the wavelet combo back to Automatic and disabling the
irreversible item while Lossless is checked
(`jpeg2000_options_dialog.cpp:417-419`), so an irreversible transform at a
lossless rate cannot be expressed.

## Goals / Non-Goals

**Goals**

- Pin every accepted-input refusal named by #1727 with a test that fails if the
  predicate is removed.
- Select the reversible 5/3 and irreversible 9/7 transforms independently of the
  lossless rate, from the codec API and the options dialog.
- Keep the accepted input set unchanged: no new decode formats.

**Non-Goals**

- Decoding subsampled, signed, nonzero-origin or SYCC/CMYK/CIELab input.
- Part 2 JPX or Part 6 JPM support.
- CS6 quality-slider parity, 32-bit samples, or signed/subsampled encoding.
- Changing the default output: `Automatic` keeps today's bytes.

## Decisions

### Transform selection

- `jpeg2000_wavelet` keeps its three values: `0` Automatic, `1` Reversible 5/3,
  `2` Irreversible 9/7.
- The writer maps `1` to reversible, `2` to irreversible, and `0` to
  `!lossless`. This preserves every existing default and makes both explicit
  choices independent of the rate.
- The dialog stops forcing and disabling the irreversible item, so the selected
  transform is whatever the user chose. `Lossless` still controls the rate
  (lossless allocation), not the transform.

### Accepted-input ceilings

- The refusal predicates already exist. The change adds fixtures/tests rather
  than new predicates.
- Subsampled fixtures are encoded in-test with the openjp2 encoder using
  per-component `dx`/`dy`, so the decoder reaches the geometry predicate with a
  valid codestream instead of failing during packet decode.
- The signed fixture uses a signed component in a valid codestream; the
  signed-alpha case uses a four-component JP2 whose alpha component is signed.
- Nonzero origin is exercised through the SIZ grid origin; a per-component
  origin is derived from it, so refusing the image origin is the same guard.
- Colour ceilings mutate the `colr` enumerated colourspace of a valid fixture to
  SYCC (18), CMYK (12) and CIELab (14).
- JPX/JPM brands are already covered by `jpeg2000_container_brands`; the change
  keeps that ceiling and records it in `P-FMT-22`.

## Risks / Trade-offs

- Irreversible + Lossless writes a near-lossless file. That is the point of the
  independent choice, and the spec already says lossless output does not claim
  CS6 quality-slider parity. The dialog label is unchanged; the transform combo
  is the control that selects this.
- Generating subsampled fixtures in-test depends on the openjp2 encoder
  honoring `dx`/`dy`. Its own test suite encodes and decodes subsampled
  components, so this is supported.
