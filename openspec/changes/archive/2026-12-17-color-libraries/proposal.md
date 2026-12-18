# Color Libraries (Adobe Color Books)

## Why

The color picker still disables its **Color Libraries** button: Photoshop CS6
opens a **Custom Colors** dialog there for spot-color books (PANTONE, TOYO,
TRUMATCH, FOCOLTONE, HKS, DIC, ANPA-COLOR). Issue #600's web-safe/gamut alerts
and picker preference shipped earlier; the remaining gap is the spot-book
picker and its `.acb` reader (`docs/dev/doc-code-parity-gaps.md` CLR-3).

The project's provenance policy (OVR-004) does not allow bundling Adobe or
third-party color-book data without a legal review. This change therefore reads
user-supplied Adobe Color Book (`.acb`) files and ships only independently
authored sample books.

## What Changes

- Add a `pictura_color::library` decoder for Adobe Color Book (`.acb`, `8BCB`
  version 1) RGB, CMYK and Lab books, with dummy-record skipping, UTF-16BE
  header strings, localization-key resolution, and the optional CS-era
  `spflspot`/`spflproc` tail.
- Add a shared spot-book registry to the app bridge: bundled independently
  authored sample books, `.acb` import, entry listing with sRGB values, and
  nearest-Lab lookup.
- Add the `ColorLibraryDialog` (Custom Colors) with book selection, ink-number
  search, patch list, preview, Load Book, OK/Cancel, and an empty state.
- Wire the picker's **Color Libraries** button to the dialog, apply the chosen
  entry's color, and keep the book/ink/name metadata until a manual edit clears
  it.
- Update the parity register, `PARITY.md` and `ROADMAP.md` for P-CLR-19.

## Capabilities

- `color/color-libraries` (new): Adobe Color Book decoding, the shared
  spot-book registry, and the picker's Color Libraries dialog.
