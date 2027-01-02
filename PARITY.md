# Feature parity tracker

CS6 baseline: Adobe Photoshop CS6 13.0 (2012), Standard and Extended
CC baseline: Adobe Photoshop 28.0 (November 2026 release; LTS 27.11.1)

This tracker measures feature coverage against a frozen Photoshop baseline. It does not claim behavioural or pixel parity. The canonical gap register remains [docs/dev/doc-code-parity-gaps.md](docs/dev/doc-code-parity-gaps.md); this tracker aggregates it rather than replacing it.

## Current coverage

Run `python3 scripts/check-parity.py --report` for the headline and category
totals from this checkout. GitHub Actions also publishes the report in the
[guards run summary for master](https://github.com/KookaStudio/KookaPictura/actions/workflows/guards.yml?query=branch%3Amaster)
and in each pull request's guards run.

## Baselines

- **CS6 Standard:** Photoshop CS6 13.0 (2012) without the Extended-only 3D, measurement, and DICOM groups. Video and the Timeline remain in Standard; CS6 moved them there from CS5 Extended.
- **CS6 Extended:** Photoshop CS6 13.0 with 3D, measurement, and DICOM.
- **CC 28.0:** Adobe Photoshop 28.0, the November 2026 release; the LTS is 27.11.1. The project owner chose 28.0 as the current CC target.
- **CC derivation:** CC = CS6 inventory minus Adobe-retired features plus Adobe-added capabilities. Legacy 3D is the retirement example; Artboards is a CC-only example.
- **Sources:** the CS6 contract and Adobe CS6 Help (src:1, src:2); Adobe 28.0 release notes and help (src:4, src:5); the 3D discontinuation FAQ (src:3).

## How the numbers are counted

One row is one named capability from the category source list. Dialog controls and individual options are notes on their parent row. Filter, blend-mode, and layer-style families are one row with a `members:<n>/<n>` note. Menu-command and toolbox-present counts are diagnostics and are not added to the denominator.

For each baseline, coverage = 100 × Complete / (Complete + Partial + Missing + Unknown). An `N/A` applicability leaves the denominator. Partial, Missing, and Unknown earn no completion credit. The full-product score includes intentional non-goals; the in-scope score excludes only `Scope: non-goal` rows and shows its own denominator. Percentages are one decimal place, rounded half up, and always show the integer numerator and denominator. A zero denominator displays `—`.

Coverage is not behavioural or pixel parity with Photoshop. Every Complete row names implementation evidence; verification is a separate `Check` value and may be `none`. Approximate or modelled behaviour is named in `Notes`. A disputed baseline presence is `Y` + `Unknown` + a `conflict:<src>` note and is never `N/A`.

## Feature rows

### Files & interchange

Source list: CS6 and CC supported-format lists plus named File-menu, metadata, print, and web-export capabilities.

| ID | Feature | S | E | CC | Status | Scope | Evidence | Check | Notes | Tracking |
|---|---|---|---|---|---|---|---|---|---|---|
| P-FMT-01 | PSD/PSB read and write | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src/read.rs; crates/pictura-codec/src/write.rs | manual:codec oracle tests | Preserves unknown blocks; not byte-exact | — |
| P-FMT-02 | PNG read and write | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-03 | JPEG read and write | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-04 | TIFF read and write | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-05 | WebP read and write | N/A | N/A | Y | Complete | in-scope | crates/pictura-codec/src/webp.rs | none | post-CS6:src:1; src:6 | — |
| P-FMT-06 | GIF read and write through Indexed | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-07 | BMP read and write | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-08 | PDF import through Ghostscript | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-09 | EPS import through Ghostscript | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-10 | Photoshop PDF export | Y | Y | Y | Partial | in-scope | crates/pictura-codec/src | none | JPEG 2000, spot colours, proof setup ship; Preserve Photoshop Editing also writes Photoshop's `/AdobePhotoshop` layout for Gray/RGB/CMYK/Lab 8/16-bit, Bitmap, Indexed, Duotone (approximate ink preview), 8-bit alpha/spot channels and `photoshop:` XMP layer properties, matched to owner-saved Photoshop CC 2015 references; Photoshop CC 2015 opens its layers and type layers editable (owner's manual check, #1781); the new layouts await the owner's Photoshop check; 16-bit extra channels stay in Pictura's payload; Multichannel has no Photoshop PDF in Photoshop either | #1812 |
| P-FMT-11 | EPS export | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-12 | SVG import and export | N/A | N/A | Y | Complete | in-scope | crates/pictura-codec/src/svg.rs; crates/pictura-render/src/svg_import/ | automated:tst_svg_import::opensAsUntitledLayers | post-CS6:src:1; src:6; opens as shape layers and layer groups with a per-element raster fallback for text, images, patterns, masks, filters and gradients the fill model cannot hold; scripts, animation, embedded HTML and linked files are skipped with a warning; Pictura's own representation, not verified against Photoshop | — |
| P-FMT-13 | TGA export | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-14 | Cineon export | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-15 | DCS export | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | Process-ink-only ceiling | — |
| P-FMT-16 | Photoshop Raw export | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | 8-bit ceiling | — |
| P-FMT-17 | PICT read and write | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src/pict/; crates/pictura-codec/src/save/pict.rs | manual:tst_image_import pictOpens; codec PICT tests and the magick oracle | Bitmap-only PICT v1/v2 read (Bits/PackBits/DirectBits and QuickTime JPEG); QuickDraw vector records are skipped and a vector-only picture is refused; write 16/32-bit PackBits or JPEG, with 8191 px (32-bit) and 16383 px (16-bit) width ceilings | — |
| P-FMT-18 | IFF read and write | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src/iff/; crates/pictura-codec/src/save/iff.rs | none | Amiga ILBM 1-8 bitplane indexed, EHB, HAM6/HAM8 read; BMHD/CMAP/CAMG/BODY chunks with raw or ByteRun1 rows; mask plane and transparent colour; deterministic indexed write with ByteRun1, exact or adaptive palette, white matte and sRGB conversion; PBM, deep ILBM and lasso masks are refused | — |
| P-FMT-19 | PCX read and write | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src/pcx/; crates/pictura-codec/src/save/pcx.rs | none | Indexed and grayscale data retained on Open; low-bit, VGA and RGB output; compatibility rules for historical palettes and planar variants are not verified Photoshop parity; ambiguous 8-bit fourth planes are refused | — |
| P-FMT-20 | SGI read and write | Y | Y | Y | Missing | in-scope | — | none | Legacy Adobe format | #1506 |
| P-FMT-21 | OpenEXR read and write | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src/openexr/; crates/pictura-color/src/linear.rs | automated:pictura-codec::exr_opens_every_compression | Half, float and integer channels, scanline and tiled, every compression, open as 32-bit RGB or Grayscale in linear light with the file's primaries; each part and named channel layer opens as its own layer, the main image visible and the others hidden, and data channels are reported (#2068); luminance/chroma images, subsampled 2x2 or not, open as RGB, checked against the OpenEXR library (#2067); 32-bit documents save as half or float; deep data and other subsampling are refused | — |
| P-FMT-22 | JPEG 2000 file read and write | Y | Y | Y | Partial | in-scope | crates/pictura-codec/src/jpeg2000; crates/pictura-app/src/cxxqt_object | none | JP2/J2K unsigned 8/16-bit Gray/RGB, JP2 alpha, indexed palettes, matching Gray/RGB ICC, configurable compression, tiling and packet order with reversible or irreversible transform selectable independently of the lossless rate, JP2 metadata choices and zoomable pyramid preview; signed samples, subsampled or nonzero-origin geometry, SYCC/CMYK/CIELab colour and JPX/JPM containers are refused | #1727 |
| P-FMT-23 | HEIC/HEIF read and write | N/A | N/A | Y | Missing | in-scope | — | none | post-CS6:src:1; src:6 | #1509 |
| P-FMT-24 | AVIF read and write | N/A | N/A | Y | Complete | in-scope | crates/pictura-codec/src/avif/; crates/pictura-color/src/cicp.rs | manual:tst_avif; codec AVIF tests and the Pillow oracle | post-CS6:src:1; src:6; still images read at 8/10/12 bits (high depth opens 16-bit) with alpha, monochrome, grids, transforms, ICC or CICP colour and EXIF/XMP; written 8-bit or 10-bit with quality, speed, lossless and 4:4:4/4:2:0; PQ/HLG are tagged, not tone mapped; sequences and grid writing are out of scope | — |
| P-FMT-25 | DICOM read and analysis | N/A | Y | Y | Missing | non-goal | — | none | edition:Extended-only; DICOM is an intentional non-goal | non-goal:feasibility:74 |
| P-FMT-26 | Camera raw open and demosaic | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src/dng/develop.rs; crates/pictura-app/src/cxxqt_object/open_jobs/raw_open.rs | manual:tst_raw_open and tst_raw_file_workflow cover development | File review, sync, workflow output, selective presets and snapshots (#473). Enhance Details is approximate. Merges use 8-bit inputs. DNG/CR2/CR3/NEF/ARW, ORF, RW2 and RAF File > Open route; Canon sRAW / mRAW CR2s read as camera RGB without a demosaic, ported from LibRaw (#1875); DNGs read deflate, PackBits, lossy-JPEG and floating-point data (floats clip at white) and three- or four-colour CFAs through an approximate reduction to three channels (#1796); DNG opcode lists 1–3 are applied (gain maps, bad pixels, trims, vignette and warps; approximate interpolation), and unknown non-optional opcodes open with a warning (#1814); CR3 decodes lossless and C-RAW frames, ported from LibRaw (#1474); approximate parity; ORF colour comes from the embedded matrix (#1471), and compressed ORF, 12- and 14-bit, decodes as LibRaw does, ported from LibRaw (#1535); RW2 decodes in every observed coding, the compressed ones ported from rawspeed (#1472, #1541), and 10 Panasonic bodies open with colour, nine from camera-JPEG fits (#1542; the rest #1558); per-camera matrices for 45 Canon (18 CR3 and 1 CR2 from camera-JPEG fits, #1574, #1579, #1583; the EOS 550D, 60D, 1200D and 7D as the 600D, #1865), 11 Nikon (plus 3 proxies) and 11 Sony bodies ship (#1465, #1469, #1470); the Sony ILCE-6300 takes an approximate camera JPEG fit checked on an independent capture (#1525); RAF reads X-Trans and Bayer bodies, X-Trans through an edge-directed demosaic of Pictura's own design, and 24 Fujifilm bodies open with camera-JPEG-fitted colour (#1473, #1621); compressed RAF, lossless and lossy, decodes as LibRaw does, ported from LibRaw (#1620); SuperCCD and EXR bodies read, the SuperCCD lattice repacked and turned upright as LibRaw does, ported from LibRaw (#1621); SuperCCD SR bodies merge their R frame into extended highlight range, an approximation of our own (#1648); other Fujifilm bodies' colour (#1622) remains | — |
| P-FMT-27 | DNG output | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src/dng/write/ | none | Mosaic and linear DNG output with `crs:` settings; existing DNGs support embedded settings and primary preview refresh (#1484); deflate, PackBits, float and lossy-JPEG encodings, Use Lossy Compression in Save Options (Preserve Pixel Count only) (#1796); a mosaic save keeps the source's `OpcodeList3`, applied instead below DNG 1.3 (#1814); JPEG, TIFF and PSD from Save Options remain (#633) | — |
| P-FMT-28 | Print | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | Print colour management, proofing, marks, and persisted defaults remain | #634 |
| P-FMT-29 | EXIF, IPTC, and XMP metadata | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | automated:pictura-codec::jpeg_psd_subifds | JPEG, PSD and TIFF preserve both child directories | — |
| P-FMT-30 | File Info tabs | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-31 | Save for Web | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/save_for_web_slices.cpp; crates/pictura-codec/src/slice_resources.rs | automated:tst_save_for_web::outputSettingsRoundTrip | Selected Slices, per-slice optimisation and palette linking, PSD slice metadata, approximate Web Snap, ACO, and saved output settings ship (#1514), with background Save for Web previews, Slice geometry styles, and undoable guide slicing; canvas Slice Options metadata authoring is tracked separately | #543 |
| P-FMT-32 | Export As | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-FMT-33 | Zoomify export | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-34 | Paths to Illustrator | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-FMT-35 | Data Sets As Files | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-FMT-36 | Render Video | Y | Y | Y | Missing | non-goal | — | none | Video is an intentional non-goal | non-goal:feasibility:73 |
| P-FMT-37 | Place and Open As Smart Object | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-FMT-38 | Load Files into Stack | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-FMT-39 | Open As | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/frame_import.cpp | none | Format-specific Open As through Ghostscript and the raster decoders | — |
| P-FMT-40 | Background Save and crash journal | Y | Y | Y | Complete | in-scope | crates/pictura-app/src | none | — | — |
| P-FMT-41 | Maximize PSD/PSB Compatibility preference | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-42 | Document format version policy | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src | none | — | — |
| P-FMT-43 | 3D file import (U3D, 3DS, OBJ, KMZ, Collada) | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |
| P-FMT-44 | Video frame import | Y | Y | Y | Missing | non-goal | — | none | Video is an intentional non-goal; src:1; src:7 | non-goal:feasibility:73 |
| P-FMT-45 | Content Credentials | N/A | N/A | Y | Missing | in-scope | — | none | post-CS6:src:4 | #1512 |
| P-FMT-46 | Per-camera colour matrices for CR2 and vendor raw | Y | Y | Y | Partial | in-scope | crates/pictura-codec/src/dng/camera_matrices.rs; crates/pictura-codec/src/dng/camera_jpeg_matrices.rs; crates/pictura-codec/src/dng/fujifilm_camera_jpeg_matrices.rs | none | 15 Canon CR2 and 8 Canon CR3 (plus 4 same-sensor aliases), 11 Nikon NEF and 11 Sony ARW bodies (plus 3 Sony same-sensor aliases) fit from spectral sensitivities, 3 Nikon and 4 Canon CR2 bodies (EOS 550D, 60D, 1200D and 7D as the 600D, #1865, outside the camera-JPEG fit's 4 ΔE limit at up to 5.3 median; plus 4 regional names) by same-sensor proxy; 1 Sony ILCE-6300 body (#1525), 9 Panasonic RW2 (#1542), 18 Canon CR3 (#1574, #1579, #1583), 1 Canon CR2 (#1583) and 51 Fujifilm RAF (#1473, #1621, #1622, #1739, #1742; Provia JPEGs only, plus 3 regional names and 26 same-sensor proxies) bodies take approximate camera-JPEG fits; other cameras are refused, the FinePix S100FS included (no Provia sample); Canon sRAW / mRAW CR2s take their body's colour (#1875); the Canon EOS 1100D (#1874), unseeded Nikon (#1498), Sony (#1525) and Panasonic (#1558) bodies and the other vendor containers (#399) remain | follow-up: #1874, #1498, #1525, #1558 |
| P-FMT-47 | Open a raw file as a Smart Object | Y | Y | Y | Complete | in-scope | crates/pictura-render/src/raw_object.rs; crates/pictura-app/src/cxxqt_object/open_jobs/raw_open/smart_object.rs | manual:tst_raw_smart_object covers the Open Object action and re-edit | Shift toggles the persisted preference (#473). Open Object embeds the raw file with its settings as a Camera Raw smart filter; the document is 8-bit; Photoshop interop is approximate | — |

### Layers & compositing

Source list: named Layer-menu and Layers-panel capabilities.

| ID | Feature | S | E | CC | Status | Scope | Evidence | Check | Notes | Tracking |
|---|---|---|---|---|---|---|---|---|---|---|
| P-LAY-01 | Layer stack, groups, and nesting | Y | Y | Y | Complete | in-scope | crates/pictura-core/src/layer_stack.rs | none | — | — |
| P-LAY-02 | Background layer semantics | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-LAY-03 | Layer masks | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-LAY-04 | Vector masks (rendering) | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-LAY-05 | Vector-mask path authoring | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/menu_layer_ops.cpp | none | Current Path creates the vector mask from the selected path; the Paths panel row and mask thumbnail ship | #261 |
| P-LAY-06 | Clipping masks | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | Background is a valid clipping base (#1674) | — |
| P-LAY-07 | Blend modes and Pass Through | Y | Y | Y | Complete | in-scope | crates/pictura-core/src | none | members:27/27; Fill acts inside the blend for the eight special modes, approximate formulas (#1835) | — |
| P-LAY-08 | Layer styles | Y | Y | Y | Partial | in-scope | crates/pictura-render/src | none | members:10/10; repeatable styles (read and written as Photoshop CC `lmfx`) and patterned bevel relief ship; single effects and the Effects bar drag and `Alt`-drag between layers and onto the canvas (#692); the dialog's fx menu list commands and Make Default / Reset to Default ship (#694); Snap To Origin (Pattern Overlay and Bevel Texture) and the Satin and Glow Texture sub-options remain | #606 |
| P-LAY-09 | Advanced Blending engine | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-LAY-10 | Advanced Blending dialog controls | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/layer_style_pages.cpp | automated:tst_layer_style::advancedBlendingFlags | Blend If tracked separately | #695 |
| P-LAY-11 | Adjustment layers | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-LAY-12 | Fill layers | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-LAY-13 | Shape layers | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-LAY-14 | Type layers | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-LAY-15 | Embedded smart objects | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-LAY-16 | Smart filters | Y | Y | Y | Partial | in-scope | crates/pictura-render/src | none | Several smart-filter variants and masks remain | LAY-15 |
| P-LAY-17 | Layer comps | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | Panel, capture, apply, update, and PSD persistence ship | #265 |
| P-LAY-18 | Layer locks | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-LAY-19 | Colour labels | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-LAY-20 | Layer filtering and search | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-LAY-21 | Align and distribute | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-LAY-22 | Auto-Align Layers | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | Behavioural parity only | #582 |
| P-LAY-23 | Auto-Blend Layers | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | #583 |
| P-LAY-24 | Merge, flatten, and Merge Clipping Mask | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | Merge Clipping Mask preserves a Background base (#1674) | — |
| P-LAY-25 | Merge Down appearance | Y | Y | Y | Unknown | in-scope | crates/pictura-render/src | none | Register records the result as UNRESOLVED when the target has non-default blend or opacity | #813 |
| P-LAY-26 | Ctrl+J duplicate-group semantics | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | #590 |
| P-LAY-27 | Smart-object stack modes | Y | Y | Y | Complete | in-scope | crates/pictura-core/src | none | — | #591 |
| P-LAY-28 | Pattern fill layers | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | #262 |
| P-LAY-29 | Linked smart-object relink and convert | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/panels/layers_row_actions.cpp; crates/pictura-app/cpp/menu_smart_object.cpp | none | Relink to File repairs supported external links; linked inspection, refresh, and embedded-to-linked conversion ship; thumbnail editing opens supported linked sources in tabs and saving refreshes their parents; the Layer, row, and Layers flyout menus expose the full Smart Objects command set; embed-linked and library relink remain placeholders, with Photoshop specimen verification still open | #113 |
| P-LAY-30 | Blend-If editor | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/layer_style_pages.cpp; crates/pictura-render/src/composite.rs | automated:tst_blend_if::documentChannels | Pass-through groups gate the child result against the entry backdrop. CMYK and Lab projections from working RGB approximate original channel values | #1791 |
| P-LAY-31 | Export Layers To Files | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | Shared Save As options and Targa remain | LAY-9 |
| P-LAY-32 | Layer-style Global Light, Create Layers, Rasterize | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | #580 |
| P-LAY-33 | Bevel contour, style gradient editor, channel include | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | #581 |
| P-LAY-34 | Layer thumbnail size | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | #586 |
| P-LAY-35 | Shape layer naming | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | #588 |
| P-LAY-36 | Knockout compositing | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-LAY-37 | Layer matting | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-LAY-38 | Layer source cache | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-LAY-39 | Artboards | N/A | N/A | Y | Missing | non-goal | — | none | post-CS6:src:4; Artboards are a post-CS6 feature | non-goal:ROADMAP.md:704 |
| P-LAY-40 | 3D layers and the 3D workspace | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |

### Tools & painting

Source list: CS6 toolbox tools (73 catalogue entries) plus named brush-engine, brush-dynamics, and preset capabilities.

| ID | Feature | S | E | CC | Status | Scope | Evidence | Check | Notes | Tracking |
|---|---|---|---|---|---|---|---|---|---|---|
| P-TOOL-01 | Move | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/tool_move.cpp | automated:tst_alt_drag_duplicate::altDragDuplicatesTheSelection | Alt-drag duplicates every selected layer (#312) | — |
| P-TOOL-02 | Rectangular Marquee | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-03 | Elliptical Marquee | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-04 | Lasso | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-05 | Polygonal Lasso | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-06 | Magnetic Lasso | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-07 | Magic Wand | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-08 | Quick Selection | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-09 | Crop | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-10 | Perspective Crop | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-11 | Slice | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | Slice style and modifiers, Divide/Combine/Duplicate, and the Slice Options dialog remain | TOOL-19 |
| P-TOOL-12 | Slice Select | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | Slice style and modifiers, Divide/Combine/Duplicate, and the Slice Options dialog remain | TOOL-19 |
| P-TOOL-13 | Eyedropper | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/tool_eyedropper.cpp; crates/pictura-app/cpp/tools.cpp | none | Background sampling, temporary sampling without a paint outline, and Shift-click placement are available; screen-wide sampling remains | TOOL-12 |
| P-TOOL-14 | Color Sampler | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/tool_eyedropper.cpp; crates/pictura-app/cpp/tool_annotations.cpp | none | Shift-click placement and individual Info cells are available; samplers and their readout space and depth persist in PSD (#1969); readings average over the live Sample Size (#1970); the options bar has no Sample Size control | #516 |
| P-TOOL-15 | Ruler | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | Protractor, Straighten and the origin drag ship; the origin snaps while View > Snap is on (#305) | TOOL-11 |
| P-TOOL-16 | Note | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-17 | Count (Extended) | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-18 | Spot Healing Brush | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | RGB/gray options and 8-bit native active-layer healing; retained native layers, native composite/mode, cross-mode and large-source sampling remain (#538) | TOOL-14 |
| P-TOOL-19 | Healing Brush | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | Live sampled preview, RGB/gray options and 8-bit native active-layer healing; retained native layers, native composite/mode, cross-mode and large-source sampling remain (#538) | TOOL-14 |
| P-TOOL-20 | Patch | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-21 | Content-Aware Move | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-22 | Red Eye | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-23 | Brush | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | Alt + right drag adjusts size and editable hardness. Preview and sensitivity approximate (#1719) | — |
| P-TOOL-24 | Pencil | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | Alt + right drag adjusts diameter only (#1719) | — |
| P-TOOL-25 | Color Replacement | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/tool_colorreplacement.cpp; crates/pictura-app/cpp/tool_catalog.cpp | none | The full CS6 mode list, 32-bit subset, and Bitmap/Indexed/Multichannel availability gates ship | #547 |
| P-TOOL-26 | Mixer Brush | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/tool_mixerbrush.cpp; crates/pictura-app/cpp/options_bar_paint.cpp; crates/pictura-app/cpp/panels/brush_preset_picker.cpp | none | Sampled loads, shortcuts, compact right-click brush popup, Brush Settings toggle, reservoir colour picker, Airbrush build-up and pressure-size override; pigment sampling is an approximation | #540 |
| P-TOOL-27 | Clone Stamp | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-28 | Pattern Stamp | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | Cross-document colour-mode rule and Impressionist remain | TOOL-28 |
| P-TOOL-29 | History Brush | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | Merged/composite source and Edit > Fill > History remain | TOOL-15 |
| P-TOOL-30 | Art History Brush | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | Merged/composite source and Edit > Fill > History remain | TOOL-15 |
| P-TOOL-31 | Eraser | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-32 | Background Eraser | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/tool_eraser.cpp; crates/pictura-paint/src/eraser.rs | none | Edge colour extraction is approximate; size and tolerance support pressure and stylus wheel | #549 |
| P-TOOL-33 | Magic Eraser | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-34 | Gradient | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | Availability gates and Gradient Fill remain | TOOL-26 |
| P-TOOL-35 | Paint Bucket | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | Availability gates remain | TOOL-26 |
| P-TOOL-36 | Blur | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | 16/32-bit operation remains | TOOL-27 |
| P-TOOL-37 | Sharpen | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | 16/32-bit operation remains | TOOL-27 |
| P-TOOL-38 | Smudge | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | 16/32-bit operation remains | TOOL-27 |
| P-TOOL-39 | Dodge | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-40 | Burn | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-41 | Sponge | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-42 | Pen | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | Shape appearance, linked dimensions, edge snap, full Path Operations menu, and component commands through Path Selection (#532); Kooka extension: live path mirror for the Pen and shape tools (#691) | — |
| P-TOOL-43 | Freeform Pen | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | Magnetic edge tracing uses an approximation (#531); Freeform and Magnetic Shape share the Pen appearance and snapping controls (#532) | — |
| P-TOOL-44 | Add Anchor Point | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-45 | Delete Anchor Point | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-46 | Convert Point | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-47 | Horizontal Type | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-48 | Vertical Type | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-49 | Horizontal Type Mask | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-50 | Vertical Type Mask | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-51 | Path Selection | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/tool_path_selection.cpp; crates/pictura-select/src/merge_shape_components.rs | none | Component multi-selection and path transforms are present (#530); Merge Shape Components preserves effective fill with polygon approximation (#532); canvas scope and target routing, outlines for selected shape layers, constructive overlap commands on selected path components or eligible shape layers, focused shape controls, component alignment/distribution, pixel-edge snapping, overlay settings and approximate constrained segment dragging are present (#532); non-destructive overlap modes remain (#542) | TOOL-18 |
| P-TOOL-52 | Direct Selection | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | Anchor multi-selection and Transform Points Again are present (#530); segment selection and constrained dragging remain | TOOL-18 |
| P-TOOL-53 | Rectangle | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | automated:tst_shape_tools::shapeBooleanCommitsEmpty | Gradient/pattern fill and stroke, dashed stroke, path ops including empty results (#532), fill-pixels options, snap-to-pixels, and proportional geometry | TOOL-22 |
| P-TOOL-54 | Rounded Rectangle | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | Gradient/pattern fill and stroke, dashed stroke, path ops, fill-pixels options, snap-to-pixels, and proportional geometry | TOOL-22 |
| P-TOOL-55 | Ellipse | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | Gradient/pattern fill and stroke, dashed stroke, path ops, fill-pixels options, snap-to-pixels, and proportional geometry | TOOL-22 |
| P-TOOL-56 | Polygon | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | Gradient/pattern fill and stroke, dashed stroke, path ops, fill-pixels options, snap-to-pixels, and proportional geometry | TOOL-22 |
| P-TOOL-57 | Line | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | Gradient/pattern fill and stroke, dashed stroke, path ops, fill-pixels options, snap-to-pixels, and proportional geometry | TOOL-22 |
| P-TOOL-58 | Custom Shape | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | Define from paths, grouped resizable picker, native sets and best-effort CSH import. Bundled CS6 categories and unverified original sizes remain (#545) | TOOL-21 |
| P-TOOL-59 | Object Rotate (Extended) | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |
| P-TOOL-60 | Object Roll (Extended) | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |
| P-TOOL-61 | Object Pan (Extended) | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |
| P-TOOL-62 | Object Slide (Extended) | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |
| P-TOOL-63 | Object Scale (Extended) | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |
| P-TOOL-64 | Camera Rotate (Extended) | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |
| P-TOOL-65 | Camera Roll (Extended) | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |
| P-TOOL-66 | Camera Pan (Extended) | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |
| P-TOOL-67 | Camera Walk (Extended) | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |
| P-TOOL-68 | Camera Zoom (Extended) | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |
| P-TOOL-69 | Hand | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/image_view_hand.cpp | none | Flick decay is approximate and requires Pictura's GPU backend | — |
| P-TOOL-70 | Rotate View | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TOOL-71 | Zoom | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | Timed raster zoom approximates Adobe OpenGL behavior | — |
| P-TOOL-72 | Single Row Marquee | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/tool_selection.cpp | none | Feather profile is approximate | — |
| P-TOOL-73 | Single Column Marquee | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/tool_selection.cpp | none | Feather profile is approximate | — |
| P-TOOL-74 | Brush engine | Y | Y | Y | Complete | in-scope | crates/pictura-paint/src | none | — | — |
| P-TOOL-75 | Brush dynamics | Y | Y | Y | Complete | in-scope | crates/pictura-paint/src | none | Texture modes, the Dual Brush operator and Flip, Noise, and Smoothing are approximate; the Dual Brush secondary is a round or a library sampled tip (#1752) | — |
| P-TOOL-76 | Sampled, erodible, and airbrush tips | Y | Y | Y | Complete | in-scope | crates/pictura-paint/src/media_tip.rs; crates/pictura-app/cpp/panels/brush_panel_media.cpp | automated: tst_extended_brush_tips::erodiblePreviewFollowsWearAndSharpen | Authored sampled presets, erodible wear, and pressure-sensitive spray; natural-media coverage is approximate | #493 |
| P-TOOL-77 | Bristle brushes | Y | Y | Y | Complete | in-scope | crates/pictura-paint/src/bristle.rs; crates/pictura-app/cpp/panels/bristle_preview.cpp; crates/pictura-codec/src/preset_library/brush.rs | automated:tst_bristle_brushes::importedBristlePresetApplies | Bristle physics and tilt projection are approximations; the turnable preview is CPU-drawn and does not follow the live pen; .abr keys come from public parsers and are not confirmed with a CS6 file; clumping is kept, not applied | — |
| P-TOOL-78 | Mixer brush engine | Y | Y | Y | Complete | in-scope | crates/pictura-paint/src/mixer.rs | none | Sampled load and mixing math are approximations | #540 |
| P-TOOL-79 | Brush presets and .abr libraries | Y | Y | Y | Partial | in-scope | crates/pictura-codec/src/preset_library/brush.rs; crates/pictura-app/cpp/panels/brush_picker_sections.cpp | automated:tst_brush_picker_sections::importedFileNamesItsSection | Sampled and bristle tips import from .abr versions 6, 7, 9 and 10, and the picker creates, renames and moves brush groups; versions 1 and 2, erodible tips, dynamics, .abr export, and the Brush Presets panel are missing | #608 |
| P-TOOL-80 | Airbrush held dabs | Y | Y | Y | Complete | in-scope | crates/pictura-paint/src | none | 20 dabs/s approximation | #1120 |
| P-TOOL-81 | Measurement scale, presets, and exporters | N/A | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | edition:Extended-only; shipped #635 | — |
| P-TOOL-82 | Content-Aware Scale | Y | Y | Y | Partial | in-scope | crates/pictura-render/src/document_ops/layer_ops/content_aware/; crates/pictura-app/src/cxxqt_object/impl_transform/content_aware.rs | none | Unverified forward-energy approximation with Amount and alpha-channel Protect; bounded work, no skin-tone protection; attached masks, selected pixels above 8-bit, and converted-mode layers without retained source channels are refused | #528 |
| P-TOOL-83 | Puppet Warp | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/puppet_warp_editor.cpp; crates/pictura-ops/src/puppet_warp.rs | automated:tst_puppet_warp::applyCancelUndo | Approximate CPU mesh for bounded 8/16/32-bit RGB/Gray pixels, raster and vector masks, and embedded Smart Objects through a non-destructive Smart Filter. Actions record and replay an app-native step with target-relative pins, headless or modal. Qt coverage: nativeDepthTarget, vectorMaskTarget, smartObjectTarget, actionReplay, actionModalReplay | #1792 |

### Selections & masking

Source list: named Select-menu capabilities and the selection-mask engine.

| ID | Feature | S | E | CC | Status | Scope | Evidence | Check | Notes | Tracking |
|---|---|---|---|---|---|---|---|---|---|---|
| P-SEL-01 | Select All | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/menu_registrar.cpp | none | — | — |
| P-SEL-02 | Deselect | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-SEL-03 | Reselect | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-SEL-04 | Inverse | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-SEL-05 | All Layers | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-SEL-06 | Deselect Layers | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-SEL-07 | Similar Layers | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-SEL-08 | Colour Range | Y | Y | Y | Partial | in-scope | crates/pictura-select/src | none | Skin tones, localised clusters, out-of-gamut, previews, and save/load ship; Detect Faces, .axt import, and per-session persistence remain | SEL-5 |
| P-SEL-09 | Refine Edge | Y | Y | Y | Complete | in-scope | crates/pictura-select/src | none | Interactive Refine Radius and Erase brushes ship; the CC workspace, Onion Skin, mask Brush, and Refine Hair remain | — |
| P-SEL-10 | Modify: Border, Smooth, Expand, Contract, Feather | Y | Y | Y | Complete | in-scope | crates/pictura-select/src | none | — | — |
| P-SEL-11 | Grow and Similar | Y | Y | Y | Complete | in-scope | crates/pictura-select/src | none | — | — |
| P-SEL-12 | Transform Selection | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | #526 |
| P-SEL-13 | Save Selection | Y | Y | Y | Complete | in-scope | crates/pictura-app/src/cxxqt_object/impl_selection/save_load.rs; crates/pictura-select/src/native_channel.rs; crates/pictura-core/src/channels.rs | automated:pictura-app::save_selection_into_high_depth_channel_combines_at_native_precision | Selected Areas polarity and 16/32-bit native extra-channel storage ship; high-depth layer-mask destinations remain a follow-up | #1331 |
| P-SEL-14 | Load Selection | Y | Y | Y | Complete | in-scope | crates/pictura-app/src/cxxqt_object/impl_selection/save_load.rs; crates/pictura-select/src/native_channel.rs; crates/pictura-core/src/channels.rs | automated:pictura-app::load_selection_narrows_high_depth_channel | Selected Areas polarity and 16/32-bit native extra-channel loading ship; high-depth layer-mask destinations remain a follow-up | #1331 |
| P-SEL-15 | Quick Mask | Y | Y | Y | Complete | in-scope | crates/pictura-select/src | none | — | #172 |
| P-SEL-16 | Apply Image | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | #609 |
| P-SEL-17 | Calculations | Y | Y | Y | Complete | in-scope | crates/pictura-render/src/calculations.rs | none | Add, Subtract, Multiply, Darken, and Lighten with channel and mask sources | — |
| P-SEL-18 | Channel Options (Masked and Selected Areas) | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/frame_selection_dialogs.cpp | none | Masked and Selected Areas polarity, persisted as DisplayInfo 1077 | — |
| P-SEL-19 | Selection channels and alpha channels | Y | Y | Y | Complete | in-scope | crates/pictura-app/src/cxxqt_object/impl_selection/save_load.rs; crates/pictura-app/src/cxxqt_object/channels/imp.rs; crates/pictura-select/src/native_channel.rs; crates/pictura-core/src/channels.rs; crates/pictura-codec/src/read.rs; crates/pictura-codec/src/write.rs | automated:pictura-codec::psd_tools_reads_high_depth_extra_channels | Combine, layer-mask target, channel names, polarity, and 16/32-bit native extra channels ship; high-depth layer-mask destinations remain a follow-up | #1331 |
| P-SEL-20 | Anti-aliased selection rasterisation | Y | Y | Y | Complete | in-scope | crates/pictura-select/src | none | Control-server selection ops remain binary | #614 |
| P-SEL-21 | Selection combine operations | Y | Y | Y | Complete | in-scope | crates/pictura-select/src | none | — | #615 |
| P-SEL-22 | Cross-image channel duplication and outline drag | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | #1332 |

### Adjustments & filters

Source list: the Image > Adjustments list (24 rows; 26 commands when Auto Tone/Contrast/Color are counted separately) plus the Filter menu submenus and stand-alone filters.

| ID | Feature | S | E | CC | Status | Scope | Evidence | Check | Notes | Tracking |
|---|---|---|---|---|---|---|---|---|---|---|
| P-IMG-01 | Brightness/Contrast | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src/bc_curve.rs; crates/pictura-codec/src/layer_content/brightness_contrast.rs | automated:pictura-adjust::legacy_matches_photoshop_points | Legacy exact against Photoshop; normal curve fitted to Photoshop probes (≤3 levels); Use Legacy in dialog and Properties; `brit`/`CgEd` interop | #1871 |
| P-IMG-02 | Levels | Y | Y | Y | Partial | in-scope | crates/pictura-adjust/src; crates/pictura-app/cpp/levels_dialog.cpp | automated:tst_levels_canvas_controls::levelsAltDragClips | RGB and Grayscale eyedroppers and clipping preview ship; CS6 and native-depth behavior remain unverified | #560 |
| P-IMG-03 | Curves | Y | Y | Y | Partial | in-scope | crates/pictura-adjust/src | none | Secondary controls implemented; CMYK/Lab and histogram display are approximations | #561 |
| P-IMG-04 | Exposure | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src | none | — | — |
| P-IMG-05 | Vibrance | Y | Y | Y | Partial | in-scope | crates/pictura-adjust/src | none | Auto uses a bounded sample and presets use Pictura format | #564 |
| P-IMG-06 | Hue/Saturation | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src; crates/pictura-app/cpp/hue_saturation_dialog.cpp; crates/pictura-app/cpp/panels/color_range_bar.cpp | automated:tst_hue_saturation_controls::colorizePreviewsAndApplies | Colorize, range-band editing, eyedroppers, on-image tool, and Colorize presets ship; Colorize and range blending are approximations | #573 |
| P-IMG-07 | Colour Balance | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src | none | — | #572 |
| P-IMG-08 | Black & White | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src | none | — | — |
| P-IMG-09 | Photo Filter | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src | none | — | — |
| P-IMG-10 | Channel Mixer | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src | none | — | #571 |
| P-IMG-11 | Colour Lookup | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src | none | — | — |
| P-IMG-12 | Invert | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src | none | — | — |
| P-IMG-13 | Posterize | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src | none | — | — |
| P-IMG-14 | Threshold | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src; crates/pictura-app/cpp/panels/adjustment_controls.cpp | none | Histogram samples large inputs and approximates specialized clipping and knockout cases | #563 |
| P-IMG-15 | Gradient Map | Y | Y | Y | Partial | in-scope | crates/pictura-adjust/src | none | Dither and CS6 print-toning presets remain | #574 |
| P-IMG-16 | Selective Colour | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src; crates/pictura-app/cpp/menu_adjust.cpp | none | Composite-channel gate and preset whitelist. Family weighting is modelled. | #577 |
| P-IMG-17 | Shadows/Highlights | Y | Y | Y | Partial | in-scope | crates/pictura-adjust/src | none | Local-surround operator and controls implemented; 32-bit and Smart Filter support remain | #996 |
| P-IMG-18 | HDR Toning | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src; crates/pictura-app/cpp/hdr_toning_curve_page.cpp | automated:tst_hdr_toning_curve::toningDialogAppliesTheCurve | Approximate closed CS6 kernels; the Toning Curve remaps luminance on the image's EV axis with per-point Corner (approximate); presets carry the identity curve | #1794 |
| P-IMG-19 | Desaturate | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src | none | — | — |
| P-IMG-20 | Match Colour | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src/match_color.rs; crates/pictura-app/cpp/match_color_dialog.cpp; crates/pictura-app/cpp/menu_adjust.cpp | automated:tst_match_color::canvasFeedback | The modeless dialog identifies the destination, previews named sources including layers of the current document, and keeps Info interactive (#575). Lab statistics transfer approximates the closed algorithm | — |
| P-IMG-21 | Replace Colour | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src | none | — | — |
| P-IMG-22 | Equalize | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src | none | — | — |
| P-IMG-23 | Auto Tone, Auto Contrast, and Auto Colour | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src | none | — | #578 |
| P-IMG-24 | Variations | Y | Y | Y | Complete | in-scope | crates/pictura-adjust/src/variations.rs; crates/pictura-app/cpp/variations_dialog.cpp | automated:tst_variations::menuAndDepthAvailability | 8-bit thumbnail-grid dialog; destructive on a raster layer and a Smart Filter on an embedded Smart Object (#1860); the kernel is a documented approximation | #1859 |
| P-FLT-01 | Blur family | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | members:8/8 | #594 |
| P-FLT-02 | Blur Gallery | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | members:3/3 | — |
| P-FLT-03 | Brush Strokes family | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | members:8/8 | — |
| P-FLT-04 | Distort family | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | members:12/12 | — |
| P-FLT-05 | Noise family | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | members:5/5 | #593 |
| P-FLT-06 | Pixelate family | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | members:7/7 | — |
| P-FLT-07 | Render family (excluding Lighting Effects) | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | members:4/4 | — |
| P-FLT-08 | Sharpen family | Y | Y | Y | Partial | in-scope | crates/pictura-filters/src | none | members:5/5; Smart Sharpen Basic/Advanced split remains | FILT-4 |
| P-FLT-09 | Sketch family | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | members:14/14 | — |
| P-FLT-10 | Stylize family | Y | Y | Y | Partial | in-scope | crates/pictura-filters/src | none | members:9/9; eight Stylize filters are absent from the Filter Gallery category | FILT-5 |
| P-FLT-11 | Texture family | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | members:6/6 | — |
| P-FLT-12 | Video family | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | members:2/2 | #344 |
| P-FLT-13 | Other family | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | members:5/5 | #364 |
| P-FLT-14 | Artistic family | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src; crates/pictura-app/cpp | none | members:15/15; kernels are approximations | #597 |
| P-FLT-15 | Filter Gallery | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | Bounded Gallery and Shear previews can prepare eligible cold embedded PSD/PSB sources with a stored merge. Gallery approximates the selected stack on a ready whole-image mip of an eligible sole opaque Smart Object. Other ready display pixels may provide a labelled current-image fallback. Thumbnails seed independently. | FILT-11 |
| P-FLT-16 | Liquify | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src; crates/pictura-app/cpp | none | Save/Load Mesh use Pictura's own `.msh` format; Adobe's is unpublished and refused | — |
| P-FLT-17 | Oil Paint | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | — | — |
| P-FLT-18 | Adaptive Wide Angle | Y | Y | Y | Partial | in-scope | crates/pictura-filters/src | none | Panorama correction remains (needs Photomerge) | #1698 |
| P-FLT-19 | Lens Correction | Y | Y | Y | Partial | in-scope | crates/pictura-filters/src | none | Save/Load Settings, Set Lens Default, and Alt-drag fringe isolation remain | #933 |
| P-FLT-20 | Vanishing Point | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | — | #349, #945 |
| P-FLT-21 | Camera Raw Filter | N/A | N/A | Y | Partial | in-scope | crates/pictura-app/cpp/pictura_raw_dialog.cpp; crates/pictura-app/cpp/acr/; crates/pictura-codec/src/dng/develop.rs; crates/pictura-adjust/src/light.rs | automated:tst_acr_dialog::toolbarExposesAllCameraRawTools | post-CS6:src:1; src:4; Pictura Raw is an independent approximation; ten filter tabs including Transform, Zoom, Hand, White Balance, movable RGB/Lab samplers, Targeted Adjustment, editable brush and gradient masks, color and luminance ranges, Heal/Clone, eye correction, native Pictura presets, Raw source geometry tools and file review snapshots, image-based Auto tone and white balance, Texture, local RGB and native lens JSON profiles, guided and image-based Upright, editable Lens hue ranges, reversible panel defaults, live parametric curve, Alt toning preview, fractional sharpening, noise, grain and vignette refinements, reset to opening settings, Fit, keyboard zoom, zoom presets, Scrubby Zoom, middle-button pan, asynchronous histograms and cancellable viewport previews with tile reuse and sharp frame retention (#473), whole-level fallback for embedded Raw Smart Objects, local corrections, straightening and nonlocal transforms (#2101), synchronized stacked, side-by-side and split comparisons, histogram clipping toggles, draggable curve splits, point coordinate fields and persisted tool state ship (#473); local corrections, process, transform and profile rendering are approximate. Depth ranges require a compatible GDepth JPEG opened in Raw | #633 |
| P-FLT-22 | Lighting Effects | Y | Y | Y | Unknown | in-scope | crates/pictura-filters/src/render/lighting.rs | none | conflict:11; src:3; the general filter reference predates CC 28.0 and the former 3D FAQ now redirects; availability in CC 28.0 is unverified | follow-up:verify the menu and filter in Photoshop CC 28.0 |
| P-FLT-23 | Extract and Pattern Maker | Y | Y | Y | Missing | non-goal | — | none | Optional CS6 plug-ins; not a parity target | non-goal:ROADMAP.md:705 |
| P-FLT-24 | Digimarc watermark | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | Approximate spread-spectrum carrier; not Digimarc-compatible | #350 |
| P-FLT-25 | Fade | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | #491 |
| P-FLT-26 | Smart Filter chain | Y | Y | Y | Partial | in-scope | crates/pictura-render/src | none | some Smart Filter variants remain | LAY-15 |
| P-FLT-27 | Per-Smart-Filter blend and opacity | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src/smart_filter/mod.rs; crates/pictura-render/src/smart_filter.rs; crates/pictura-app/cpp/smart_filter_blending_dialog.cpp | automated:tst_layers_smart_filters::blendingOptionsCommitAndUndo | Per-filter blend mode and opacity in `blendOptions`, rendered with Fade semantics; dialog previews and commits one undo state; mode gating follows Fade | #998 |
| P-FLT-28 | Shadow/Highlight as a Smart Filter | Y | Y | Y | Complete | in-scope | crates/pictura-app/src/cxxqt_object/filter_tools/smart_apply.rs; crates/pictura-render/src/smart_filter.rs | automated:tst_smart_filter_apply::shadowHighlightAppendsSmartFilter | Applies, previews and re-edits as a Pictura-only generic record; Photoshop shows the row but does not render it | #996 |
| P-FLT-29 | White filter mask and Add Filter Mask | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src/smart_filter/mod.rs; crates/pictura-render/src/document_ops/layer_ops/mask_edit.rs; crates/pictura-app/cpp/panels/layers_panel.cpp; crates/pictura-app/cpp/panels/layers_panel_events.cpp | automated:tst_layers_smart_filters::paintSmartFilterMaskCoverageUndoAndPersist | Shared Layers group mask with layer-sized document-aspect thumbnail, activation target, Alt-click solo/Alt+Shift overlay, editable coverage through Brush/Eraser/Fill/filter routes, thumbnail updates, distinct mask targeting, Shift-click bypass, retained coverage, undo/redo, save/reopen, deselect after apply, and Add Filter Mask. Photoshop file interchange remains tracked in #999 | — |
| P-FLT-30 | Lens Blur, Displace, and Adaptive Wide Angle as Smart Filters | Y | Y | Y | Partial | in-scope | crates/pictura-render/src/document_ops/smart_filter_apply.rs | none | Adaptive Wide Angle ships (#891); Lens Blur and Displace remain | #1001 |
| P-FLT-31 | Photoshop validation of authored filter masks | Y | Y | Y | Missing | in-scope | — | none | No Photoshop round-trip validation | #999 |
| P-FLT-32 | Smart Filter chain off the UI thread | Y | Y | Y | Missing | in-scope | — | none | Chain renders on the UI thread | #1002 |
| P-FLT-33 | Fade disabled on a Smart Object | Y | Y | Y | Complete | in-scope | crates/pictura-filters/src | none | — | #1004 |
| P-FLT-34 | Generative Fill and Generative Expand | N/A | N/A | Y | Missing | non-goal | — | none | post-CS6:src:4; Adobe cloud/AI service; local-only editor | non-goal:feasibility:76 |
| P-FLT-35 | Generate Image and Prompt to Edit | N/A | N/A | Y | Missing | non-goal | — | none | post-CS6:src:4; Adobe cloud/AI service | non-goal:feasibility:76 |
| P-FLT-36 | Neural Filters and Sky Replacement | N/A | N/A | Y | Missing | non-goal | — | none | post-CS6:src:4; Adobe cloud/AI service | non-goal:feasibility:76 |
| P-FLT-37 | Generative Upscale, Relight, and Generative Restyle | N/A | N/A | Y | Missing | non-goal | — | none | post-CS6:src:4; Adobe cloud/AI service | non-goal:feasibility:76 |
| P-FLT-38 | Quick Compare | N/A | N/A | Y | Complete | in-scope | crates/pictura-app/cpp/image_view_compare.cpp | none | post-CS6:src:4; split and Single views against the opened state, toolbox and View entry points, compare bars (#1515) | — |
| P-FLT-39 | Enhance Edge and AI Assisted Editor | N/A | N/A | Y | Missing | non-goal | — | none | post-CS6:src:4; Adobe cloud/AI service | non-goal:feasibility:76 |
| P-FLT-40 | Clarity and Dehaze adjustment layer | N/A | N/A | Y | Complete | in-scope | crates/pictura-adjust/src/tonal.rs; crates/pictura-codec/src/layer_content/basic.rs; crates/pictura-render/src/adjustment_catalogue.rs | none | post-CS6:src:4; editable CPU layer with pointwise midtone contrast and black-point approximations, without spatial detail extraction or atmospheric modelling. Private PkCD block reopens in Pictura only (#1516) | — |
| P-FLT-41 | Light adjustment layer | N/A | N/A | Y | Complete | in-scope | crates/pictura-adjust/src/light.rs; crates/pictura-codec/src/layer_content/light.rs; crates/pictura-render/src/gpu/shader.rs | none | post-CS6:src:4; the Camera Raw Light group (Exposure, Contrast, Highlights, Shadows, Whites, Blacks) as an editable layer and an Image > Adjustments dialog at 8, 16 and 32 bits on the CPU, sharing Pictura Raw's tone kernel, with a GPU compositing route for 8-bit documents (#1724); the tone curves are approximated; saved under a project-owned key Photoshop does not read (#1517) | — |
| P-FLT-42 | Variations as a Smart Filter | Y | Y | Y | Complete | in-scope | crates/pictura-app/src/cxxqt_object/filter_tools/smart_apply.rs; crates/pictura-render/src/smart_filter.rs | automated:tst_smart_filter_apply::variationAppendsSmartFilter | Applies, previews and re-edits as a Pictura-only generic record; Photoshop shows the row but does not render it | #1860 |

### Type & vector

Source list: Type menu and Character/Paragraph capabilities plus type on path, warp text, type styles, and font handling.

| ID | Feature | S | E | CC | Status | Scope | Evidence | Check | Notes | Tracking |
|---|---|---|---|---|---|---|---|---|---|---|
| P-TYP-01 | Point type | Y | Y | Y | Complete | in-scope | crates/pictura-render/src/type_layer.rs | none | — | — |
| P-TYP-02 | Area type | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | #683 |
| P-TYP-03 | Type on path | Y | Y | Y | Complete | in-scope | crates/pictura-render/src; crates/pictura-render/src/type_path_edit.rs | none | The Type Path is edited with Path and Direct Selection (anchors, handles, whole path), with start and end markers and flip-by-drag; marker hit area and the marker drag's history label are approximated | #683, #1684 |
| P-TYP-04 | Warp text | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | #684 |
| P-TYP-05 | Character panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | #517 |
| P-TYP-06 | Paragraph panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | #518 |
| P-TYP-07 | Character Styles panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | #519 |
| P-TYP-08 | Paragraph Styles panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | — |
| P-TYP-09 | Glyphs panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | — |
| P-TYP-10 | Missing fonts and missing glyph protection | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | #685 |
| P-TYP-11 | Type colour picker | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TYP-12 | RTL paragraph direction and justification | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | #518 |
| P-TYP-13 | Faux bold, italic, underline, fractional widths, and tsume | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | #517 |
| P-TYP-14 | Variable fonts | N/A | N/A | Y | Partial | in-scope | crates/pictura-render/src/font_instance.rs | automated:pictura-render::bold_instance_renders_heavier | post-CS6:src:4; a named instance the font picker lists renders at its fvar coordinates; no axis sliders yet (#1442) | #1518 |
| P-TYP-15 | OpenType feature UI | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels/character_panel.cpp; crates/pictura-app/cpp/menu_type.cpp; crates/pictura-render/src/type_style.rs | none | The Character panel exposes eight shared toggles with per-font gating; the Type menu adds Oldstyle and Ornaments and gates on the editable target. The engine shapes all ten. | — |
| P-TYP-16 | Dynamic text on shapes and paths | N/A | N/A | Y | Complete | in-scope | crates/pictura-render/src/type_dynamic.rs; crates/pictura-app/cpp/panels/properties_dynamic_text.cpp | none | post-CS6:src:4; Circle, Arch, Bow and On Path with an auto-fitted size, Position and Reverse Direction; preset geometry and fit are approximated; saved as plain type on a path plus a private key | — |
| P-TYP-17 | Type masks | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-TYP-18 | Font family picker | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-TYP-19 | Type rasterisation | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-TYP-20 | Dynamic Text block auto-fit | N/A | N/A | Y | Complete | in-scope | crates/pictura-render/src/type_block.rs; crates/pictura-app/cpp/panels/properties_dynamic_text.cpp | none | post-CS6:src:4; Block sizes each line to span the box and fits the stack to it, with Word Gap and Line Gap; the break and fit are approximated; horizontal type only; saved as plain paragraph type plus a private key | — |
| P-TYP-21 | Install fonts from a font service | N/A | N/A | Y | Complete | in-scope | crates/pictura-app/cpp/google_fonts_dialog.cpp; crates/pictura-app/cpp/google_fonts_store.cpp | automated:tst_google_fonts::installRegistersFace | post-CS6:src:4; Google Fonts from a pinned github.com/google/fonts commit in place of CC's Adobe Fonts activation: search, category/language/style filters, in-face previews, per-variant install with licence and SHA-256 provenance, restore at start, and a Find in Google Fonts route from the missing-font alert | #1442 |
| P-TYP-22 | Character styles within one type layer | Y | Y | Y | Partial | in-scope | crates/pictura-render/src/type_runs.rs; crates/pictura-app/cpp/type_style_runs.cpp | automated:tst_type_character_runs::resizesOnlyTheSelectedWord | Font, size, colour and the other character settings apply to the selection, the caret, or the whole layer, and are saved in the PSD; vertical, on-path, warped and Dynamic Text layers keep one style; line metrics of mixed text are approximated | #2015 |

### Color & bit depth

Source list: Image > Mode, Color Settings, picker, and swatch capabilities.

| ID | Feature | S | E | CC | Status | Scope | Evidence | Check | Notes | Tracking |
|---|---|---|---|---|---|---|---|---|---|---|
| P-CLR-01 | RGB colour mode | Y | Y | Y | Complete | in-scope | crates/pictura-color/src/lib.rs | none | — | — |
| P-CLR-02 | Grayscale colour mode | Y | Y | Y | Complete | in-scope | crates/pictura-color/src | none | — | — |
| P-CLR-03 | CMYK colour mode | Y | Y | Y | Complete | in-scope | crates/pictura-color/src | none | — | — |
| P-CLR-04 | Lab colour mode | Y | Y | Y | Complete | in-scope | crates/pictura-color/src | none | — | — |
| P-CLR-05 | Indexed colour mode | Y | Y | Y | Complete | in-scope | crates/pictura-color/src | none | — | — |
| P-CLR-06 | Bitmap colour mode | Y | Y | Y | Complete | in-scope | crates/pictura-color/src | none | — | — |
| P-CLR-07 | Duotone colour mode | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/duotone_options_dialog.cpp; crates/pictura-render/src/document_ops/mode/duotone.rs | automated:tst_duotone_options::duotoneSeparationsUndo | One to four inks, curves, display overprints, .ADO, mode-8 PSD/PSB and Multichannel spot plates. Display and interpolation are approximate. Info ink percentages, print separations and proprietary ink libraries remain. | #553 |
| P-CLR-08 | Multichannel colour mode | Y | Y | Y | Partial | in-scope | crates/pictura-render/src/document_ops/mode/multichannel.rs; crates/pictura-codec/src/multichannel.rs | none | 8/16-bit conversion and PSD/PSB plates; spot preview approximate; arbitrary rotation and perspective crop unavailable | #554 |
| P-CLR-09 | 8-bit per channel | Y | Y | Y | Complete | in-scope | crates/pictura-core/src | none | — | — |
| P-CLR-10 | 16-bit per channel | Y | Y | Y | Complete | in-scope | crates/pictura-core/src | none | — | — |
| P-CLR-11 | 32-bit per channel | Y | Y | Y | Partial | in-scope | crates/pictura-core/src; crates/pictura-app/cpp/frame_hdr.cpp | none | HDR preview and Info readout ship; native float Brush painting and full HDR TIFF round trips remain | #570 |
| P-CLR-12 | Image mode conversion | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | — | — |
| P-CLR-13 | Colour Table, Indexed transparency, and Forced palette | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/color_table_dialog.cpp; crates/pictura-render/src/document_ops/mode/indexed.rs | automated:tst_image_mode::colorTableActRoundTrip | Entry and range edits, ACT files, forced colours, and a transparent palette index | #555 |
| P-CLR-14 | Bitmap Halftone Screen and Custom Pattern | Y | Y | Y | Complete | in-scope | crates/pictura-render/src/document_ops/mode/flat.rs; crates/pictura-app/cpp/bitmap_mode_dialog.cpp | none | Screen geometry is a behavioral approximation | — |
| P-CLR-15 | Assign Profile | Y | Y | Y | Complete | in-scope | crates/pictura-color/src | none | — | — |
| P-CLR-16 | Convert to Profile | Y | Y | Y | Complete | in-scope | crates/pictura-color/src | none | — | #568 |
| P-CLR-17 | Colour Settings | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/color_settings_dialog.cpp; crates/pictura-app/src/cxxqt_object/color_management; crates/pictura-codec/src/gray_profile.rs | automated:tst_color_settings::grayAndSpotRegistered | `.csf` save/load, working spaces, installed-profile discovery, and per-model RGB/CMYK/Gray open policies ship; the working Gray drives Grayscale display, Image > Mode, and Gray Assign/Convert; the working Spot's dot gain drives the Multichannel spot-plate and PDF Duotone previews (canvas ink preview is #513); Preserve/Off policies and advanced values use a Pictura-private CSF tag | — |
| P-CLR-18 | Colour picker and gamut alerts | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | #600 |
| P-CLR-19 | Colour Libraries (PANTONE) | Y | Y | Y | Complete | in-scope | crates/pictura-color/src/library.rs; crates/pictura-app/cpp/color_library_dialog.cpp; crates/pictura-app/src/cxxqt_object/color_management/books.rs | automated:tst_color_library::acceptAppliesColorAndMetadata | Adobe Color Book (`.acb`) import and the picker's Custom Colors dialog; independently authored sample books ship and no third-party catalog data is bundled (OVR-004); the accepted spot identity is retained on the picker but not yet consumed by Swatches (#605) or spot channels (#513) | #600 |
| P-CLR-20 | HUD colour picker | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/hud_color_picker.cpp | automated:tst_color_picker::hudGestureCommitsForeground | Persistent Qt raster overlay with left picks and an on-HUD mode switch. Wayland/XCB device checks in the change test plan | #601 |
| P-CLR-21 | HDR colour picker | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/hdr_color_picker.cpp | none | Float picker and swatch conversion ship; native float Brush painting remains | #602 |
| P-CLR-22 | 16/32-bit picker fields | Y | Y | Y | Missing | in-scope | — | none | No depth-aware fields | #604 |
| P-CLR-23 | ACO and ASE swatch libraries | Y | Y | Y | Complete | in-scope | crates/pictura-codec/src/preset_library/swatches.rs; crates/pictura-app/cpp/preset_manager.cpp | manual:native Photoshop and Illustrator exchange | Swatches preserves native color records, supports nested ASE groups and selected export, and offers a save-first replacement prompt (#605) | — |
| P-CLR-24 | Gradient Editor | Y | Y | Y | Complete | in-scope | crates/pictura-paint/src | none | — | #598 |
| P-CLR-25 | Define Pattern and .pat library | Y | Y | Y | Partial | in-scope | crates/pictura-paint/src/scripted.rs; crates/pictura-app/cpp/fill_dialog.cpp; crates/pictura-codec/src/patterns.rs; crates/pictura-codec/src/preset_library | automated:pictura-paint::brick_matches_capture | Define Pattern, .pat import/export and the five default scripted layouts fitted to a committed Photoshop CC 2015 capture set (CS6 assumed unchanged) ship with an oracle that checks the visual envelope; script parameters and non-default symmetry groups remain | #1806 |
| P-CLR-26 | Pattern Overlay Snap To Origin and Texture sub-options | Y | Y | Y | Partial | in-scope | crates/pictura-render/src | none | Snap To Origin and Texture remain | #606 |
| P-CLR-27 | ICC colour management | Y | Y | Y | Complete | in-scope | crates/pictura-color/src | none | — | — |
| P-CLR-28 | 32-bit preview options | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/frame_hdr.cpp | none | Preview controls and Pictura PSD/PSB persistence ship; Adobe resource interoperability remains unverified | #570 |
| P-CLR-29 | Proof Setup and Gamut Warning | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/frame_proof.cpp; crates/pictura-app/src/cxxqt_object/proofing/gamut.rs | none | Little CMS classifies display-sRGB samples for the canvas warning; warning colour and opacity are configurable | — |

### Automation & extensibility

Pictura also provides a local MCP bridge outside the Adobe feature comparison.
It supports legacy handshakes through 2025-11-25 and stateless 2026-07-28
discovery and tool calls (`crates/pictura-mcp/src/server.rs`, #1080).

Source list: File > Automate, Scripts, Actions, and plug-in capabilities.

| ID | Feature | S | E | CC | Status | Scope | Evidence | Check | Notes | Tracking |
|---|---|---|---|---|---|---|---|---|---|---|
| P-AUT-01 | Actions panel and engine | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels/actions_panel.cpp | none | — | #301 |
| P-AUT-02 | Action recording and playback | Y | Y | Y | Complete | in-scope | crates/pictura-script/src | none | App-native events; not Adobe-interoperable | #301 |
| P-AUT-03 | File > Automate > Batch | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/batch_runner.cpp; crates/pictura-app/cpp/panels/files_panel.cpp | none | Bridge source reads the Files panel selection or current folder; the Import source remains | #1406 |
| P-AUT-04 | Image Processor | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/image_processor_run.cpp | none | Bounded folder and plain Open Files sources, three output formats, transient first-Raw settings and scratch rotation actions; broader modes and action commands remain | #619 |
| P-AUT-05 | Conditional Mode Change | Y | Y | Y | Partial | in-scope | crates/pictura-script/src/player.rs; crates/pictura-app/cpp/frame_commands.cpp | none | Pictura-native conditional actions; Duotone and Adobe event interchange remain | #619 |
| P-AUT-06 | PDF Presentation | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/pdf_presentation_run.cpp | none | Multipage PDF and full-screen presentations with source duplication, sorting, reordering, page timing and standard transitions from PNG/JPEG and simple open documents. Looping, page backgrounds, metadata captions and broader sources remain | #619 |
| P-AUT-07 | Contact Sheet II | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/contact_sheet_run.cpp | none | Bounded PNG/JPEG folder sources, grid, captions and layered or flattened pages; Bridge remains | #619 |
| P-AUT-08 | Picture Package | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/picture_package.cpp | none | Pictura layouts and PNG/JPEG files; Adobe presets, active document and Bridge sources remain | #619 |
| P-AUT-09 | Photomerge | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/photomerge_dialog.cpp | none | Approximate projections, overlap alignment and layered masks for PNG/JPEG; Adobe algorithm parity unverified | #619 |
| P-AUT-10 | Web Photo Gallery | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/web_photo_gallery.cpp | none | Original Grid and List styles, local HTML and JPEG outputs; Adobe templates and full metadata preservation remain | #619 |
| P-AUT-11 | Create Droplet | Y | Y | Y | Complete | in-scope | crates/pictura-script/src/droplet.rs; crates/pictura-app/cpp/frame_droplet.cpp | automated:tst_droplet_run::headlessRunWritesTheDestination | Portable `.opd` JSON droplets, a `--droplet` command line and an optional Linux launcher replace the CS6 executable; Adobe droplet programs are not read or written | — |
| P-AUT-12 | Scripting host and DOM | Y | Y | Y | Partial | in-scope | crates/pictura-script/src/script_host.rs; crates/pictura-app/cpp/script_host.cpp | manual:portable helper and DOM smoke | Isolated QuickJS for Browse and installed scripts, active-layer DOM edits, Hide Action Manager operation, and approved Open/New notifiers; broader API and JSX compatibility remain | #620 |
| P-AUT-13 | Script console, sandbox, and security prompt | Y | Y | Y | Missing | in-scope | — | none | No script console | #621 |
| P-AUT-14 | ExtendScript and JSX compatibility | Y | Y | Y | Missing | non-goal | — | none | Adobe-specific object model | non-goal:feasibility:79 |
| P-AUT-15 | Variables and data-driven graphics | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | #622 |
| P-AUT-16 | Rust C-ABI plug-in loader | Y | Y | Y | Complete | in-scope | crates/pictura-plugin/src; crates/pictura-app/cpp/plugin_host.cpp; crates/pictura-app/cpp/plugin_manager_dialog.cpp | automated:tst_plugin_sdk::managerListsAndToggles | Rust C-ABI loader, discovery (`~` suppression, additional folder, duplicate ids), capability negotiation, selector dispatch, Plug-in manager dialog, Plug-ins preferences page, About Plug-in dialog and error banner; format extensions derive from the id tail until a future ABI field, and Adobe binaries remain an unsupported non-goal | #623 |
| P-AUT-17 | Adobe .8bf plug-in compatibility | Y | Y | Y | Missing | non-goal | — | none | Adobe host ABI is proprietary | non-goal:feasibility:78 |
| P-AUT-18 | Mini Bridge and the Files panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels/files_panel.cpp; crates/pictura-app/cpp/panels/files_model.cpp; crates/pictura-app/src/cxxqt_object/helpers/browser.rs | automated:tst_files_panel::menuAndSurface | Mini Bridge itself is an intentional non-goal (Bridge/SwitchBoard/Flash); the native Files panel replacement ships in `Window > Panels > Files` with favorites, folder tree, lazy thumbnails, preview/metadata, open/place/drag actions and persisted browser preferences | — |
| P-AUT-19 | Libraries | N/A | N/A | Y | Missing | non-goal | — | none | post-CS6:src:4; Adobe cloud service | non-goal:feasibility:76 |
| P-AUT-20 | Cloud Documents | N/A | N/A | Y | Missing | non-goal | — | none | post-CS6:src:4; Adobe cloud service | non-goal:feasibility:76 |
| P-AUT-21 | Share for Review | N/A | N/A | Y | Missing | non-goal | — | none | post-CS6:src:4; Adobe cloud service | non-goal:feasibility:76 |
| P-AUT-22 | UXP plug-ins | N/A | N/A | Y | Missing | non-goal | — | none | post-CS6:src:4; Adobe ecosystem | non-goal:feasibility:76 |
| P-AUT-23 | Merge To HDR Pro | Y | Y | Y | Partial | in-scope | crates/pictura-core/src/hdr_merge.rs; crates/pictura-app/cpp/merge_to_hdr_dialog.cpp | none | Approximate CPU merge with full-screen zoomable pyramid preview, source toggles, editable tone curves, and 32-bit float output; native-depth inputs, persisted white point, and Adobe settings interchange remain | #558 |
| P-AUT-24 | Crop and Straighten Photos | Y | Y | Y | Partial | in-scope | crates/pictura-ops/src/scan.rs | none | Approximate split and straightening for flat scans with separated, contrasting photos | #619 |

### Shell, panels & preferences

Source list: Window-menu panels, Preferences panes, workspaces, shortcuts, and accessibility.

| ID | Feature | S | E | CC | Status | Scope | Evidence | Check | Notes | Tracking |
|---|---|---|---|---|---|---|---|---|---|---|
| P-PAN-01 | Layers panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels/layers_panel.cpp | automated:tst_alt_drag_duplicate::altDropCopiesTheRow | Numeric Opacity and Fill shortcuts (#523), a Shape kind filter (#1735), and Alt-drag duplication of rows (#312) | — |
| P-PAN-02 | History panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels; crates/pictura-app/cpp/menu_edit.cpp | automated:tst_edit_clipboard::purgeCommands | Edit > Purge > Histories and All preserve snapshots across open documents (#1269) | — |
| P-PAN-03 | Channels panel | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/panels | none | Spot channels, Split/Merge, and Panel Options remain | #513 |
| P-PAN-04 | Paths panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels; crates/pictura-select/src/trace_path.rs; crates/pictura-codec/src/raster_metadata/mod.rs | automated:pictura-codec::psd_tools_reads_the_paths_in_tiff | Make Work Path (approximate Bézier fit), Clipping Path (PSD, EPS and TIFF), the panel menu, Panel Options thumbnail size, and the Fill/Stroke Path and Subpath dialogs (every CS6 stroke tool; approximate Simulate Pressure) ship | — |
| P-PAN-05 | Colour panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels/color_panel.cpp | automated:tst_color_picker::colorPanelRgbFieldsEditActiveSwatch | Editable hex and RGB fields, single-click foreground/background selection, and double-click picker entry (#1943) | — |
| P-PAN-06 | Swatches panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels/swatches_panel.cpp | automated:tst_swatches_panel::groupedStoreRoundTrip | Nested groups, name search, separate recents, drag ordering, selected library exports, and persisted display modes (#605) | — |
| P-PAN-07 | Info panel | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/panels/info_panel.cpp | automated:tst_info_panel::documentDetailsShowDimensionsModeAndState | Info remains interactive during Match Color (#575). Document and active-layer details ship (#1945); individual sampler cells have independent readout menus saved with the samplers in PSD (#1969); live marquee, crop, line, move, and Free Transform readouts ship (#1971); before/after readouts ship for adjustment dialogs and Properties edits (#1972); color readouts average over the Sample Size and mark out-of-gamut CMYK values (#1970); Proof Color reads the same values as Actual Color, and the Info Panel Options dialog is missing | #516 |
| P-PAN-08 | Histogram panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels/histogram_panel.cpp; crates/pictura-app/src/cxxqt_object/image_adjust/histogram | automated:tst_histogram_panel::adjustmentDialogPreviewsBothHistograms | Compact, Expanded, and All Channels views, the channel and Source menus, statistics, the cache warning and uncached refresh, 16-bit bins, the CMYK/Lab plates of converted documents, and the original/adjusted adjustment preview ship; 32-bit binning and range Percentile are approximated | — |
| P-PAN-09 | Navigator panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels/navigator_panel.cpp | none | Proxy colour, Ctrl-drag zoom area, grab-offset proxy drag, zoom buttons, and typed zoom (#520) | — |
| P-PAN-10 | Notes panel | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/panels | none | Author/colour options and annotation round-trip remain | #522 |
| P-PAN-11 | Properties panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels/properties_panel.cpp | automated:tst_adjustment_properties::keyboardSwitchesCommitLevels | Compact Document, Pixel Layer, adjustments and Masks with themed Sol icons, keyboard selectors and Shape Path. Select Subject, Remove Background and Dither are disabled (#1672) | — |
| P-PAN-12 | Adjustments panel | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/panels; assets/icons/adjustments.gradient-map.svg | automated:tst_icon_assets::gradientAdjustmentsRemainDistinct | Fill-layer presets remain (#1521) | #1521 |
| P-PAN-13 | Brush panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | — |
| P-PAN-14 | Clone Source panel | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/panels; crates/pictura-app/cpp/tool_clone_overlay.cpp | none | Clipped sample previews enabled by default with approximate blend math; source movement and shortcuts remain | #486 |
| P-PAN-15 | Character panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | #517 |
| P-PAN-16 | Paragraph panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | #518 |
| P-PAN-17 | Glyphs panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | — |
| P-PAN-18 | Paragraph Styles panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | — |
| P-PAN-19 | Character Styles panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | #519 |
| P-PAN-20 | Actions panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | #301 |
| P-PAN-21 | Layer Comps panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | — | #265 |
| P-PAN-22 | Tool Presets panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels | none | Loads `.tpl` brush/pencil payloads; saves native `.kpset` | — |
| P-PAN-23 | Styles panel | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels; crates/pictura-app/cpp/panels/style_preset_button.cpp; crates/pictura-codec/src/preset_library/style.rs | none | Thumbnails, display modes, apply/Shift-append, drag apply, create/clear/rename/delete, `.asl` load and save, original default set (not CS6 library), the Shape/Pen options-bar picker, and Blending Options in presets with the New Style checkboxes and Clear Style reset; thumbnail artwork approximate | — |
| P-PAN-24 | Measurement Log panel | N/A | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panels/measurement_log_panel.cpp; crates/pictura-app/src/cxxqt_object/annotations/measurement_log | automated: tst_measurement_log::exportProjectsVisibleTable | edition:Extended-only; dockable canvas footer, Analysis flyout and table toolbar, Auto Display, Ruler, Count and selection records, data-point presets, TSV and CSV export; selection and non-8-bit grayscale statistics are approximate | #510 |
| P-PAN-25 | Timeline panel | Y | Y | Y | Missing | non-goal | — | none | Video/Timeline is an intentional non-goal; src:1; src:7 | non-goal:feasibility:73 |
| P-PAN-26 | 3D panel | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |
| P-PAN-27 | Mini Bridge panel | Y | Y | Y | Missing | non-goal | — | none | Mini Bridge is an intentional non-goal (Bridge/SwitchBoard/Flash); replaced by the native Files panel (`P-AUT-18`, `Window > Panels > Files`) | non-goal:feasibility:76 |
| P-PAN-28 | Libraries panel | N/A | N/A | Y | Missing | non-goal | — | none | post-CS6:src:4; Adobe cloud service | non-goal:feasibility:76 |
| P-PREF-01 | General preferences | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/preferences_pane_controls.cpp | automated:tst_preference_documents::settingsSurviveARestart | Export Clipboard, Zoom With Scroll Wheel (on by default, off in CS6), Zoom Clicked Point To Center and Reset All Warning Dialogs ship; Image Interpolation controls Arbitrary rotation; Beep When Done and Dynamic Color Sliders ship, and so do Auto-Update Open Documents (documents without unsaved changes only), Resize Image During Place, the pixel-grid snap and Place Or Drag Raster Images As Smart Objects | — |
| P-PREF-02 | Interface preferences | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/preferences_pane_controls.cpp | automated:tst_preference_panes::canvasColorPerScreenMode | Theme, Brightness, a canvas colour per screen mode, Show Tool Tips, Show Transformation Values, high contrast, colour-blind patterns and reduced motion (#507) and Enable Text Drop Shadows for panel labels ship; Presentation Mode settings are out, as the spec does not define them | — |
| P-PREF-03 | File Handling preferences | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/preferences_pane_controls.cpp | automated:tst_preference_panes::saveAsFollowsTheFolderSetting | Save As To Original Folder, File Extension case and Recent File List Contains ship; Image Previews writes the PSD and PSB thumbnail, not the Macintosh icon options | — |
| P-PREF-04 | Performance preferences | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/preferences_performance.cpp; crates/pictura-app/cpp/status_readouts.cpp | manual:tst_performance_preferences covers the pane | Presets approximated; Cache Tile Size fixed at 256 px; no Basic/Normal/Advanced GPU modes (owner decision); Cache Levels default 8, not CS6's 4 | — |
| P-PREF-05 | Units & Rulers preferences | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/preferences_units_guides.cpp | automated:tst_preference_panes::typeFieldsUseTheTypeUnit | Ruler and Type units, Column Size, New Document Preset Resolutions and Point/Pica Size; the Type unit covers size and leading and defaults to Pixels, not Points | — |
| P-PREF-06 | Guides, Grid & Slices preferences | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/preferences_units_guides.cpp | automated:tst_preference_panes::overlaysFollowTheChosenAppearance | Guide, smart guide, grid and slice appearance ship, with slice badges for Image and No Image content | — |
| P-PREF-07 | Cursors preferences | Y | Y | Y | Missing | in-scope | — | none | Pane absent | UI-9 |
| P-PREF-08 | Transparency & Gamut preferences | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/preferences_dialog.cpp | automated:tst_proof_setup::gamutPreferencesUsePicturaPicker | Gamut warning colour uses the standard Pictura Color Picker and opacity has a slider with a numeric field; Transparency grid settings remain | #1939 |
| P-PREF-09 | Plug-ins preferences | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/preferences_plugins_page.cpp; crates/pictura-app/src/plugin_bridge.rs | automated:tst_plugin_sdk::preferencesPageFolderAndReload | Additional Plug-ins Folder chooser, reload button, manager shortcut and `~` suppression note; disabled ids persist | #623 |
| P-PREF-10 | Type preferences | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/preferences_dialog.cpp; crates/pictura-app/cpp/preferences_type_page.cpp | automated:tst_type_preferences::typePageUsesPhotoshopTwoColumnLayout | Photoshop two-column Type Options / Choose Text Engine Options layout, Smart Quotes, English font names, ESC-to-commit, glyph protection and the CC placeholder fill; text engine choices remain process-wide toggles | #1939 |
| P-PREF-11 | 3D preferences | N/A | Y | N/A | Missing | non-goal | — | none | edition:Extended-only; retired:src:3 | non-goal:feasibility:72 |
| P-SHELL-01 | Application frame | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/frame.cpp | none | — | — |
| P-SHELL-02 | Menu customization and enablement matrix | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/menu_customization.cpp; crates/pictura-app/cpp/menus_tab.cpp; crates/pictura-script/src/command_catalogue/enablement.rs | none | Edit > Menus, hidden and coloured items, Show All Menu Items, menu sets, and workspace capture ship; the enablement matrix follows the Help's 16- and 32-bit filter, adjustment, and selection lists and approximates the rest | #501 |
| P-SHELL-03 | Type menu | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/menu_type.cpp | none | Work path, convert to shape, find/replace, and the option rows ship; Google Fonts (#1442) and Check Spelling (#1443) stay open | #502 |
| P-SHELL-04 | View menu controls | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/frame_view.cpp; crates/pictura-app/cpp/frame_pixel_aspect.cpp | none | Show/Extras, grid, edges, paths, slices, 200%, Print Size using the current screen’s physical DPI (#803), Gamut Warning, per-view Pixel Aspect Ratio Correction, and Snap / Snap To ship | #305 |
| P-SHELL-05 | File menu stubs | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/frame_commands.cpp | none | Open As, File > Browse, and Statistics ship; the remaining Automate and Scripts leaves stay with #617, #619, #620, and #630 | #504 |
| P-SHELL-06 | Status bar readouts and options | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/status_readouts.cpp; crates/pictura-app/cpp/frame_build.cpp; crates/pictura-app/cpp/document_float_window.cpp | automated:tst_document_float_chrome::mainStatusReadoutMenuEntries | All twelve CS6 readouts are in the main and detached-window menus; Timing covers command dispatch and Smart Objects reports linked missing/changed counts (not tracked yet) | #497, #1899 |
| P-SHELL-07 | Active layer name in the title bar | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/document_window.cpp; crates/pictura-app/cpp/frame.cpp | none | Multi-selection uses the anchor; title punctuation is approximate | #498 |
| P-SHELL-08 | Window Arrange: Float, Tile, Cascade, Match, New Window | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | #500 |
| P-SHELL-09 | Document tabs and tear-out/floating windows | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | Floating windows are separate taskbar windows with minimize/maximize, an application icon in the header, host opened documents as tabs, and carry a per-window zoom and readout menu defaulting to Document Dimensions (#1771, #1899) | #317 |
| P-SHELL-10 | Open-document list in the Window menu | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/menu_window_arrange.cpp | none | The open-document list at the bottom of the Window menu | #923 |
| P-SHELL-11 | Workspaces | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | Essentials, Painting, Photography, and Typography; user workspaces take shortcuts and Menus-tab state; Rename Workspace… is a non-CS6 addition | #1714 |
| P-SHELL-12 | Keyboard shortcuts editor | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp | none | The Menus tab ships; the Panel Menus shortcut scope remains | UI-12 |
| P-SHELL-13 | Accessibility | Y | Y | Y | Partial | in-scope | crates/pictura-app/cpp/accessibility.cpp | automated:tst_accessibility::canvas | QAccessible document and named controls, contrast, patterns and reduced motion. Live Orca and individual painted control actions still need review | #507 |
| P-SHELL-14 | Edition gating (Standard and Extended) | Y | Y | Y | Complete | in-scope | crates/pictura-core/src | none | — | #650 |
| P-SHELL-15 | Dark and light UI, icons, and cursor artwork | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/icons.cpp; assets/cursors/map.json | automated:tst_icon_assets::cursorBindingsRenderMappedGlyphs | Mapped tool and standard cursor states use the 32×32 SVG library. The app loads both artwork catalogs from loose files and reuses rendered variants across launches | #1736, #1737 |
| P-SHELL-16 | Panel docking and remembered layout | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/panel_host.cpp; crates/pictura-app/cpp/panels/panel_column_drag.cpp | automated:tst_panel_host::menuPlacement | Window and Type restore saved groups and use the active group for unassigned panels (#928). Open icon flyouts accept tab and group drops (#929). | — |
| P-SHELL-17 | Toolbox and options bar | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-SHELL-18 | Quick fill with Alt+Backspace and Ctrl+Backspace | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/frame_build.cpp | manual:tst_quick_fill | Shift preserves transparency; selection and mask targets use Fill | UI-13 |
| P-SHELL-19 | Localization and RTL UI | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp/localization.cpp; crates/pictura-app/cpp/frame_language.cpp; translations/pictura_ar.ts; translations/pictura_he.ts | automated:tst_rtl_interface_layout::bundledRtlCatalogs | Live switching, bundled German, Finnish, Arabic, and Hebrew catalogs, and imported catalog support; Arabic and Hebrew translations are machine-assisted and await native review | #1488 |
| P-SHELL-20 | Screen modes | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-SHELL-21 | Rulers and guides | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-SHELL-22 | Smart guides | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-SHELL-23 | Isolation mode | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | none | — | — |
| P-SHELL-24 | Canvas rotation | Y | Y | Y | Complete | in-scope | crates/pictura-render/src | none | Arbitrary supports direction, ruler prefill, and the General interpolation choice | — |
| P-SHELL-25 | Panel column and rail | Y | Y | Y | Complete | in-scope | crates/pictura-app/cpp | automated:tst_flyout_resize::edgeDrags | Bottom and corner drag resizing for icon flyouts (#953). Window and Help Search reveal History in the flyout (#838, tst_search_bar::historyRailReveal) | — |
| P-SHELL-26 | Home screen with New, Open, and recent files | N/A | N/A | Y | Complete | in-scope | crates/pictura-app/cpp/start_screen.cpp | automated:tst_start_screen::recentListShowsTenExisting | post-CS6:src:4; an owner-designed start screen over the empty document area (New, Open, the ten most recent files, bundled Cantarell Light and Cinzel Black wordmark) rather than CC's Home screen layout (#1804) | — |
| P-SHELL-27 | Arrange document layout presets | N/A | N/A | Y | Complete | in-scope | crates/pictura-app/cpp/document_tile_host.cpp; crates/pictura-app/cpp/menu_window_arrange.cpp | automated:tst_document_arrange_layouts::arrangeLayoutsColumns | post-CS6:src:4; Tile All Vertically/Horizontally, 2-up, 3-up H/V/Stacked, 4-up, 6-up, Match Rotation, and the Arrange section separators; extra documents repeat the block and 3-up Stacked puts the active window in the large pane (#1836) | #1836 |

## Worked examples

| Kind | Row | Source |
|---|---|---|
| complete workflow | P-FMT-01 | src:1 |
| partial implementation | P-FMT-10 | WF-2 |
| unknown assessment | P-LAY-25 | #813 |
| intentional non-goal | P-PAN-25 | non-goal:feasibility:73 |
| CC-only capability | P-LAY-39 | src:4 |
| retired capability | P-LAY-40 | src:3 |

## Largest remaining gaps

- **Cross-cutting depth (SYS-2, #490):** documented bit-depth and colour-mode gates are implemented across filters, adjustments, tools, selections and healing; unconfirmed cells retain prior behavior, and native editing limits remain. Unconfirmed and native precision limits remain recorded in the OpenSpec availability audit.
- **Automation (AUTO-4, #619; AUTO-5, #620):** Broader source, action and interoperability coverage for the Automate commands remains, along with the scripting host; P-AUT-04 through P-AUT-10, P-AUT-12, P-AUT-13 and P-AUT-24.
- **CC-only generative and cloud (non-goal:feasibility:76):** Generative Fill/Expand, Generate Image, Neural Filters, Relight, Libraries, Cloud Documents, and UXP remain outside the local product; P-FLT-34 through P-FLT-37, P-FLT-39, and P-AUT-19 through P-AUT-22.
- **Extended-only (non-goal:feasibility:72):** 3D layers, the 3D panel, 3D file import, and the ten 3D tools are missing; P-LAY-40, P-PAN-26, and the P-TOOL 3D rows.

Canvas Size supports picas and columns and gates extension fill on the Background layer (#566). Column preference editing is tracked in #565.

## Baseline history

These snapshots record past assessments of specific Pictura commits. For
the current checkout, use the generated report above.

| Date | Pictura commit | CS6 Standard | CS6 Extended | CC version | CC |
|---|---|---|---|---|---|
| 2026-12-05 | 8fd27b17 | 230/352 (65.3%) | 231/369 (62.6%) | 28.0 | 236/378 (62.4%) |
| 2026-12-04 | 9ac0e4ca3 | 228/352 (64.8%) | 229/369 (62.1%) | 28.0 | 234/378 (61.9%) |
| 2026-12-03 | b3ca0a796 | 227/352 (64.5%) | 228/369 (61.8%) | 28.0 | 232/378 (61.4%) |
| 2026-12-02 | c65598f57 | 228/352 (64.8%) | 229/369 (62.1%) | 28.0 | 233/378 (61.6%) |
| 2026-12-02 | ccd797f8e | 225/352 (63.9%) | 226/369 (61.2%) | 28.0 | 230/378 (60.8%) |
| 2026-12-02 | b82203931 | 226/352 (64.2%) | 227/369 (61.5%) | 28.0 | 231/378 (61.1%) |
| 2026-12-02 | 180438c1e | 227/352 (64.5%) | 228/369 (61.8%) | 28.0 | 232/378 (61.4%) |
| 2026-12-02 | e7acb5b1d | 226/352 (64.2%) | 227/369 (61.5%) | 28.0 | 231/378 (61.1%) |
| 2026-12-02 | 504822bec | 225/352 (63.9%) | 226/369 (61.2%) | 28.0 | 230/378 (60.8%) |
| 2026-12-02 | 4ad7fd0f2 | 225/352 (63.9%) | 226/369 (61.2%) | 28.0 | 230/378 (60.8%) |
| 2026-12-02 | 966d30b24 | 225/353 (63.7%) | 226/370 (61.1%) | 28.0 | 230/379 (60.7%) |
| 2026-12-02 | 774ae16de | 225/353 (63.7%) | 226/370 (61.1%) | 28.0 | 230/379 (60.7%) |
| 2026-12-02 | 48bbf0d16 | 225/352 (63.9%) | 226/369 (61.2%) | 28.0 | 230/378 (60.8%) |
| 2026-12-02 | b21ef348f | 224/352 (63.6%) | 225/369 (61.0%) | 28.0 | 229/378 (60.6%) |
| 2026-12-01 | c71b576e7 | 225/352 (63.9%) | 226/369 (61.2%) | 28.0 | 230/378 (60.8%) |
| 2026-12-02 | aaec417ce | 226/352 (64.2%) | 227/369 (61.5%) | 28.0 | 231/378 (61.1%) |
| 2026-12-02 | 87f2fd7e5 | 225/352 (63.9%) | 226/369 (61.2%) | 28.0 | 230/378 (60.8%) |
| 2026-12-02 | f15897903 | 224/352 (63.6%) | 225/369 (61.0%) | 28.0 | 229/378 (60.6%) |
| 2026-12-01 | b8a82d877 | 224/352 (63.6%) | 225/369 (61.0%) | 28.0 | 229/378 (60.6%) |
| 2026-12-01 | 604f1bba8 | 223/352 (63.4%) | 224/369 (60.7%) | 28.0 | 228/378 (60.3%) |
| 2026-12-01 | 95a08d6c5 | 222/352 (63.1%) | 223/369 (60.4%) | 28.0 | 227/378 (60.1%) |
| 2026-11-30 | 9b11465b8 | 222/352 (63.1%) | 223/369 (60.4%) | 28.0 | 227/378 (60.1%) |
| 2026-11-29 | 17056c479 | 222/352 (63.1%) | 223/369 (60.4%) | 28.0 | 226/378 (59.8%) |
| 2026-11-29 | e6eeebb31 | 222/352 (63.1%) | 223/369 (60.4%) | 28.0 | 225/377 (59.7%) |
| 2026-11-29 | ff18184a1 | 222/352 (63.1%) | 223/369 (60.4%) | 28.0 | 224/377 (59.4%) |
| 2026-11-29 | d04fc0c61 | 221/352 (62.8%) | 222/369 (60.2%) | 28.0 | 223/377 (59.2%) |
| 2026-11-29 | 85bc8a5d5 | 221/352 (62.8%) | 222/369 (60.2%) | 28.0 | 223/377 (59.2%) |
| 2026-11-28 | be11985f2 | 219/352 (62.2%) | 220/369 (59.6%) | 28.0 | 221/377 (58.6%) |
| 2026-11-28 | ff3aedf84 | 218/352 (61.9%) | 219/369 (59.3%) | 28.0 | 220/377 (58.4%) |
| 2026-11-28 | f4c72683f | 218/351 (62.1%) | 219/368 (59.5%) | 28.0 | 220/376 (58.5%) |
| 2026-11-28 | 4dc8def5f | 218/350 (62.3%) | 219/367 (59.7%) | 28.0 | 220/375 (58.7%) |
| 2026-11-28 | ec3346bcd | 218/350 (62.3%) | 219/367 (59.7%) | 28.0 | 220/375 (58.7%) |
| 2026-11-27 | 73f469e1 | 216/350 (61.7%) | 217/367 (59.1%) | 28.0 | 218/375 (58.1%) |
| 2026-11-27 | a876cd9fd | 215/350 (61.4%) | 216/367 (58.9%) | 28.0 | 217/375 (57.9%) |
| 2026-11-27 | e7ca8f53 | 215/350 (61.4%) | 216/367 (58.9%) | 28.0 | 217/375 (57.9%) |
| 2026-11-27 | 616cce308 | 214/350 (61.1%) | 215/367 (58.6%) | 28.0 | 216/375 (57.6%) |
| 2026-11-27 | 934c214cf | 214/350 (61.1%) | 215/367 (58.6%) | 28.0 | 216/375 (57.6%) |
| 2026-11-27 | 47d505216 | 214/349 (61.3%) | 215/366 (58.7%) | 28.0 | 216/374 (57.8%) |
| 2026-11-27 | 260196c74 | 213/350 (60.9%) | 214/367 (58.3%) | 28.0 | 215/375 (57.3%) |
| 2026-11-27 | 4a1fc6771 | 213/349 (61.0%) | 214/366 (58.5%) | 28.0 | 215/374 (57.5%) |
| 2026-11-26 | cbfd55795 | 212/350 (60.6%) | 213/367 (58.0%) | 28.0 | 214/375 (57.1%) |
| 2026-11-26 | 68a47c69 | 212/349 (60.7%) | 213/366 (58.2%) | 28.0 | 214/374 (57.2%) |
| 2026-11-26 | 141c21da | 210/349 (60.2%) | 211/366 (57.7%) | 28.0 | 212/374 (56.7%) |
| 2026-11-26 | 1fd5bcad6 | 209/349 (59.9%) | 210/366 (57.4%) | 28.0 | 211/374 (56.4%) |
| 2026-11-25 | 5bba3258 | 209/349 (59.9%) | 210/366 (57.4%) | 28.0 | 211/374 (56.4%) |
| 2026-11-21 | 4736b57e | 208/349 (59.6%) | 209/366 (57.1%) | 28.0 | 210/374 (56.1%) |
| 2026-11-21 | 39ea0380 | 202/349 (57.9%) | 203/366 (55.5%) | 28.0 | 204/374 (54.5%) |
| 2026-11-21 | 7ab28fc5 | 192/349 (55.0%) | 193/366 (52.7%) | 28.0 | 194/374 (51.9%) |
| 2026-11-20 | 89c8ba95 | 191/349 (54.7%) | 192/366 (52.5%) | 28.0 | 193/374 (51.6%) |

## Update procedure

- Update the affected capability rows and `ROADMAP.md` together in the same
  pull request when a feature ships or is removed. Guards calculate the report
  from the rows in the checked tree.
- Keep existing row IDs stable and assign a new ID to each new capability.
- Add a history row for a release or explicit assessment. From the assessed
  checkout, run `python3 scripts/check-parity.py --snapshot YYYY-MM-DD "$(git rev-parse HEAD)"`
  with the assessment date and copy its output into the table. Preserve earlier
  snapshots, including assessments of distinct commits on the same day.
- A new Photoshop major adds a frozen CC baseline and an assessment.

## Sources

1. Adobe, Photoshop CS6 Help (13.0, 2012): menu, tool, panel, and feature reference; distilled in docs/02-ui-ux/menus.md, docs/03-tools/, and docs/02-ui-ux/panels/.
2. Adobe, Photoshop CS6 Help, "What's new in CS6" (2012).
3. Adobe, "Photoshop 3D | Common questions on discontinued 3D features" (2024), https://helpx.adobe.com/photoshop/kb/3d-faq.html.
4. Adobe, "What's new in Adobe Photoshop on desktop" (November 2026, version 28.0), https://helpx.adobe.com/photoshop/desktop/whats-new/whats-new-in-adobe-photoshop-on-desktop.html.
5. Adobe, "Adobe Photoshop on desktop release notes" (November 2026, version 28.0; LTS 27.11.1), https://helpx.adobe.com/photoshop/desktop/whats-new/photoshop-on-desktop-release-notes.html.
6. Adobe, "Photoshop supported file formats" (2026), https://helpx.adobe.com/photoshop/using/file-formats.html.
7. Adobe, Photoshop desktop help: tools, panels, filters, adjustments, and preferences (2026).
8. Adobe, "Measurement features in Photoshop" (2024), https://helpx.adobe.com/photoshop/using/measurement.html.
9. Adobe, "DICOM files in Photoshop" (2024), https://helpx.adobe.com/photoshop/using/dicom-files.html.
10. Adobe, "Create panoramic images with Photomerge" (2024), https://helpx.adobe.com/photoshop/using/create-panoramic-images-photomerge.html.
11. Adobe, "Filter effects reference" (2026), https://helpx.adobe.com/photoshop/using/filter-effects-reference.html.
12. Adobe, Photoshop 2026 and MAX 2026 feature announcements (2026), https://blog.adobe.com/.
