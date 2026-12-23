# Design: psd-color-samplers

## Observed layout

From seven PSDs saved by Photoshop CC 2015 (16.0.0): two, four, and ten
samplers; RGB 8-bit, RGB 16-bit, and CMYK documents; samplers set to the
default, RGB, HSB, CMYK, Lab, Grayscale, and Total Ink readouts at 8- and
32-bit. All integers are big-endian.

**1073, color samplers (version 3)**

| Bytes | Field |
|---|---|
| 4 | version, 3 |
| 4 | record count |
| 14 × count | records |

Each record:

| Bytes | Field | Observed |
|---|---|---|
| 2 | unknown | always `0x000E` (14, the record's own length) |
| 4 | vertical position, IEEE-754 `f32`, document pixels | pixel centre, e.g. 40.5 |
| 4 | horizontal position, `f32` | e.g. 50.5 |
| 2 | readout colour space, signed | -1 default, 0 RGB, 1 HSB, 2 CMYK, 7 Lab, 8 Grayscale, 12 Total Ink |
| 2 | readout depth | the row's 8/16/32-bit setting (8 or 32 observed), whatever the document depth |

**1038, color samplers (legacy, version 1)**

| Bytes | Field |
|---|---|
| 4 | version, 1 |
| 4 | record count |
| 10 × count | records: vertical, horizontal (signed 32-bit, 1/32 pixel), colour space (2) |

Photoshop writes both, with the same samplers in the same order. Record order
is the Info panel's #1, #2 … order. Changing the document's depth or mode keeps
the records unchanged. No record carries a sample size: samplers placed at
Point, 3×3, and 11×11 encode identically apart from position, and changing the
Sample Size changes every existing sampler's reading at once.

The observed IDs match the public file-format specification's colour-space
list where it has one; Total Ink (12) is not in that list. Changing a
sampler's readout does not mark the document modified. Open question: a
sampler set to HSB and 16-bit saved depth 8, so Photoshop may not apply 16-bit
to HSB; Kooka Pictura writes the depth it holds.

## Model

`pictura_core::Marker` gains `readout: SamplerReadout { space, depth }`, used
only for samplers. `space` is a small enum mirroring the Info sampler menu
(`Actual`, `Rgb`, `Hsb`, `Cmyk`, `Lab`, `Grayscale`, `TotalInk`); `depth` is
8, 16, or 32. Codes the file holds outside these read as `Actual` / 8. A
sampler's readout setting is not a history state and does not mark the
document modified, as observed and as CS6 readout changes are specified (`docs/07-color-painting/histogram-and-info.md` Data-model impact).

## Codec

`color_sampler_resources.rs` follows the `guide_resources.rs` pattern:

- `resolve(doc)` (in `resolve_document_resources`) decodes 1073 version 3,
  else 1038 version 1, also when 1073 does not decode. Coordinates floor to
  whole pixels. The first
  `MAX_COLOR_SAMPLERS` records become `doc.annotations` samplers. A malformed
  or unknown-version resource yields no samplers.
- `resources_for_output(doc, section)` compares the document's samplers with
  the stored decode. When they match, the section is returned unchanged, so an
  unedited file, including sub-pixel positions and the 1038 copy, keeps its
  bytes. Otherwise both resources are replaced. The document's samplers are
  written at `x + 0.5`, `y + 0.5`, followed by the stored records beyond the
  first four, re-encoded unchanged. With no document samplers both resources
  are dropped, extras included, matching CS6's Clear, which removes them all.
  When no stored resource decodes, a document with no samplers keeps the
  section, so a newer layout survives an untouched save; placing a sampler
  replaces it.

Extra records keep their stored floats, so a round trip through Pictura does
not move them.

## Info panel

`refreshSamplers` reads each sampler's readout from the document, and the
sampler menu writes it back through `set_sampler_readout`. The per-slot
`colorMode` / `bits` of the sampler `Readout`s become a view of the document.
Deleting #1 therefore moves #2's settings to the new #1. A new sampler, or any
sampler in a switched document, shows its own stored settings.

## Alternatives rejected

- **Keep extras in `Annotations`.** It would make the CS6 cap a display rule
  and leak a file-format concern into core. Re-reading them from the stored
  section at save time keeps the model at four.
- **Write only 1073.** CC 2015 writes both. Writing both keeps older readers
  that only know 1038 working.
