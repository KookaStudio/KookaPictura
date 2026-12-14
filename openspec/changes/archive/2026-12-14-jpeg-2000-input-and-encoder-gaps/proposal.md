# Proposal

## Why

#1508 shipped standalone JPEG 2000 read/write for unsigned 8/16-bit Gray and
RGB JP2/J2K. `P-FMT-22` stays **Partial** because every other Part 1 layout is
refused rather than silently mis-decoded. #1727 asks for the refused/degraded
cases to be closed or made explicit, and for the encoder transform to stop being
coupled to the lossless rate.

Most accepted-input ceilings are already enforced by the decoder predicates but
are not pinned by a named regression test, so a future refactor could remove
them without a failure. The one real behavioral gap is the encoder: the
reversible 5/3 and irreversible 9/7 transforms are inferred from
`lossless && wavelet`, so a reversible transform at a lossy rate and an
irreversible transform at a lossless rate cannot be expressed even though the
options dialog offers both.

## What Changes

- Add named regression tests that pin the refusal of nonzero (whole-image and
  per-component) origin, subsampled 4:2:2 and 4:2:0 components, signed colour
  and alpha samples, and SYCC/CMYK/CIELab colour, so those ceilings cannot
  regress silently.
- Make the reversible 5/3 and irreversible 9/7 transforms selectable
  independently of the lossless/lossy rate. `Automatic` keeps the current
  behavior (reversible when lossless, irreversible when lossy); `Reversible`
  and `Irreversible` are honored regardless of the rate.
- Let the JPEG 2000 options dialog express the irreversible transform while
  Lossless is checked instead of forcing the wavelet choice back to Automatic.
- Restate the accepted-input ceilings and the independent transform choice as
  OpenSpec requirements, and refresh `P-FMT-22` and the ROADMAP line to match.

## Capabilities

### Added Capabilities

- `interop/jpeg-2000-file-io`: explicit accepted-input ceilings and
  independent reversible/irreversible transform selection.

## Impact

`pictura-codec` (JPEG 2000 writer and tests), `pictura-app` (options dialog and
Qt test), `openspec/specs/interop/jpeg-2000-file-io`, `PARITY.md` and
`ROADMAP.md`.

No new dependency. The openjp2 encoder already exposes the reversible flag, so
the change is a selection rule and a test, not a codec change. Signed,
subsampled, nonzero-origin and non-Gray/RGB input stay refused; this change
does not add decode support for them, and it does not claim CS6 quality-slider
parity, 32-bit samples, or Part 2/Part 6 containers.
