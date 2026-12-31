# Asset provenance

Records the origin and license of every asset shipped in the repository, so the
project's provenance posture stays auditable. If you add an asset, add a line
here.

## Desktop and website SVG icons

- The desktop SVG icons are tracked by ID in
  [the app icon map](icons/app-map.json). OpenAI Codex authored
  the final replacement drawings in SVG markup under
  [MIT](../LICENSES/Kooka-Pictura-Icons-MIT.txt).
- The Discord and GitHub links use the Simple Icons v15 brand paths
  under **CC0-1.0**, normalized to the desktop SVG format.
- The desktop SVGs identified as Sol study glyphs in the map are project
  artwork under [MIT](../LICENSES/Kooka-Pictura-Icons-MIT.txt). OpenAI Codex
  authored the SVG geometry using Photoshop CS6 glyphs as visual references
  in a local study. The app copies represent shading through theme-colored
  alpha, and use filled vector outlines where necessary to preserve stroke
  contours. Stroke outlines were produced with Inkscape.
- The [Sol catalog](icon-library/README.md) contains the named non-cursor
  SVG sources from the icon study under the same project MIT terms. The app
  map names the source glyph used by each eligible desktop icon.
- The 27 website icons are synchronized copies of those files and carry the
  [project MIT text](../site/icons/LICENSE.txt) in the site's icon
  directory.
- The tracked review pages display current project and attributed artwork.
  The icon and cursor maps and complete SVG catalogs ship as loose app data.

## Vector cursors

- `cursors/glyphs/f[0-9]+.svg` contains all 240 numbered Sol study cursors.
  OpenAI Codex drew the original vector geometry in SVG markup using CS6
  cursors as visual references in the local study. The bundled copy adjusts
  each SVG's scale and placement by cursor family. The app SVGs use a 32×32 canvas.
  These glyphs are project artwork under [MIT](../LICENSES/Kooka-Pictura-Icons-MIT.txt).
- [The cursor map](cursors/map.json) records the current app binding for each
  logical cursor ID. The library includes the unassigned Sol glyphs for reuse.
- The following supplemental cursors were authored or adapted by OpenAI Codex
  in SVG markup for the app under the same project MIT license.

| Cursor glyph | Artwork source |
|---|---|
| `cursors/glyphs/busy-hourglass.svg` | Workspace pointer with a drawn hourglass for background work |
| `cursors/glyphs/wait-hourglass.svg` | Drawn hourglass for a blocking wait |
| `cursors/glyphs/background-eraser.svg` | Eraser and sampling crosshair |
| `cursors/glyphs/clone-stamp.svg` | Rubber stamp with a lower-left action point |
| `cursors/glyphs/color-picker-target.svg` | Centered color-field target ring |
| `cursors/glyphs/color-replacement-brush.svg` | Brush with opposing color replacement arrows |
| `cursors/glyphs/color-sampler.svg` | The f1017.svg eyedropper with a compact sample marker |
| `cursors/glyphs/count-target.svg` | Precision crosshair with a count marker |
| `cursors/glyphs/customshape-shape.svg` | Customshape outline with a centered action mark |
| `cursors/glyphs/dodge-tip.svg` | Mirrored f1036.svg to align the handle tip with the lower-left hotspot |
| `cursors/glyphs/ellipse-shape.svg` | Ellipse outline with a centered action mark |
| `cursors/glyphs/f1023-compact-867.svg` | Compact alignment of f1023.svg for the current tool hotspot |
| `cursors/glyphs/f1150-compact-796.svg` | Compact alignment of f1150.svg for the current tool hotspot |
| `cursors/glyphs/f1711-compact-846.svg` | Compact alignment of f1711.svg for the current tool hotspot |
| `cursors/glyphs/gradient-sample.svg` | Gradient swatch with a lower-left sampling line |
| `cursors/glyphs/healing-bandage.svg` | Bandage aligned to the healing brush hotspot |
| `cursors/glyphs/horizontal-type-mask.svg` | Type caret inside a dashed mask |
| `cursors/glyphs/line-shape.svg` | Line outline with a centered action mark |
| `cursors/glyphs/note-page.svg` | Document with a lower-left placement corner |
| `cursors/glyphs/paint-bucket-pour.svg` | Open paint pail with a stream ending at the action point |
| `cursors/glyphs/pattern-stamp.svg` | Rubber stamp with a checker pattern marker |
| `cursors/glyphs/polygon-shape.svg` | Polygon outline with a centered action mark |
| `cursors/glyphs/rectangle-shape.svg` | Rectangle outline with a centered action mark |
| `cursors/glyphs/red-eye-target.svg` | Eye with a central treatment point |
| `cursors/glyphs/roundedrectangle-shape.svg` | Roundedrectangle outline with a centered action mark |
| `cursors/glyphs/single-column-add.svg` | Rotated f1475.svg |
| `cursors/glyphs/single-column-remove.svg` | Rotated f1476.svg |
| `cursors/glyphs/single-column.svg` | Rotated f1474.svg |
| `cursors/glyphs/spot-healing-bandage.svg` | Bandage with a dashed treatment ring |
| `cursors/glyphs/straighten-level.svg` | Precision crosshair and spirit level |
| `cursors/glyphs/vertical-type-mask.svg` | Rotated horizontal-type-mask.svg |
| `cursors/glyphs/workspace-arrow.svg` | Shared Sol pointer geometry from f1059.svg |

## UI chrome artwork (`assets/ui`)

- The three `select-chevron*.svg` files use the desktop Sol Down glyph with
  fixed light, dark, and disabled colors, generated by the Python sync tool
  under [MIT](../LICENSES/Kooka-Pictura-Icons-MIT.txt).
- `checkbox-check.svg` is original project artwork released under
  **CC0-1.0 / MIT**.

## Ported code

- The shared panel widgets (`AngleDial`, `RampSlider`, `SpectrumBar`,
  `CurveWidget`), the Swatches grid, the Info/Channels/Properties panel
  slices, and the Brightness/Contrast, Vibrance, Exposure, Hue/Saturation,
  Color Balance, Black & White, Photo Filter (its filter colours), Channel
  Mixer, Levels (with
  its `TriangleSlider`), and Curves dialogs are ported from the upstream photorust tree
  (Source: https://github.com/perfecto25/photorust), relicensed under
  **GPL-3.0-or-later** pending KookaPictura issue #1.

## Raster artwork (`assets/icons`)

- `assets/icons/app.png` — the application icon, 512×512 RGBA. Original project
  artwork (the kookaburra mascot), released under **CC0-1.0 / MIT**. Metadata
  stripped, so it carries no Adobe-tool creator strings. Raster only for now;
  a scalable SVG replacement is planned.
- `assets/icons/app.ico` — the same icon in Windows ICO format
  (256/128/64/48/32/16), generated from `app.png` with ImageMagick, released
  under the same **CC0-1.0 / MIT**.
- `assets/icons/app.icns` — the same icon in macOS ICNS format (512/256/128/64/32
  PNG-backed entries), generated from `app.png` with a Pillow-based packer,
  released under the same **CC0-1.0 / MIT**.

## Screenshots

- `assets/screenshot01.jpg` — a capture of the running Kooka Pictura
  application, used in the top-level `README.md`. Original project artwork
  released under **MIT**. Metadata stripped, so it carries no Adobe-tool
  creator strings.
- `site/assets/carousel-*.jpg` — captures of the running Kooka Pictura
  application by the project owner (December 2026), used in the website's
  screenshot gallery. Converted from PNG to JPEG with metadata stripped.
  Released under **MIT**, like `screenshot01.jpg`.

## Fonts

- `crates/pictura-render/assets/LiberationSans-Regular.ttf` — Liberation Sans,
  **SIL Open Font License 1.1**; license text at
  `crates/pictura-render/assets/LICENSES/LiberationSans-OFL.txt`.
- `assets/fonts/NotoSans-{Regular,Medium,SemiBold,Bold}{,Italic,MediumItalic,SemiBoldItalic,BoldItalic}.ttf`
  — Noto Sans (upright and italic at weights 400/500/600/700), vendored from
  `notofonts/noto-fonts` `hinted/ttf/NotoSans/` at commit
  `ffebf8c1ee449e544955a7e813c54f9b73848eac` (the Google Fonts static-instance
  source; Google Fonts distributes the family only as a variable font). The
  application UI font, embedded via `assets/pictura.qrc` and registered at
  startup. **SIL Open Font License 1.1**; license text at
  `LICENSES/NotoSans-OFL.txt`.
- `site/fonts/PlayfairDisplay-Variable.ttf`,
  `site/fonts/PlayfairDisplay-Italic-Variable.ttf` — Playfair Display
  (variable weight, upright and italic), copyright 2017 The Playfair Display
  Project Authors, vendored unmodified from `google/fonts`
  `ofl/playfairdisplay/` at commit `ba5b6e57f9ba58c967fbe54dafb5eaa12fcc77c9`
  and renamed (the upstream names carry `[wght]`). The website's display
  face. **SIL Open Font License 1.1**; license text at
  `LICENSES/PlayfairDisplay-OFL.txt`.
- `site/fonts/Inter-Variable.ttf` — Inter (variable optical size and weight),
  copyright 2020 The Inter Project Authors, vendored unmodified from
  `google/fonts` `ofl/inter/` at the same commit and renamed. The website's
  body face. **SIL Open Font License 1.1**; license text at
  `LICENSES/Inter-OFL.txt`.
- `assets/fonts/Cantarell-Light.otf` — Cantarell Light, version 0.301,
  copyright 2019 The Cantarell Project Authors
  (https://gitlab.gnome.org/GNOME/cantarell-fonts), copied unmodified from the
  Fedora `abattis-cantarell-fonts-0.301` package's static instance. The start
  screen's "Kooka Studio" line, embedded via `assets/pictura.qrc`.
  **SIL Open Font License 1.1**; license text (the package's `COPYING`) at
  `LICENSES/Cantarell-OFL.txt`.
- `assets/fonts/Cinzel-Black.ttf` — Cinzel Black, version 2.000, copyright 2020
  The Cinzel Project Authors (https://github.com/NDISCOVER/Cinzel), the
  upstream static instance, unmodified. The start screen's "Pictura" wordmark,
  embedded via `assets/pictura.qrc`. **SIL Open Font License 1.1**; license
  text at `LICENSES/Cinzel-OFL.txt`.

## Google Fonts catalogue (`assets/google-fonts/catalogue.json`)

- Generated by `scripts/gen-google-fonts-catalogue.py` from the `METADATA.pb`
  files of https://github.com/google/fonts at commit
  `1179807583d55291a13604e30b6affd988d08bb4` (2026-12-07), in its `ofl/`,
  `apache/` and `ufl/` directories. That repository places each directory's
  files under the directory's licence (SIL OFL 1.1, Apache 2.0, Ubuntu Font
  Licence 1.0).
- The catalogue keeps only factual fields: family and designer names,
  categories, subsets, the licence name and licence file name, file names,
  weights, styles, PostScript names, and variable-axis ranges. It holds no
  font data, descriptions or images.
- No Google Fonts binary is distributed. A font a user installs is downloaded
  from the same commit, with its licence file, into the user's state
  directory, and its licence, source and SHA-256 are recorded there
  (`installed.json`).
- The Qt Test fixture (`tst_google_fonts`) builds its families at run time
  from the bundled Noto Sans and Cinzel faces listed above, renamed.

## Lens Correction catalogues (`crates/pictura-filters/src/distort/lens_correction/*.tsv`)

Both files are regenerated by `scripts/gen-lens-catalog.py` from the sources
below and hold factual columns only: no images, no calibration coefficients.

- `cameras.tsv` — 3,860 camera bodies: make, model, crop factor, sensor size,
  and a fixed lens's 35 mm range and aperture. From
  `leavestylecode/CameraDatabase` `data/camera_data.csv`
  (https://github.com/leavestylecode/CameraDatabase), **MIT License**,
  Copyright (c) 2025 leavestylecode; license text at
  `LICENSES/CameraDatabase-MIT.txt`. The source repository does not say
  where its specifications came from; its fields match DPReview's
  specification sheets, so only facts (names and measurements) are taken.
- `lenses.tsv` — 1,570 lens entries: make, model name, crop factor, and which
  corrections are calibrated. From the lensfun project's lens list page
  (https://lensfun.github.io/lenslist/). lensfun's database itself is
  **CC BY-SA 3.0**; none of its calibration data is copied, only the factual
  names, crop factors, and calibrated/not flags, credited here to the
  lensfun project.

lensfun's database (CC BY-SA 3.0) is **not bundled**. Lens Correction reads the
copy the system or the user installed (`lensfun-data`, `lensfun-update-data`,
`~/.local/share/lensfun`) at runtime (#932). `profiles.txt` holds one synthetic
profile with invented coefficients, and the lensfun files in tests are
synthetic too.

## Camera colour matrices (`crates/pictura-codec/src/dng/camera_matrices.rs`, `camera_jpeg_matrices.rs`)

Generated by `scripts/gen-camera-matrices.py` (#1465). Each XYZ → camera
matrix is a least-squares **fit** computed from published camera spectral
sensitivities, not a copied table; no Adobe, dcraw/LibRaw (`adobe_coeff`) or
Adobe DNG Converter matrix is used. Inputs, none bundled:

- Camera spectral sensitivities, the 190-patch training reflectances, the
  camera alias list and the CIE 1931 colour-matching functions from
  `AcademySoftwareFoundation/rawtoaces-data`
  (https://github.com/AcademySoftwareFoundation/rawtoaces-data) at commit
  `e9b8503cf8a0641f40e5345d9757bde60c15f423`. The camera, training and alias
  files are **Apache-2.0** (camera files by Weta Digital); the colour-matching
  functions are the CIE's (doi:10.25039/CIE.DS.xvudnb9b, **CC BY 4.0**).
- CIE standard illuminant D65 (doi:10.25039/CIE.DS.hjfjmt59, **CC BY-SA
  4.0**), downloaded at regeneration time; CIE illuminant A is computed from
  its Planckian definition.

The output holds only the fitted numbers and camera names.

The Sony ILCE-6300 row (#1525) is an approximate fit to the camera's
embedded JPEG generated by `scripts/sony-raw-calibration.py` and
`scripts/gen-camera-matrices.py`. David Lang's raw.pixls.us catalog entry
[783](https://raw.pixls.us/getfile.php/783) supplied the training capture.
Lior Segev's [979](https://raw.pixls.us/getfile.php/979) supplied the independent
holdout. Both entries are CC0 1.0. The sample URLs, SHA-256 hashes and measured
errors are recorded in `scripts/sony-camera-jpeg-fits.json`.

The table seeds Canon CR2 bodies (#1465), Canon CR3 bodies (#1474), Nikon NEF bodies (#1469) and Sony
ARW bodies (#1470), every body whose sensitivities rawtoaces-data publishes
for those makes, plus the same-sensor aliases rawtoaces-data's own alias list
names. Seven
bodies without published sensitivities reuse a sibling's fitted numbers by
owner decision (#1469, #1865): the D100 (D70), D7100 (D5300), Coolpix P7100
(PowerShot S90), and the EOS 550D, 60D, 1200D and 7D (EOS 600D, the same
18 MP sensor); the basis of each is commented in the generated file.

The DC-GX9 is the only Panasonic body rawtoaces-data covers (#1542). No other
openly licensed sensitivities were found for Panasonic bodies: Physlight
(Apache-2.0) has none, ilia3101/SpectralMeasurements carries no licence, and
the Solomatov & Akkaynak estimates are fitted to Adobe DNG Converter output.
By owner decision the other Panasonic rows are therefore **fitted from the
camera's own rendering**: `scripts/fit-camera-jpeg-matrices.py` maps one
sample file's white-balanced camera RGB to the JPEG the camera embedded in
that same file, and builds the matrix pair from the white-balance presets the
file records. The samples (raw.pixls.us files and owner-supplied files) are
not committed; `scripts/camera-jpeg-fits.json` names each one with its
SHA-256 and the fit's error. These rows reproduce Panasonic's colour
rendering, saturation choices included, so they are approximate and not a
colorimetric calibration.

rawtoaces-data covers no Canon CR3 body beyond the eight #1474 added. By the
same owner decision (#1574) the other CR3 rows are fitted from each body's
own camera JPEG (the CR3's full-size JPEG track) and placed under the Daylight,
Cloudy and Tungsten presets of the file's own colour data; the samples are
the raw.pixls.us files `scripts/camera-jpeg-fits.json` names. Canon's preset
layout per colour-data version was located with ExifTool's public tag
documentation and checked on the samples' recorded temperatures. The EOS R1,
R3, R6 Mark III and PowerShot V1 rows (#1579), and the EOS R8 Mark II, EOS M6
Mark II and PowerShot G7 X Mark III rows (#1583, replacing the M6 Mark II's
and G7 X Mark III's same-sensor proxies) are fitted the same way from
owner-supplied files from dpreview's public sample galleries, also not
committed and named with their SHA-256 in `scripts/camera-jpeg-fits.json`.
The PowerShot G1 X Mark III, a CR2 body, is fitted the same way (#1583) from
an owner-supplied CR2: the camera JPEG is IFD0's full-size strip and the
presets come from the Exif maker note's colour data. The EOS 550D, 60D,
Rebel T5 and 1100D CR2s from raw.pixls.us and an owner-supplied 1100D CR2
were fitted the same way (#1865) and rejected (the 18 MP fits because the
600D's spectral matrices reproduce every 18 MP sample better); they are not
committed and are named with their SHA-256 in
`scripts/camera-jpeg-fits.json`. Two full-size EOS 7D CR2s from raw.pixls.us
checked the 7D's CFA phase and the 600D proxy (#1865); they are not committed
either, and the fit script's self-check holds only a 60-word excerpt of
three files' colour data (numbers, not image content).

Fujifilm RAF files embed no matrix and rawtoaces-data covers no Fujifilm
body. By owner decision (#1473) Fujifilm rows are fitted from each body's own
camera JPEG (the JPEG section the RAF header names) the same way, and placed
under the two white-balance presets the raw directory records (EXIF lights
Standard A and D65), or, for SuperCCD and older EXR bodies without a raw
directory (#1621), the directory records' Fine Weather (`0x2100`) and
Tungsten (`0x2400`) presets; the samples are the raw.pixls.us and
owner-supplied files `scripts/camera-jpeg-fits.json` names, and, for the
X20, S2 Pro, S5000 and X-T2 (#1739), rawsamples.ch and raw-files.com files,
not committed.
Only a JPEG rendered in Provia / Standard at normal saturation is fitted, read
from the Fujifilm maker note (#1622). A body with no such sample takes the
row of a fitted body with the same sensor (`JPEG_PROXIES` in
`scripts/gen-camera-matrices.py`), from public sensor specifications; these
proxies are approximate. The Fujifilm rows are in
`crates/pictura-codec/src/dng/fujifilm_camera_jpeg_matrices.rs`.

## Nikon NEF code tables (`crates/pictura-codec/src/dng/nef_decode.rs`)

The six Huffman code tables of Nikon's compressed NEF (code counts per length
and symbols, for 12- and 14-bit lossy, lossy-after-split and lossless data)
are interoperability constants of the file format: every NEF decoder carries
the same numbers, and no standard publishes them. By owner decision (#1469)
they are taken as format facts; the decoder around them is written in-house
from the format's behaviour and checked against real camera files. No dcraw,
LibRaw or rawspeed code is used.

## Sony ARW coding (`crates/pictura-codec/src/dng/arw_decode.rs`)

The ARW2 block layout, the tone-curve tag and the SR2 private-block cipher (a
key stream seeded by `k × 48828125 + 1` with lagged-XOR feedback) are facts
of the file format, implemented in-house from ExifTool's public
documentation of the Sony tags and observation of real files, by owner
decision (#1470). The decoder was checked by decoding one scene shot
compressed and uncompressed on the same body. No dcraw, LibRaw or rawspeed
code is used.

## Olympus ORF container (`crates/pictura-codec/src/dng/orf.rs`, `orf_meta.rs`)

The headers, the uncompressed packings and the maker-note layouts come from
observation of real camera files (raw.pixls.us, not committed) and ExifTool's
public documentation of the Olympus tags (#1471). Colour uses the matrix each
file embeds, read as camera to sRGB after comparing files with their own
camera JPEGs; it is approximate, and leaves warm tones pink on some early
compacts (SP-350, SP-510UZ, SP-550UZ). No dcraw, LibRaw or rawspeed code is
used in this container reader; the compressed coding below is a separate,
ported module.

## Olympus compressed coding (`crates/pictura-codec/src/dng/orf_decode.rs`)

**Ported code, not an independent implementation.** The AI session that
wrote the ORF container saw a web-search summary quoting fragments of
third-party decoders of this coding, and a separate agent's attempt to
derive it from patents and samples stopped on recognising training memory
of such a decoder; nothing from either was kept. By owner decision (#1535)
the coding is then ported openly from LibRaw 0.22.1 (Source:
https://github.com/LibRaw/LibRaw, tag `0.22.1`, commit
b860248a89d9082b8e0a1e202e516f46af9adb29, file
`src/decoders/olympus14.cpp`): the stream header check, the bit pump, the
adaptive code with its escape, the fine context and the neighbour
predictor. LibRaw is dual-licensed **LGPL-2.1** or **CDDL-1.0**; the port
takes the LGPL-2.1 and is distributed under **GPL-3.0-or-later** as
LGPL-2.1 section 3 permits. The file carries LibRaw's copyright notice
(Alex Tutubalin, LibRaw LLC). The port was checked sample for sample
against LibRaw 0.22.1's raw plane (through rawpy) on 23 compressed files
from 17 bodies, E-410 to OM-1 Mark II, two of them 14-bit (raw.pixls.us and
local samples, not committed).

Patents (OVR-004): a Google Patents status search on 2026-11-22 listed
US7715639B2 as active, with an adjusted expiration of 2029-02-01, and
US7333035B2, US7259698B2 and JP2006211155A (JP4434974B2) as expired.
Whether the active patent covers ORF files or decoding them has not been
assessed; this is not a legal conclusion, and the owner decides before
merge.

## Panasonic RW2 container (`crates/pictura-codec/src/dng/rw2.rs`)

The header, tags and three plain packings (16-bit words, RawFormat 2 and 7)
come from observation of real camera files (raw.pixls.us, not committed) and
ExifTool's public documentation of the Panasonic tags (#1472). The packings
were found by trying plain byte and bit orders and keeping the smoothest
image. No dcraw, LibRaw or rawspeed code is used, and no colour matrix is
included.

The #1472 research also printed the header of an Adobe-converted DNG from
the sample index, with truncated matrix values; the file was deleted and
nothing from it is used.

## Panasonic RW2 compressed codings (`crates/pictura-codec/src/dng/rw2_decode.rs`)

**Ported code, not an independent implementation.** The AI model that wrote
the container has training exposure to open-source decoders of these codings,
so by owner decision (#1541) they are ported openly from darktable's rawspeed
(Source: https://github.com/darktable-org/rawspeed, commit
718eae230df9ebb1750755b775e52185f2342a46): the `PanasonicV4`, `V5`, `V6` and
`V8` decompressors, `Rw2Decoder`'s coding choice and black-level offset, and
`RawImageDataU16::fixBadPixel`. rawspeed is **LGPL-2.1-or-later**; the port is
distributed under **GPL-3.0-or-later** as LGPL-2.1 section 3 permits, and the
file carries rawspeed's copyright notices (Klaus Post, Pedro Côrte-Real, Axel
Waggershauser, Roman Lebedev, Alexey Danilchenko, Stefan Hoffmeister, LibRaw
LLC, Daniel Vogelbacher, Kolton Yager). The port was checked against LibRaw
0.22.1's unpacked sensor data on sample files (raw.pixls.us, not committed).

Patents (OVR-004): a Google Patents status search on 2026-11-22 found active
Panasonic-origin patents on fixed-length predictive RAW coding (US8090209B2,
US9106250B2, now assigned to Nuvoton Technology Corp Japan). Whether any
claim reads on these codings or on decoding them has not been assessed; this
is not a legal conclusion.

## Canon CRX coding (`crates/pictura-codec/src/dng/crx.rs`, `crx_lines.rs`, `crx_wavelet.rs`)

**Ported code, not an independent implementation.** Every CR3 frame is
CRX-coded, and the AI model that wrote the container has training exposure
to LibRaw's open-source CRX decoder, so by owner decision (#1474) the coding
is ported openly from LibRaw 0.22.1 (Source:
https://github.com/LibRaw/LibRaw, tag `0.22.1`, commit
b860248a89d9082b8e0a1e202e516f46af9adb29, file `src/decoders/crx.cpp`):
the bit reader, the Golomb-Rice line decoders, inverse quantization, the
inverse 5/3 wavelet, the tile, plane and subband headers, the quantizer
tables and encoding 3's plane combination. LibRaw is dual-licensed
**LGPL-2.1** or **CDDL-1.0**; the port takes the LGPL-2.1 and is distributed
under **GPL-3.0-or-later** as LGPL-2.1 section 3 permits. Each file carries
LibRaw's copyright notices (Alexey Danilchenko; Alex Tutubalin, LibRaw LLC).
The port was checked bit-exact against LibRaw 0.22.1's unpacked sensor data
(through rawpy) on 52 sample files from 29 bodies (raw.pixls.us, not
committed).

## Canon sRAW / mRAW decode (`crates/pictura-codec/src/dng/cr2_sraw.rs`, subsampled scan in `ljpeg.rs`)

**Ported code, not an independent implementation.** By owner decision
(#1875) Canon's small-raw decode is ported openly from LibRaw 0.22.1
(Source: https://github.com/LibRaw/LibRaw, tag `0.22.1`, commit
b860248a89d9082b8e0a1e202e516f46af9adb29): the subsampled lossless JPEG
row decode with its chained luma prediction (`ljpeg_start`, `ljpeg_row`) and
`canon_sraw_load_raw` (unit placement by CR2 slice, chroma interpolation,
the two YCbCr-to-RGB conversions and the hue rule) in
`src/decoders/decoders_dcraw.cpp`, the `sRAW_WB` ColorData reader in
`src/metadata/canon.cpp`, and the sRAW size rules in
`src/metadata/identify.cpp` and `src/utils/open.cpp`. LibRaw is
dual-licensed **LGPL-2.1** or **CDDL-1.0**; the port takes the LGPL-2.1 and
is distributed under **GPL-3.0-or-later** as LGPL-2.1 section 3 permits. The
files carry LibRaw's copyright notice (Copyright 2019-2025 LibRaw LLC;
dcraw.c copyright 1997-2018 by Dave Coffin). The port was checked sample for sample against
LibRaw 0.22.1's `raw_image_visible` (through rawpy) on 33 sRAW and mRAW
files from 16 bodies, EOS 40D to EOS 80D (raw.pixls.us and the owner's
EOS 7D samples, not committed).

## OpenEXR luminance/chroma (`crates/pictura-codec/src/openexr/luma_chroma.rs`)

The chroma reconstruction filter, the conversion to RGB and the saturation fix
are ported from OpenEXR 3.2.4's `src/lib/OpenEXR/ImfRgbaYca.cpp` (Copyright (c)
Contributors to the OpenEXR Project, BSD-3-Clause; licence text at
`LICENSES/OpenEXR-BSD-3-Clause.txt`), with the edge handling of
`ImfRgbaFile.cpp` (#2067). The fixtures are Pictura's own images.

## Canon CR3 container (`crates/pictura-codec/src/dng/cr3.rs`)

The box walk follows ISO/IEC 14496-12 and public write-ups of the CR3
layout; the raw-track choice, the `CMP1` fields and the `CTMD` record walk
follow LibRaw 0.22.1's `src/metadata/cr3_parser.cpp` (Copyright (C)
2019-2025 LibRaw LLC, LGPL-2.1). The maker-note readers are the CR2
reader's. No colour matrix comes from the file.

Patents (OVR-004): a Google Patents status search on 2026-11-23 found active
Canon Inc patents on related coding: US11140392B2 (Bayer RAW split into
tiles and planes, sub-band transform, quantization parameters shared across
sub-bands per segment and applied across tile boundaries; priority
2018-06-15, adjusted expiry 2039-06-26) and US10609393B2 (raster-order
coding switching between run-length and Golomb-Rice prediction coding, for
colour planes or wavelet sub-bands; priority 2016-04-14, anticipated expiry
2037-04-10). Google lists both as active, which is its assumption. Whether
any claim reads on the CRX coding or on decoding it has not been assessed;
this is not a legal conclusion.

## Test fixtures

- `crates/pictura-codec/tests/fixtures/jpeg2000/` — synthetic pixel and palette data authored by this project and encoded by OpenJPEG via `scripts/generate-fixtures.py --jpeg2000`. The Gray ICC is generated by LittleCMS; the RGB ICC reuses the project-generated `psd_icc_rgb.icc`. The generator authors JP2 CDEF/palette metadata; no Adobe assets are used. Project-authored fixture data is GPL-3.0-or-later.

- `crates/pictura-codec/tests/fixtures/**` — generated by
  `scripts/generate-fixtures.py` (independent `psd-tools`), except the two
  smart-object fixtures below.
- `assets/test_with_smart_object0{1,2}.psd` — generated by
  `cargo run -p pictura-codec --example make_smart_fixtures` with the project's
  own writer. Synthetic; contain no Adobe-authored bytes.
- `crates/pictura-codec/tests/fixtures/engine_data.bin` — synthetic EngineData
  authored via `scripts/generate-fixtures.py`.
- `crates/pictura-codec/tests/fixtures/pict_rgb.pct` and `pict_jpeg.pct` —
  generated by ImageMagick from a deterministic 4×3 PPM written for the PICT
  tests. The pixel content is original project content under **CC0-1.0 / MIT**;
  the PICT container bytes are ImageMagick's output (ImageMagick License,
  Apache-2.0-compatible). No Adobe tool or file was used.

## Colour profiles (`assets/icc`)

- `icc/photocraft-coated-cmyk.icc` (236,844 bytes, SHA-256
  `f7ba932085778fac4f8fed66e0a048351b44bb827eb07c1360b570bd3bfa54cc`):
  *Photocraft Coated CMYK (synthetic, 300% TAC, medium GCR)*, an ICC v4 output
  (`prtr`) CMYK profile copied verbatim from the PhotoCraft project
  (`crates/cms/profiles/`, PhotoCraft contributors). It is generated by
  PhotoCraft's own Yule–Nielsen modified Neugebauer model from published
  ISO 12647-2 coated-paper aims, not measured and not derived from any Adobe or
  vendor profile. Its copyright tag dedicates it to the public domain
  (**CC0-1.0**). Used as the PDF CMYK destination and PDF/X output intent
  (#626); a plausible coated-offset profile, not a press characterisation.

## Not distributed

- `reference-fixtures/` is gitignored. It holds real Photoshop-authored files
  kept only for optional local reference tests; they are never committed or
  shipped.

## Fujifilm RAF container (`crates/pictura-codec/src/dng/raf.rs`)

The header, the directory records, the raw directory and the three
uncompressed codings come from observation of real camera files
(raw.pixls.us, not committed) and ExifTool's public documentation of the RAF
tags (#1473). The packed bit orders were found by trying candidate orders and
keeping the smoothest image; the X-Trans phase was checked against the DNG
Adobe's converter wrote from the same raw.pixls.us X100S file (its CFA
pattern and samples only, compared in a test), and the Bayer phase by
correlating with the camera JPEG. No dcraw, LibRaw or rawspeed code is used
in this container reader; the compressed coding and the SuperCCD geometry
below are separate, ported modules.

For the older sensor sections of plain words (#1621) the reader follows
LibRaw 0.22.1's observable behaviour, checked word for word against its raw
plane (through rawpy) on 19 sample files: words in the camera JPEG's Exif
byte order, both SuperCCD SR frames side by side when the layout's top bit
is set, black from record `0x4000` per colour and green row, LibRaw's white
`0x3E00` (4095 for big-endian words). The 2 × 2 layout record's colour
decode (bytes last first, low two bits the colour) is ours, confirmed
against LibRaw's raw pattern on every upright sample, as is `0xF006`
selecting most-significant-bit-first 12-bit packing (the S1 and SL1000).

The HS10 (#1739) records packed data 3248 bytes past its last row, which
the reader ignores; its plane then equals LibRaw 0.22.1's raw plane sample
for sample (through rawpy). Its layout record names RGGB, but LibRaw's
`identify` (`src/metadata/identify.cpp`) sets the BGGR pattern
`0x16161616` for raw width 3664 in files without a `0xC000` record. The
reader takes that one fact (no code), confirmed by the camera-JPEG fit:
5.06 ΔE as RGGB, 1.96 as BGGR.

The SuperCCD SR merge (#1648, `crates/pictura-codec/src/dng/raf_sr.rs`) is
our own design. Where the R frame sits (header `0x80`, LibRaw's second-shot
offset) and LibRaw's guard on `0x78` follow LibRaw 0.22.1's observable
behaviour; the ratio fit, blend and headroom are not taken from any
converter (Fujifilm's and Adobe's merges are closed, and LibRaw reads one
frame at a time). Record `0x9200`'s nominal ratio of 16 was read from the
S3 Pro, S5 Pro and F700 sample files.

## Fujifilm SuperCCD geometry (`crates/pictura-codec/src/dng/raf_superccd.rs`, `crates/pictura-codec/src/dng/demosaic/superccd.rs`)

**Ported code, not an independent implementation.** By owner decision
(#1621) the SuperCCD geometry is ported openly from LibRaw 0.22.1 (Source:
https://github.com/LibRaw/LibRaw, tag `0.22.1`, commit
b860248a89d9082b8e0a1e202e516f46af9adb29): the `0x0130` layout bits and
`0x0121` size of `parse_fuji` (`src/metadata/fuji.cpp`), the active area
and `fuji_width` grid of `identify` (`src/metadata/identify.cpp`), the
repack of `raw2image` (`src/preprocessing/raw2image.cpp`) and the rotation
of `fuji_rotate` (`src/postprocessing/aspect_ratio.cpp`). LibRaw is
dual-licensed **LGPL-2.1** or **CDDL-1.0**; the port takes the LGPL-2.1 and
is distributed under **GPL-3.0-or-later** as LGPL-2.1 section 3 permits. The
files carry LibRaw's copyright notice (LibRaw LLC; dcraw.c, Dave Coffin).
The grid was checked against LibRaw's own repack of its raw plane within one
level on 10 SuperCCD files, and the upright rendering against LibRaw's
(block means correlating at 0.9995 or more in each channel), through rawpy
(raw.pixls.us and owner files, not committed).

## Fujifilm compressed coding (`crates/pictura-codec/src/dng/raf_compressed.rs`)

**Ported code, not an independent implementation.** By owner decision
(#1620) Fujifilm's compressed RAF coding is ported openly from LibRaw 0.22.1
(Source: https://github.com/LibRaw/LibRaw, tag `0.22.1`, commit
b860248a89d9082b8e0a1e202e516f46af9adb29, file
`src/decoders/fuji_compressed.cpp`): the header checks, the strip and
quantizer-base layout, the quantizer tables, the gradient-adaptive codes,
the six-pass X-Trans and Bayer line decode and the copy through the CFA.
LibRaw is dual-licensed **LGPL-2.1** or **CDDL-1.0**; the port takes the
LGPL-2.1 and is distributed under **GPL-3.0-or-later** as LGPL-2.1 section
3 permits. The file carries LibRaw's copyright notices (Alexey Danilchenko;
Alex Tutubalin, LibRaw LLC). The port was checked sample for sample against
LibRaw 0.22.1's raw plane (through rawpy) on 13 compressed files from 8
bodies, lossless and lossy, X-Trans and Bayer, 14 and 16 bits (raw.pixls.us,
not committed).

Patents (OVR-004): a Google Patents status search on 2026-11-26 for
Fujifilm-assigned patents on lossless or lossy compression of RAW or
colour-filter-array data with gradient-context adaptive coding found none;
the hits were other assignees' general adaptive Golomb-Rice and CFA
compression patents. A search that finds nothing is not clearance, and this
is not a legal conclusion.

The X-Trans demosaic (`crates/pictura-codec/src/dng/demosaic/xtrans.rs`) is
designed here; it does not follow a published or third-party method.

## Sample color books (`assets/color-books`)

- `pictura-studio.dat` and `pictura-print.dat` are independently authored
  original project data released under **CC0-1.0 / MIT**. They contain a small
  invented palette (`Pictura Studio` Lab spot entries and `Pictura Print` CMYK
  process entries) written in the Adobe Color Book `8BCB` version-1 layout for
  testing and demonstrating the picker's Color Libraries dialog. The `.dat`
  extension keeps the original data out of the tracked Adobe-extension guard;
  they contain no Adobe, PANTONE, TOYO, DIC, or other third-party catalog data.
