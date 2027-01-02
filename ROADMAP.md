# Kooka Pictura Roadmap

Kooka Pictura is a photo and image editor with Photoshop-format (PSD/PSB) files
at its core. This page lists what works today, what is still open, and what is
out of scope by design.

Legend: `[x]` shipped · `[ ]` open. Every open item names the GitHub issue
that tracks it, so this page is an index of the backlog rather than a second
copy of it. Each area below holds both what ships and what does not, so
shipped work and the work still in front of it stay in one place.

The authoritative gap register is
[`docs/dev/doc-code-parity-gaps.md`](docs/dev/doc-code-parity-gaps.md): every
gap between the specification corpus and the code, each with a status, an
evidence path, and a tracking issue (#489–#651, filed under #488). The open
items below group those gaps by area; the register holds the detail.

Deeper technical status for PSD/PSB lives in
[`docs/dev/psd-support-roadmap.md`](docs/dev/psd-support-roadmap.md).

The quantified comparison against Photoshop CS6 and CC 28.0 is in
[`PARITY.md`](PARITY.md).

## At a glance

| Area | Status |
|---|---|
| Files, formats and metadata | Shipped — PSD/PSB round-trip, import, export, print, EXIF/IPTC/XMP |
| Layers | Shipped — groups, masks, clipping, 27 blend modes, styles, fill and adjustment layers, smart objects |
| Tools | 61 of 71 catalogue tools; the ten gaps are the CS6 Extended 3D object and camera tools |
| Selections | Shipped — marquee, lasso, magnetic lasso, wand, quick selection, Refine Edge, Colour Range, saved selections |
| Adjustments | Shipped — the classic families, with live preview and adjustment-layer variants |
| Filters | Shipped — 110 filters across the classic families; the roadmap names the remaining gaps |
| Colour and painting | Shipped — ICC profiles, Assign Profile, Convert to Profile, colour settings, the brush engine |
| Camera raw files | DNG/CR2/NEF/ARW route ships with fitted per-camera matrices (approximate) and opens as a document or a smart object; the other vendor containers remain (#399) |
| Panels | 20 of 22 populated; Gradients and Patterns are placeholders |
| Automation | The control server, Rust command catalogue, Actions engine, command bus, Batch and droplets ship; scripting and plug-ins are open |
| HDR tone mapping | Shipped — all four conversion methods and the Local Adaptation Toning Curve with per-point Corner |
| Preset manager, Blend-If UI | Shipped |

## Files, formats and metadata

- [x] **PSD/PSB round-trip.** Gray, RGB, CMYK, Lab, Indexed and Bitmap at
  8/16/32-bit, with raw, RLE and ZIP compression, preserving blocks the engine
  does not model. `crates/pictura-codec/src/read.rs`,
  `crates/pictura-codec/src/write.rs`.
- [x] **Import.** PSD, PSB, PNG, JPEG, TIFF, WebP, GIF, BMP, PICT, PCX, IFF,
  OpenEXR, SVG, and PDF and EPS through Ghostscript. `crates/pictura-app/cpp/frame_import.cpp`.
- [x] **Multi-file selection in File > Place** and multi-file canvas drops, with
  one Free Transform session per file, a summary for files that could not be
  placed, and each file prepared off the GUI thread with progress and Cancel
  (#755, #1722).
- [x] **Non-destructive canvas fit for oversized Place sources**, keeping the
  native embedded source and its alpha through scale/translation (#755).
- [x] **Export.** PSD, PSB, PNG, JPEG, TIFF, WebP, BMP, GIF, SVG, PICT, PCX, IFF,
  OpenEXR and Photoshop PDF, plus Save for Web with palette reduction, dithering and
  transparency. `crates/pictura-app/cpp/export_as_dialog.cpp`,
  `crates/pictura-app/cpp/save_for_web_dialog.cpp`.
- [x] **Print.** A print dialog over `QPrinter`, with printer-managed colour and
  a "Save as PDF" option. `crates/pictura-app/cpp/print_dialog.cpp`.
- [x] **Metadata.** EXIF, IPTC and XMP reading, GPS and Interoperability
  retention across JPEG, PSD and TIFF saves, fourteen editable IPTC and
  IPTC Extension fields, File Info with Description, IPTC, Origin, IPTC
  Extension, Photoshop and editable raw XMP tabs, and XMP metadata templates.
  `crates/pictura-codec/src/exif.rs`, `crates/pictura-codec/src/xmp/mod.rs`.
- [x] **Save As format options dialogs** for JPEG, PNG, BMP and TIFF, with the
  JPEG quality/format/matte, PNG compression, and TIFF compression/transparency
  options honored and the last-used settings remembered. `crates/pictura-app/cpp/jpeg_options_dialog.cpp`,
  `png_options_dialog.cpp`, `bmp_options_dialog.cpp`, `tiff_options_dialog.cpp`.
- [x] The Save As options the Qt writer cannot honor (BMP format/depth/RLE/flip,
      PNG interlace, TIFF pixel/byte order, pyramid, layer compression) and the
      GIF, EPS, DCS, Raw, TGA, Cineon and PICT dialogs (#625, #1503).
      `crates/pictura-codec/src/save/`, `crates/pictura-app/cpp/gif_options_dialog.cpp`,
      `eps_options_dialog.cpp`, `dcs_options_dialog.cpp`, `raw_options_dialog.cpp`,
      `tga_options_dialog.cpp`, `cineon_options_dialog.cpp`,
      `pict_options_dialog.cpp`.
- [x] JPEG 2000 compression, Spot Colors, and Use Proof Setup in the PDF writer
      (#626)
- [x] Native CMYK and 16-bit PDF and EPS rendering, Images mode on encrypted
      PDFs, and inline images (#627)
- [x] File ▸ Open As lets the user choose the decoder for supported formats (#627)
- [x] GIF-via-Indexed on save (#628).
      `crates/pictura-app/cpp/gif_options_dialog.cpp`;
      `crates/pictura-codec/src/save/mod.rs`.
- [x] Save a Copy (#628)
- [x] The Save for Web slice HTML and CSS emitter, 2-Up and 4-Up, the
      colour-table editor, and the metadata menu (#629)
- [x] **Zoomify and Paths to Illustrator** (#630)
- [x] Data Sets As Files (#622)
- [ ] Render Video (deferred Extended-only, codec backend needed) (#1788)
- [x] The File Info tabs for IPTC Extension, GPS, Origin, Video, Audio,
      Photoshop and DICOM, and the editing they imply (#631)
- [x] Print colour management, proofing, output marks, and persisted defaults
      (#634). Photoshop restoration and resave behaviour, CMYK printer-profile
      selection, and the black-ink simulation mapping still need Adobe evidence;
      the manual Photoshop CS6/CC and physical CUPS checks are not done.
- [x] Measurement scale and presets, measurement TSV and histogram CSV writers,
      and PSD/PSB resource 1074 (#635)
- [x] Background Save, a durable crash journal, and PSD 1086/1087 (#637)
- [x] Vector Smart Object placement and Edit Contents, PDF Paste As, and
      repair of supported external Smart Object links (#638)
- [x] PDF clipboard Paste As Paths or Shape Layer from the artwork's painted
      paths, approximate: Illustrator's AICB clipboard data is not read (#1789)
- [x] The Maximize PSD/PSB Compatibility preference (#639)
- [x] The document-format version policy: `opDocumentVersion`,
      `minReaderVersion` and Version Info 1057 (#640)
- [x] **Preset Manager** for eight preset types, with library loading,
      discovery, current lists in settings backup, and native Save Set. Imports
      supported `.abr`, `.aco`, `.ase`, `.asl`, `.csh`, `.grd`, `.pat`, `.shc`,
      and `.tpl` variants. Exports ACO and ASE swatches and provides a standalone
      `.csf` codec (#489).
- [x] PICT read and write (#1503). Bitmap-only PICT v1/v2 (PackBits, DirectBits
  and QuickTime JPEG read; 16/32-bit PackBits and JPEG write); QuickDraw vector
  records are skipped and a vector-only picture is refused.
- [x] PCX read and Save As (#1505): indexed, grayscale and RGB layouts, with
  retained indexed/gray samples, lossless low-bit output where representable,
  and white compositing for transparency. Ambiguous 8-bit fourth planes are refused.
- [x] IFF read and Save As (#1504): Amiga ILBM 1-8 bitplane indexed, EHB,
  HAM6/HAM8, raw and ByteRun1 rows, and mask/transparent-color alpha;
  deterministic indexed output with exact or adaptive palette, white
  compositing and sRGB conversion. PBM, deep ILBM and lasso masks are refused.
- [ ] SGI read and write (#1506)
- [x] Standalone JPEG 2000 JP2 and J2K (#1508). Supports 8/16-bit Gray/RGB, JP2 alpha and indexed palettes, matching ICC profiles, configurable compression and tiling with a reversible or irreversible transform selectable independently of the lossless rate, and a zoomable pyramid preview in Save As and Save a Copy. Raw J2K flattens alpha and omits palette and profile metadata. Signed, subsampled, nonzero-origin and non-Gray/RGB input stays refused and is pinned by tests (#1727).
- [x] AVIF read and write (#1834, #1510). Still images at 8/10/12 bits with
  alpha, monochrome, grids and ICC/CICP colour through pure Rust rav1d/rav1e;
  Save As writes 8-bit or 10-bit with quality, speed, lossless and chroma
  choices.
- [x] True lossless AVIF save (#1838)
- [x] OpenEXR read and write (#1507). R, G, B or Y channels with optional A, as
  half, float or integer samples, open as a 32-bit RGB or Grayscale document in
  scene-linear light, tagged with the file's primaries. Each part and
  named channel layer opens as its own layer, with the main image visible and the
  others hidden; data channels such as depth are named in the status bar (#2068).
  Saves are flat. 32-bit documents save as half or float in any OpenEXR compression.
  Luminance/chroma images (`Y`, `RY`, `BY`), with chroma at half resolution or
  full, open as RGB (#2067). Deep data and other subsampling are refused.
- [ ] HEIC/HEIF read and write (#1509)
- [x] SVG import (#1511). File > Open and Open As read paths and basic shapes as
  shape layers with solid, linear, and canvas-centred radial fills, strokes as a
  Stroke effect or an outline, and `<g>` as layer groups with opacity, blending,
  and a simple clip path. Text, images, patterns, masks, filters, and other
  gradients become pixel layers. Scripts, animation, embedded HTML, and linked
  files are skipped and reported. SVGZ and SVG Smart Objects are out of scope.
- [ ] Content Credentials (#1512)
- [x] Adobe interoperability for editable Photoshop PDFs (#1513). Preserve
  Photoshop Editing writes Photoshop's `/AdobePhotoshop` layout beside Pictura's
  payload for Gray/RGB/CMYK/Lab at 8/16 bits. Photoshop CC 2015 opens it with
  the layers, names, and visibility, and type layers stay editable (owner's
  manual check, #1781).
- [ ] Photoshop PDF editing data for Bitmap, Indexed, Duotone, 8-bit alpha
  and spot channels, and `photoshop:` XMP layer properties, matched to
  owner-saved Photoshop references; open until the owner's Photoshop check,
  and 16-bit extra channels stay in Pictura's payload. Multichannel has no
  Photoshop PDF in Photoshop either (#1812)
- [x] Save for Web exports selected slices with per-slice settings and linked
      indexed palettes, PSD slice names and links, Web Snap, ACO colour tables,
      and reusable HTML, Slices, Background, and Saving Files settings (#1514).
- [x] Slice geometry styles, slices from guides, and background Save for Web
      previews (#1514).

## Layers

- [x] **Groups and nesting**, with background-layer semantics.
  `crates/pictura-core/src/layer_stack.rs`.
- [x] **The layer compositor**, which resolves groups, masks, and blend modes.
  `crates/pictura-render/src/composite.rs`.
- [x] **Raster and vector masks, and clipping masks.**
  `crates/pictura-render/src/document_ops/layer_ops/`.
- [x] **PSD mask linkage** uses the Photoshop flag polarity, and unlinked
  raster/vector mask controls remain visible at 50% opacity (#1200).
- [x] **Canvas-wide raster mask editing**, with black movement exterior and
  retained off-canvas coverage (#1199).
- [x] **27 blend modes**, plus Pass Through for groups.
  `crates/pictura-core/src/lib.rs`.
- [x] **Layer styles and effects** — the ten `lfx2` effects, with the Layers
  panel's nested `Effects` group and per-effect rows (#960).
  `crates/pictura-render/src/layer_effects/`.
- [x] **Fill and adjustment layers.** `crates/pictura-render/src/fill.rs`.
- [x] **Shape and type layers.** `crates/pictura-render/src/type_layer.rs`.
- [x] **Smart objects and smart filters.**
  `crates/pictura-render/src/smart_filter.rs`.
- [x] **Merge, flatten, and Merge Clipping Mask.**
  `crates/pictura-render/src/document_ops/layer_ops/merge.rs`.
- [x] **Align and distribute**, by content bounds and against the selection.
  `crates/pictura-render/src/document_ops/layer_ops/align.rs`.
- [x] **Locks, colour labels, and layer filtering.**
  `crates/pictura-app/cpp/panels/layers_panel.cpp`.
- [x] Layer comps — create, apply, update and delete (#265)
  `crates/pictura-app/cpp/panels/layer_comps_panel.cpp`; `crates/pictura-codec/src/layer_comps.rs`.
- [x] Advanced blending engine: Blend Clipped Layers as Group, Transparency
      Shapes Layers, Mask Hides Effects, channel Include and Blend Interior
      Effects as Group (#579)
- [x] Layer Style dialog controls for the advanced-blending toggles (#695)
- [x] Layer-style Global Light, Create Layers, and Rasterize Layer Style (#580)
- [x] Drag and `Alt`-drag layer effects between layers and onto the canvas (#692)
- [x] Bevel Contour, the style dialog's gradient editor, and channel include
      (#581)
- [x] Auto-Align Layers (#582)
- [x] Auto-Blend Layers (#583)
- [x] Fill With (Mode)-Neutral Color for new layers (#584).
  `crates/pictura-app/cpp/layer_new_dialog.cpp`
- [x] 32-bit and Lab blend-mode menu gating (#589)
- [x] `Ctrl+J` duplicate-group semantics (#590)
- [x] Smart-object Stack Modes (#591)
- [x] Pattern fill layers using the open document's embedded patterns (#262)
- [x] Pattern preset library import and `Edit > Define Pattern` (#262, #599)
- [x] Adobe pattern library export and broader format coverage (#1790)
- [x] Vector-mask path authoring: Current Path from the selected path, the Paths
  panel vector-mask row, and the outlined mask thumbnail (#261)
- [x] Blend-If editing for RGB, grayscale, CMYK and Lab layers, including pass-through groups (#1791)
- [x] Relink, refresh, edit original linked sources from Smart Object thumbnails, and convert eligible embedded smart objects to linked sources (#113)
- [ ] Embed linked sources, relink to Libraries, and verify the Photoshop specimen matrix (#113)
- [x] The Layers panel thumbnail-size option (#586).
  `crates/pictura-app/cpp/panels/layers_panel.cpp`
- [x] Numeric shortcuts for layer Opacity and Fill (#523)
- [x] Fill inside the blend for the eight special modes, approximate (#1835)
- [x] Label colour swatches in the New Layer Color drop-down (#1835)
- [x] Shape kind filter in the Layers panel (#1735)
- [x] Alt-drag duplicates layers on the canvas and in the Layers panel (#312)
- [x] Shape layer naming `<Tool> N` (#588).
  `crates/pictura-render/src/document_ops/layer_ops/shape_layer.rs`
- [x] **Export Layers To Files — core** (#587)
- [x] Export Layers' shared Save As option controls and Targa (#587, #625)
- [ ] Merge Down's result appearance when the target's blend mode or opacity is
      non-default (#813)

## Tools

The catalogue holds 71 tool slots in 23 toolbox groups; 61 are built. The ten
gaps are the CS6 Extended 3D object and camera tools.
`crates/pictura-app/cpp/tool_catalog.cpp` is the list.

- [x] Move
- [x] Move-tool drags of layers and selected pixels onto another document's
      tab or tiled or floating canvas, placed under the pointer (Shift
      centres) and converted to its colour mode and depth (#1770)
- [x] Rectangular and elliptical marquee
- [x] Lasso, polygonal lasso and magnetic lasso
- [x] Magic wand and quick selection
- [x] Crop, perspective crop, slice and slice select
- [x] Crop Settings menu: Classic mode, shield colour and opacity, Show Cropped
      Area, Auto Center Preview (#104)
- [x] Crop pivot marker: draggable, 9-point snapping, and rotation/aspect-ratio
      around it (#309)
- [x] Eyedropper, colour sampler, ruler, note and count
- [x] The Eyedropper and the Color Picker's eyedropper sample continuously
      while dragging (#1040)
- [x] Spot healing, healing brush, patch, content-aware move and red eye
- [x] Brush, pencil, colour replacement and mixer brush
- [x] Alt + right drag previews Brush and Pencil diameter and editable Brush hardness (#1719)
- [x] Clone stamp and pattern stamp
- [x] History brush and art history brush
- [x] Airbrush on the stamp tools and History Brush; Art History Brush paints
      while the button is held (#799)
- [x] The Brush's Airbrush option and Shift+Alt+P (#1120)
- [x] Eraser, background eraser and magic eraser
- [x] Gradient and paint bucket
- [x] Blur, sharpen and smudge
- [x] Dodge, burn and sponge
- [x] Pen, freeform pen, and the add/delete/convert anchor point tools
- [x] Pen and Freeform Pen shape appearance, linked shape dimensions, edge snapping, and component command handoff (#532)
- [x] Horizontal and vertical type, and type masks
- [x] Path selection and direct selection
- [x] Rectangle, rounded rectangle, ellipse, polygon, line and custom shape
- [x] Hand, rotate view and zoom
- [x] Single Row and Single Column marquee tools (#525)
- [x] Puppet Warp for bounded 8-bit RGB and Grayscale raster layers and user
  masks, with an on-canvas mesh, options bar, and undo (#527)
- [x] Puppet Warp on native-depth, vector-mask and Smart Object targets (#1792)
- [x] Puppet Warp Action replay (#1792)
- [x] Content-Aware Scale (#528): bounded seam-carving approximation with Amount
      and alpha-channel Protect. Skin-tone protection, attached masks, selected
      pixels above 8-bit, and converted-mode layers without retained source
      channels remain unsupported.
- [x] Transform ▸ Scale, Rotate and Again, the exact rotations, and flips (#529).
  `crates/pictura-script/src/command_catalogue/entries.rs`
- [x] The Transform Path and Transform Points submenus (#530); projective and warp maps transform Bézier control points as an approximation.
- [x] Magnetic Pen (#531)
- [x] Live path mirror (#691): the Pen, Freeform Pen and shape tools mirror
      what they draw about a vertical or horizontal axis, dragged by its grips
      on the canvas; a half outline closes on the axis. Added by owner decision
      as a Kooka extension; no Photoshop version mirrors a path while drawing.
      `crates/pictura-core/src/path/mirror.rs`,
      `crates/pictura-app/cpp/path_mirror.cpp`.
- [x] Merge Shape Components normalizes overlapping contours in the active path (#532)
- [x] Shape tool path operations commit empty results on eligible shapes and paths (#532)
- [x] Path Selection canvas picking, selected shape layer outlines, Boolean commands on focused paths or selected shape layers, shape controls, component alignment, and path display options (#532)
- [ ] Editable per-component overlap modes and Adobe-specific constraint behavior (#542)
- [x] Hand and Zoom multi-window options: Scroll All Windows, Zoom All
      Windows, Resize Windows To Fit, and the Zoom Resizes Windows preference
      (#500)
- [x] Zoom options: Scrubby and animated zoom (#533)
- [x] Hand navigation: Bird's Eye View and Flick Panning (#534)
- [x] Ruler protractor, Straighten and ruler-origin drag (#535)
- [x] Eyedropper background sampling, temporary sampling without a paint outline,
      and Shift-click sampler placement (#536)
- [x] Ruler-origin snapping to guides, grid and slices (#305)
- [x] Clone Source overlay controls (#537) and default clipped sample previews (#538)
- [x] Live sampled Healing Brush feedback and local donor reads (#538)
- [ ] Healing Brush retained native-channel layer editing, CMYK/Lab/multichannel
      composite sampling, patterns, non-Normal modes and cross-document sampling;
      grayscale cross-document
      mapping, bounded sampling beyond 4,194,304 source pixels, and exhaustive
      mode inventory (#538)
- [ ] Merged and composite History Brush sources, and Edit ▸ Fill ▸ History
      (#539)
- [x] Mixer Brush Sample All Layers (#911)
- [x] Mixer Brush Load Solid Colors Only and keyboard shortcuts (#540)
- [x] Mixer Brush Brush Settings toggle, separate reservoir colour picker and
      load menu, Airbrush build-up, and pressure-size override (#540)
- [x] Bristle brush preview, tilt projection, and preset keys (#1520)
- [x] Type on path and area type (#683)
- [x] Warp text (#684)
- [x] Gamma blend and missing-font handling (#685)
- [x] Missing Glyph Protection (#887)
- [x] Variable-font named instances render at their axis coordinates (#1442)
- [ ] Variable-font axis controls (#1518)
- [x] Dynamic text on shapes and paths: Circle, Arch, Bow and On Path (#1519)
- [x] Dynamic Text block auto-fit (#1683)
- [x] Edit a type layer's path with Direct and Path Selection (#1684)
- [ ] Path operations, align and arrange, constrained path dragging, the Target
      Path toggle, and segment and marquee multi-select (#542)
- [ ] Slice style and modifiers, Divide, Combine, Duplicate, the Slice Options
      dialog, and slices from guides (#543)
- [x] Crop resampling by W×H×resolution, non-destructive crop and Reveal All,
      and the crop shield settings (#544)
- [x] Define Custom Shape, proportional geometry, a grouped shape picker, native
      shape sets, and best-effort `.CSH` import (#545)
- [ ] Bundled CS6 shape categories and original sizes for shapes without
      verified dimensions (#545)
- [ ] Shape gradient and pattern fill and stroke, dashed stroke, path
      operations, fill-pixels options, snap-to-pixels, and proportional
      geometry (#546)
- [x] The full Color Replacement mode list, and disabling it on Bitmap, Indexed
      and Multichannel (#547)
- [x] Grayscale Sponge, the airbrush toggle, quick keys, and 32-bpc
      availability (#548)
- [x] 16-bit Dodge, Burn and Sponge operation (#1421)
- [x] Magic-eraser background conversion, approximate background-eraser edge extraction, and tablet controls (#549)
- [ ] Gradient and Paint Bucket availability gates, Gradient Editor
      reachability, and the Gradient Fill dialog (#550)
- [ ] 16-bit and 32-bit operation for Smudge, Blur and Sharpen (#551)
- [ ] The cross-document colour-mode rule, and Pattern Stamp Impressionist
      (#552)
- [x] Quick Mask (#172)

## Selections

- [x] **Marquee, elliptical, lasso, polygonal, magnetic lasso, magic wand, quick
      selection, and the path selection tools.** `crates/pictura-select/src/`.
- [x] **The Modify set** — Border, Smooth, Expand, Contract, Feather — plus
      Grow and Similar. `crates/pictura-select/src/lib.rs`.
- [x] **Refine Edge**, with its view modes, output targets, and
      decontamination. `crates/pictura-select/src/refine.rs`.
- [x] **Color Range.** `crates/pictura-select/src/color_range.rs`.
- [x] **Save and load selections to channels**, and selection-masked edits.
      `crates/pictura-app/src/cxxqt_object/impl_selection.rs`.
- [x] Select ▸ Transform Selection (#526)
- [x] Apply Image (#609)
- [x] Calculations (#610)
- [x] Channel Options — Masked and Selected Areas polarity (#611)
- [x] The interactive Refine Radius and Erase brushes (#612)
- [x] Color Range Skin Tones, Localized Clusters, Out Of Gamut, previews, and
      save and load (#613)
- [x] Anti-aliased selection rasterisation for the Elliptical Marquee, the
      lasso tools, and the Magic Wand boundary ramp, and the 56-channel
      document cap (#614); control-server selection ops stay binary.
- [x] Combine operations, the layer-mask target, modifier-click combine on
      saved selections, and channel names (#615)
- [x] Native 16/32-bit selection and alpha channels for Save and Load Selection (#1331)
- [x] Duplicate Channel, channel drags between documents, selection-outline
      drags between documents, and the alpha-channel eye view (#1332)
- [x] Quick Mask (#172)

## Adjustments and image operations

- [x] **The adjustment families** from Levels to Match Color, with live preview
      and adjustment-layer variants. Each one that still lacks a control names
      it below. `crates/pictura-adjust/src/`.
- [x] **Image size, canvas size, rotate and flip.**
      `crates/pictura-render/src/document_ops/`.
- [x] **Image modes and bit depth** — Gray, RGB, CMYK, Lab, Indexed and Bitmap
      at 8/16/32-bit. `crates/pictura-render/src/document_ops/mode/`.
- [x] **Crop**, with an interactive region and a non-destructive default.
      `crates/pictura-render/src/document_ops/crop.rs`.
- [x] **Transforms** — Free Transform, skew, distort, perspective, and warp.
      `crates/pictura-render/src/document_ops/layer_ops/transform.rs`.
- [x] Duotone conversion and its Options dialog (#553). Author one to four
      inks, curves and display overprints from 8-bit Grayscale. Save .ADO
      settings and mode-8 PSD/PSB, or convert to Multichannel spot plates.
- [x] Multichannel conversion (#554)
- [x] The Color Table, and Indexed transparency and Forced palette (#555)
- [x] Bitmap Halftone Screen and Custom Pattern (#556)
- [x] The HDR Conversion tone methods (#557)
- [x] Merge To HDR Pro: exposure brackets, translation alignment, ghost base,
      full-screen preview, source inclusion, editable tone curves, presets,
      and 32-bit floating-point output (#558)
- [ ] Merge native-depth exposure sources and persist the HDR preview white
      point across PSD/PSB/TIFF reopen (#1793)
- [x] The Local Adaptation Toning Curve and Corner option (#1794; follow-up to #557)
- [x] The Auto Color Correction Options dialog (#559)
- [x] Levels eyedroppers and the Alt-drag clipping preview for RGB and Grayscale (#560)
- [x] The Curves secondary UI: on-image, pencil and smooth, sliders and
      eyedroppers, display options, and the CMYK and Lab graphs (#561)
- [x] The Shadows/Highlights local-surround operator and its eight controls
      (#562)
- [x] The Variations thumbnail-grid dialog and its approximated 8-bit
      adjustment (#1859)
- [x] The Threshold histogram under the slider (#563)
- [x] Vibrance Auto and presets (#564)
- [x] Smoother, Sharper and Automatic image-size kernels, Scale Styles, Auto
      resolution, picas and columns, and float resample (#565)
- [x] Picas and columns in Canvas Size, and extension-fill availability gating
      (#566)
- [x] The arbitrary rotation dialog, the interpolation preference, and the
      ruler-straighten prefill (#567)
- [x] Convert to Profile options, mismatch and missing-profile warnings, and
      the embed toggle (#568)
- [x] CMYK conversions use the document or working ICC profile (#809)
- [x] Color Settings: working CMYK space, RGB/CMYK policies, conversion options,
      and profile warnings (#569)
- [x] Color Settings `.csf` save/load, Gray/Spot working spaces, and installed
      profile discovery (#569)
- [x] Apply the Gray policy and Gray/Spot working profiles on open and convert
      (#1868)
- [x] 32-bit Preview Options, the HDR colour picker, and the 32-bit Info
      readout (#570)
- [x] The Channel Mixer Monochrome UI, and the CMYK and Gray output channels
      (#571)
- [x] Color Balance numeric readouts, and Lab and CMYK mapping (#572)
- [x] Hue/Saturation Colorize, range-band editing, eyedroppers, and the
      on-image tool (#573)
- [ ] Gradient Map dither, and the CS6 print-toning presets (#574)
- [x] Modeless Match Color with target details, source thumbnails, same-document layer matching, an on-canvas eyedropper and interactive Info readouts (#575)
- [x] Adjustment presets for Levels, Curves, Photo Filter, Selective Color and
      Vibrance (#576)
- [x] The Selective Color composite-channel-only gate and preset whitelist (#577)
- [x] Brightness/Contrast Auto, and the shared adjustment Auto buttons (#578)
- [x] Brightness/Contrast curves measured against Photoshop, Use Legacy, and
      the `CgEd` layer block (#1871)

## Filters

- [x] **110 filters** across the Artistic, Blur, Blur Gallery, Brush Strokes,
      Distort, Noise, Pixelate, Render, Sharpen, Sketch, Stylize, Texture and
      Other families. `crates/pictura-filters/src/`,
      `crates/pictura-filters/src/catalogue/`.
- [x] **Liquify, Oil Paint, the Blur Gallery, and the Filter Gallery.**
      `crates/pictura-app/cpp/filter_gallery_dialog.cpp`,
      `crates/pictura-app/cpp/blur_gallery_dialog.cpp`.
- [x] Maximum/Minimum Preserve (Squareness/Roundness), a 500 px radius, and the
      above-100 warning (#364)
- [x] Reduce Noise, including the Advanced per-channel view (#593).
  `crates/pictura-app/cpp/reduce_noise_dialog.cpp`,
  `crates/pictura-filters/src/noise/reduce.rs`
- [x] The Radial Blur Blur Center, honored by the kernel (#594)
- [ ] The Smart Sharpen Basic and Advanced split, and the 32-bpc disable (#595)
- [x] The eight Stylize filters missing from the Filter Gallery category (#596)
- [x] Colored Pencil background-swatch paper wiring (#597)
- [x] Adaptive Wide Angle (#346): Fisheye, Perspective and Full Spherical,
      line and polygon constraints, EXIF focal-length prefill
- [x] Adaptive Wide Angle Auto from a lens profile, Smart Filter and re-edit,
      rotation handles, Save/Load Constraints, Detail constraints (#891)
- [ ] Adaptive Wide Angle Panorama correction, after Photomerge (#1698)
- [x] Lens Correction (#347): Remove Distortion, three fringe sliders,
      Vignette, Vertical/Horizontal Perspective, Angle and Scale; Edge fill
      and Auto Scale; Straighten, Remove Distortion and Move Grid tools;
      EXIF profile search over an in-tree profile format; camera (3,860
      bodies) and lens (lensfun's list) catalogues for the Search Criteria,
      lenses filtered by the photo's focal length
- [x] Lens Correction profiles for real lenses (#932): the system's lensfun
      database read at runtime (none bundled) and user profiles; sub-profiles
      by focal length, f-stop, and focus distance with the right-click menu;
      Prefer RAW Profiles; settings carry the resolved coefficients; Search
      Online and Save Online Profile Locally stay disabled
- [ ] Lens Correction Save/Load Settings, Set Lens Default, and Alt-drag fringe isolation (#933)
- [x] Lens Correction as a Smart Filter (#934): an embedded Smart Object
      attaches a Lens Correction smart filter instead of filtering the proxy
      destructively, re-opens the dialog prefilled, and renders through the
      composite; the Layers panel gives the Smart Filters group and each filter
      their CS6 context menus (Edit Smart Filter…, Delete Filter Mask), and
      smart filter masks are read and rendered (#956); the descriptor is
      Pictura-only
- [x] Filters on a Smart Object become Smart Filters (#984): every Filter-menu
      filter, Last Filter and a Filter Gallery stack (one "Filter Gallery"
      entry) append a Pictura-only Smart Filter; a selection becomes the
      filter mask, authored as `FEid`/`FMsk` on save; Liquify, Vanishing Point,
      Lens Blur, Displace, Adaptive Wide Angle and Image > Adjustments were
      greyed out on a Smart Object
- [x] Shadow/Highlight as a Smart Filter (#996): Image > Adjustments >
      Shadows/Highlights stays enabled on a Smart Object; its dialog previews on
      the chain, OK appends a Pictura-only "Shadows/Highlights" Smart Filter, and
      a double-click re-edits it
- [x] Variations as a Smart Filter (#1860): Image > Adjustments > Variations
      stays enabled on an 8-bpc Smart Object; its dialog previews on the chain,
      OK appends a Pictura-only "Variations" Smart Filter, and a double-click
      re-edits it
- [x] Re-edit generic and Filter Gallery Smart Filters (#997): double-click
      reopens the dialog prefilled, after CS6's stacked-filters notice
- [x] Per-Smart-Filter blend mode and opacity (#998): each filter's
      `blendOptions` carry its blend mode and opacity, rendered with Fade
      semantics; Edit Smart Filter Blending Options… previews and commits it
- [ ] Photoshop validation of authored filter masks (#999)
- [x] White filter mask without a selection and Add Filter Mask (#1000): the Smart Filter mask is also editable via its mask target (Brush/Eraser/Fill/filters, retained bounds, solo, independent Shift-click bypass, undo/redo, save/reopen)
- [ ] Lens Blur and Displace as Smart Filters (#1001)
- [ ] Smart Filter chain rendered off the UI thread (#1002)
- [ ] Filter Gallery canvas and Shear below-input previews over an existing Smart
      Filter chain (#1003): bounded supported-chain previews can prepare a cold
      embedded PSD/PSB with a stored merge. Outside candidate limits, Gallery can
      approximate the visible stack on a ready whole-image mip of a sole opaque
      eligible Smart Object. Other cases can show a labelled current-image crop,
      and catalog thumbnails render independently.
- [x] Fade disabled on a Smart Object (#1004): Smart Filters create no Fade record
- [x] Vanishing Point planes (#349): Create and Edit Plane, validity colours,
      Grid Size, related planes torn off at 90° with Angle, Render Grids
- [x] Vanishing Point Marquee, Stamp, Brush, Transform, Eyedropper and Paste
      (#349): floating selections in perspective with Feather, Opacity and
      Heal, cloning and painting that foreshorten with the planes
- [x] Vanishing Point workspace (#945) with grouped tools, editable zoom and fit presets
- [x] Vanishing Point planes saved in PSD, PSB, TIFF and JPEG (#918), in a
      project-owned image resource; reopening restores them
- [x] NTSC Colors (#345)
- [x] De-Interlace (#344)
- [x] Embed and Read Watermark (#350, #351): an in-tree approximate
      spread-spectrum carrier (not Digimarc-compatible), with the copyright
      title indicator on detection
- [x] Edit ▸ Fade, the post-filter opacity and blend mode (#491)
- [x] Quick Compare (#1515): split and Single views against the opened state
- [x] Clarity and Dehaze adjustment layer with editable Properties, CPU midtone and haze approximations, and project-owned PSD/PSB storage. Photoshop layer interchange is unverified (#1516)
- [x] A Light adjustment layer (#1517): the Camera Raw Light group as an
      editable layer and Image > Adjustments dialog at every depth on the CPU,
      sharing Pictura Raw's approximated tone kernel, saved under a
      project-owned key; 8-bit Light layers composite on the GPU (#1724)

## Colour and painting

- [x] **Colour management** — ICC profiles, Assign Profile, Convert to Profile,
      and a colour settings policy. `crates/pictura-color/src/lib.rs`.
- [x] **The brush engine**, with the stroke rasteriser, tips, spacing, and
      paint modes. `crates/pictura-paint/src/`.
- [x] **The colour picker, the Color panel, and swatches.**
      `crates/pictura-app/cpp/panels/color_panel.cpp`,
      `crates/pictura-app/cpp/panels/swatches_panel.cpp` — editable hex/RGB
      fields and click/double-click swatch selection (#1943).
- [x] **Gradients and patterns.** `crates/pictura-paint/src/gradient.rs`,
      `crates/pictura-paint/src/pattern.rs`.
- [x] The Gradient Editor reachable from the Gradient tool, plus opacity stops
      and a midpoint (#598)
- [x] Define Pattern and Photoshop-capture-fitted Scripted Patterns (#599, #1806)
- [x] Complete `.pat` library interchange (#1790)
- [x] Color-picker gamut and web alerts, and the picker preference (#600)
- [x] Color Libraries (PANTONE) (#600)
- [x] The persistent HUD colour picker supports repeated left picks, an in-HUD
      Hue Strip/Hue Wheel switch, axis locking, and image sampling (#601).
- [x] The HDR colour picker at 32 bpc (#602)
- [x] The out-of-gamut triangle and CMYK to working space (#604)
- [ ] The 16/32-bit picker fields (#604)
- [x] Grouped Swatches libraries and ACO/ASE interchange (#605) — the panel
      supports nested groups, search, recent colors, drag ordering, display
      modes, and selected exports through the shared preset store.
- [x] Repeatable Layer Styles (saved as Photoshop CC `lmfx`), named style presets, and Bevel Texture (#693, #581)
- [x] Layer Style dialog control bar: the fx menu list commands, the icon bar, and Make Default / Reset to Default (#694)
- [ ] Pattern Overlay Snap To Origin (#606)
- [x] Bristle brushes (#607)
- [x] Sampled and bristle tips from `.abr` versions 6, 7, 9 and 10, with searchable picker sections (#1520)
- [ ] The Brush Presets panel, `.abr` export, and the remaining `.abr` content (#608)
- [x] Brush dynamics: the Control model, Shape Dynamics, Scattering,
      Texture, Dual Brush, Color Dynamics, Transfer, Brush Pose, per-set
      padlocks, Noise, Wet Edges, Smoothing, and Protect Texture (#492, #1734)
- [x] Sampled secondary tips and Flip for the Dual Brush (#1752)
- [x] Sampled, erodible and airbrush tips, and Define Brush Preset (#493)

## Camera raw

- [x] **Pictura Raw**, reached through `Filter > Pictura Raw…`, with ten
      tabs including Presets and Transform. Raw file review adds Snapshots.
      Crop, Straighten, Rotate and Flip are available when editing Raw sources.
      Zoom, Hand, White Balance, nine movable RGB or Lab samples and Targeted
      Adjustment share the preview. Editable pins retain brush strokes and
      erasures, graduated and radial masks, color and luminance ranges,
      spot sources and eye corrections. Local effects are approximations.
      Depth ranges use aligned Google GDepth maps in JPEG files opened
      in Raw. Tool settings persist across edits (#1484, #473).
      The dialog supports editable Lens hue
      ranges, per-panel defaults, reset to opening settings, Fit and reusable
      Pictura Raw preset files (#473). Basic estimates Auto tone and white
      balance from the opening image and offers Texture, Dehaze and local
      RGB looks. The panels support reversible comparisons, a live parametric
      curve, separate color and grayscale mixes, Alt toning previews,
      fractional sharpening, noise refinements, grain and vignette controls.
      Native Raw supports local lens profiles and chromatic correction.
      Pictura JSON profiles store their coefficients with edits. Upright
      uses image edges or drawn guides. Profile, geometry and process-version
      rendering are approximations. The histogram has clipping controls.
      Raw and filter preview rendering, picker references and histogram
      scans run in the background. Physical viewport tiles preserve detail
      during editing and reuse overlapping cells on pan. A thumbnail fills
      uncovered areas. New requests supersede obsolete renders (#473).
      Embedded Raw Smart Objects, local corrections, nonlocal transforms
      and straightening still use a complete level (#2101).
      The preview supports middle-button pan, keyboard zoom, a zoom preset
      menu and Scrubby Zoom. Stacked and side-by-side Before/After views
      share zoom and pan. Holding the comparison button also offers horizontal
      and vertical split views. Tone Curve has
      draggable region boundaries and editable point coordinates. The filter
      applies to an already-decoded image
      — it does not read a camera raw file. The dialog's header names the
      document filename and active layer and opens at about 90% of the main
      window height, centred and clamped to the screen.
      `crates/pictura-app/cpp/pictura_raw_dialog.cpp`,
      `crates/pictura-app/cpp/acr/`,
      `crates/pictura-adjust/src/pictura_raw/`,
      `crates/pictura-core/src/raw_tools.rs`.
- [x] **DNG sensor reader** — `pictura_codec::read_dng` reads a DNG's CFA plane
      (TIFF or BigTIFF, uncompressed or lossless JPEG) normalized by its levels
      and active area, with its colour tags (#396).
      `crates/pictura-codec/src/dng/`.
- [x] **Raw demosaic** — `pictura_codec::demosaic` turns the CFA plane into
      16-bit linear camera RGB, bilinear for any RGB pattern or AHD for Bayer
      (approximate parity) (#397).
      `crates/pictura-codec/src/dng/demosaic/`.
- [x] **Camera colour** — `pictura_codec::as_shot_transform` builds the
      camera-to-linear-ProPhoto transform from the DNG's own colour matrices
      (no Adobe profiles) and reports the as-shot white balance in kelvin and
      tint; `to_pro_photo` applies it (approximate parity) (#398).
      `crates/pictura-codec/src/dng/camera_color.rs`.
- [x] **Canon CR2** — `pictura_codec::read_raw` names a raw container by its
      signature and reads a DNG or a CR2 (sliced lossless JPEG, active area
      from the maker note, black from the masked border) into the same CFA
      plane (#399).
      `crates/pictura-codec/src/dng/vendor.rs`, `crates/pictura-codec/src/dng/cr2.rs`.
- [x] **Nikon NEF** — `read_raw` reads a NEF: the CFA SubIFD, uncompressed
      (MSB-packed, LSB-packed or 16-bit containers) or Nikon Huffman-coded
      (lossless and lossy, with the maker note's linearization curve), black
      from the maker note, as-shot white balance from `WB_RBLevels`; 11 Nikon
      bodies take fitted matrices, and the D100, D7100 and Coolpix P7100 a
      same-sensor sibling's (approximate parity) (#1469).
      `crates/pictura-codec/src/dng/nef.rs`, `crates/pictura-codec/src/dng/nef_decode.rs`.
- [x] **Sony ARW** — `read_raw` names a TIFF with make `SONY` as ARW and reads
      uncompressed, ARW2 block-compressed (through the tone curve) and
      lossless-JPEG-tiled sensor planes, with the levels and as-shot white
      balance from the raw IFD or the deciphered SR2 block; ARW 1.0 and the
      YCbCr small/medium raws are refused (#1470).
      `crates/pictura-codec/src/dng/arw.rs`, `crates/pictura-codec/src/dng/arw_decode.rs`.
- [x] **Olympus ORF, uncompressed** — `read_raw` names the `IIRO`, `IIRS` and
      `MMOR` headers as ORF and reads 16-bit and packed 12-bit sensor planes,
      with levels, crop and white balance from the maker note and colour from
      the camera's embedded matrix (approximate parity) (#1471).
      Olympus-compressed ORFs are below (#1535).
      `crates/pictura-codec/src/dng/orf.rs`, `crates/pictura-codec/src/dng/orf_meta.rs`.
- [x] **Panasonic RW2, plain packings, decode only** — `read_raw` names the `IIU\0` header
      as RW2 and reads 16-bit words and the two 16-byte packings (RawFormat 2
      and 7), cropped to the sensor borders, with levels and as-shot white
      balance from the Panasonic tags; other codings are refused by name, and
      File ▸ Open refuses these bodies until they have colour (#1472).
      `crates/pictura-codec/src/dng/rw2.rs`.
- [x] **Panasonic RW2, compressed codings, decode only** — RawFormat 3 and 4
      (predicted packets, zero photosites filled), 5, 6 and 8 (Huffman-coded
      strips) are ported openly from darktable's rawspeed with attribution,
      bit-exact against LibRaw on samples of each (#1541).
      `crates/pictura-codec/src/dng/rw2_decode.rs`.
- [x] **Per-camera colour matrices** — vendor raw files without a
      `ColorMatrix` take A and D65 matrices fitted from openly licensed camera
      spectral sensitivities (14 Canon CR2 and 11 Nikon NEF bodies, and 11
      Sony ARW bodies with 3 same-sensor aliases, #1470; other cameras are
      refused),
      and a CR2 reports its as-shot white balance from the maker note
      (approximate parity) (#1465). `scripts/gen-camera-matrices.py`,
      `crates/pictura-codec/src/dng/camera_matrices.rs`.
- [x] **Open camera raw files** — File ▸ Open recognises a DNG, CR2, NEF, ARW, ORF, RW2 or RAF by its
      signature, decodes it, shows Pictura Raw first (absolute white balance,
      sidecar or embedded `crs:` settings), and defaults to a 16-bit RGB document
      (approximate parity) (#400).
      `crates/pictura-codec/src/dng/develop.rs`,
      `crates/pictura-app/src/cxxqt_object/open_jobs/raw_open.rs`.
- [x] **Open a raw file as a smart object** — Shift toggles the Open Object preference.
      Open Object embeds the raw file in an 8-bit document with its settings as a Camera
      Raw smart filter; double-clicking the layer reopens the dialog on them
      (approximate parity) (#1466).
      `crates/pictura-render/src/raw_object.rs`,
      `crates/pictura-app/src/cxxqt_object/open_jobs/raw_open/smart_object.rs`.
- [x] **CR2 phase on the 18 MP sensor** — a 5344 × 3516 plane (EOS 550D,
      600D, 60D, 1200D) and the EOS 7D's 5360 × 3516 plane (#1865) read GBRG
      at their corner, checked against embedded
      previews; the EOS 600D (Rebel T3i, Kiss X5) takes its spectral matrices
      (#1476). `crates/pictura-codec/src/dng/cr2.rs`.
- [x] **Colour for the 18 MP Canon CR2 bodies** — the EOS 550D (Rebel T2i,
      Kiss X4), 60D, 1200D (Rebel T5, Kiss X70) and 7D take the 600D's
      spectral matrices as same-sensor proxies (approximate: up to 5.3 ΔE
      median against their camera JPEGs, better than single-scene fits), and
      the 7D's 5360 × 3516 plane takes the 18 MP sensor's CFA phase (#1865).
      `scripts/gen-camera-matrices.py`,
      `crates/pictura-codec/src/dng/camera_matrices.rs`.
- [ ] Colour for the Canon EOS 1100D (Rebel T3, Kiss X50) (#1874)
- [x] **Canon sRAW / mRAW CR2 decode** — small raws (subsampled YCbCr
      lossless JPEG) read as camera RGB without a demosaic, ported from
      LibRaw and checked sample-exact against it on 33 files from 16 bodies;
      they open in Pictura Raw with their body's colour (bodies without
      colour stay refused) and Save Image writes them as linear DNGs (#1875).
      `crates/pictura-codec/src/dng/cr2_sraw.rs`.
- [x] **Sony ILCE-6300 colour** — approximate camera JPEG fit, checked against an
      independent CC0 RAW capture (#1525).
- [ ] Colour for the remaining 89 Sony bodies (#1795)
- [x] **Fujifilm RAF and X-Trans demosaic** — `read_raw` names the
      `FUJIFILMCCD-RAW ` header as RAF and reads uncompressed 16-bit, 12-bit
      and 14-bit packed sensor planes of X-Trans and Bayer bodies, with CFA,
      levels, crop and white balance from the RAF directories; `Ahd` takes a
      new edge-directed X-Trans demosaic of Pictura's own design (approximate
      parity); 10 bodies open with camera-JPEG-fitted colour; the Open dialog
      lists RAF (#1473). `crates/pictura-codec/src/dng/raf.rs`,
      `crates/pictura-codec/src/dng/demosaic/xtrans.rs`.
- [x] **Fujifilm-compressed RAF sensor data** — lossless and lossy
      compressed RAFs of X-Trans and Bayer bodies at 12, 14 and 16 bits
      decode sample for sample as LibRaw does, ported from LibRaw (#1620).
      `crates/pictura-codec/src/dng/raf_compressed.rs`.
- [x] **Fujifilm SuperCCD and EXR RAF sensors** — word sensor sections,
      second directories (primary frame), the EXR layout and SuperCCD's 45°
      lattice, repacked and turned upright as LibRaw does (ported from
      LibRaw); 14 more bodies open with camera-JPEG-fitted colour; Save Image
      writes SuperCCD as linear (#1621). `crates/pictura-codec/src/dng/raf_superccd.rs`,
      `crates/pictura-codec/src/dng/demosaic/superccd.rs`.
- [x] **SuperCCD SR highlight range** — the S3 Pro, S5 Pro and F700 merge
      their low-sensitivity R frame into extended highlight range, the S/R
      ratio fitted per image and colour, the headroom carried by
      `BaselineExposure` (approximate: the reference merges are closed); the
      raw Exposure now applies in linear light before the develop's clip, so
      negative Exposure recovers highlights in every raw (#1648).
      `crates/pictura-codec/src/dng/raf_sr.rs`.
- [x] **Colour for the remaining Fujifilm RAF bodies** — camera-JPEG fits
      for 45 bodies from Provia / Standard JPEGs at normal saturation (film
      simulations are rejected, existing rows included), 3 regional names,
      and 17 bodies by same-sensor proxy (#1622).
      `crates/pictura-codec/src/dng/fujifilm_camera_jpeg_matrices.rs`.
- [x] **Colour for the Fujifilm RAF bodies still without a Provia fit** —
      the HS10 reads (packed data past its last row; BGGR as LibRaw reads
      its 3664-wide plane), and the HS10, X20, S2 Pro and X-T2 fit from
      Provia samples found beyond raw.pixls.us; 9 more bodies take a
      same-sensor proxy (the X-Trans III bodies from the X-T2) (#1739).
      `crates/pictura-codec/src/dng/raf.rs`,
      `crates/pictura-codec/src/dng/fujifilm_camera_jpeg_matrices.rs`.
- [x] **Colour for the FinePix S5000 and DBP for GX680** — the reader
      untiles the DBP's plane and takes LibRaw's area for it, reads word
      sections as RGGB (the S5500) and applies LibRaw's white-balance
      correction (S2 Pro, F700, S5000, S7000, DBP); the DBP and S5000 then
      fit, and the S5500, F700, S7000, S2 Pro and S6500fd refit closer
      (the S6000fd and S6500fd now take LibRaw's area). The FinePix
      S100FS stays without colour: no Provia sample at normal saturation
      was found (#1742).
      `crates/pictura-codec/src/dng/raf.rs`,
      `crates/pictura-codec/src/dng/raf_superccd.rs`.
- [x] **Deflate, PackBits and lossy-JPEG DNGs and floating-point samples** —
      both DNG readers take deflate (with the TIFF and DNG predictors) and
      PackBits, the linear reader lossy JPEG, and 16-, 24- and 32-bit float
      samples clip at white; three- and four-colour CFAs (CMYG and others)
      are reduced to three camera channels (approximate); the writer adds
      deflate, PackBits, float and lossy-JPEG encodings, and Save Options
      gains Use Lossy Compression (Preserve Pixel Count) (#1796).
      `crates/pictura-codec/src/dng/codecs.rs`,
      `crates/pictura-codec/src/dng/cfa_colors.rs`,
      `crates/pictura-codec/src/dng/write/encode.rs`.
- [x] **Every DNG 1.4 opcode** — both DNG readers apply `OpcodeList1` to the
      stored values, `OpcodeList2` to the normalized plane and `OpcodeList3`
      after the demosaic: gain maps, per-row and per-column deltas and
      scales, bad pixels (constant and listed), bounds trims, radial
      vignette, and rectilinear and fisheye warps, always on as in CS6
      (warp and bad-pixel interpolation approximate). Unknown non-optional
      opcodes open with a warning in the Pictura Raw dialog, and a mosaic
      Save Image keeps the source's `OpcodeList3` (#1814).
      `crates/pictura-codec/src/dng/opcodes/`.
- [x] **Olympus-compressed ORF sensor data** — the coding of most bodies
      since 2007, 12-bit and the 14-bit high-resolution shots, decodes sample
      for sample as LibRaw does, ported from LibRaw (#1535).
      `crates/pictura-codec/src/dng/orf_decode.rs`.
- [x] **Panasonic RW2 colour** — 10 Panasonic bodies open with colour: the
      DC-GX9 from spectral data, nine others from matrices fitted against each
      body's own camera JPEG (approximate, the maker's rendering); the Open
      dialog lists RW2, RWL and RAW; RawFormat 2 whites at 3967 (#1542).
      `scripts/fit-camera-jpeg-matrices.py`,
      `crates/pictura-codec/src/dng/camera_matrices.rs`.
- [ ] Colour for the remaining Panasonic RW2 bodies (#1558)
- [x] **Canon CR3** — CR3 files (every Canon body since 2018) open: lossless
      and C-RAW CRX frames, versions 1 and 2, the main image of the largest
      raw track (bursts and Dual Pixel images keep their first frame), ported
      openly from LibRaw 0.22.1 and bit-exact with it on 52 sample files; the
      EOS R, RP, R5, R5 Mark II, R6, R6 Mark II, R10 and 250D (and the R50,
      R8, Rebel SL3, Kiss X10) open with colour; the Open dialog lists CR3
      (#1474). `crates/pictura-codec/src/dng/cr3.rs`, `crx*.rs`.
- [x] **Canon CR3 colour** — 15 more CR3 bodies open with colour: the 850D,
      90D, M200, M50, M50 Mark II, R100, R50 V, R6 Mark III, R7, 1D X Mark
      III, PowerShot G5 X Mark II and SX70 HS from matrices fitted against
      each body's own camera JPEG (approximate, Canon's rendering), the M6
      Mark II and PowerShot G7 X Mark III by same-sensor proxy, and Canon's
      regional names (Kiss M, Kiss M2, Rebel T8i, Kiss X10i) (#1574).
      `scripts/fit-camera-jpeg-matrices.py`,
      `crates/pictura-codec/src/dng/camera_matrices.rs`.
- [x] **Canon CR3 colour, more bodies** — the EOS R1, R3 and PowerShot V1
      open with colour, fitted against their own camera JPEGs from
      owner-supplied samples, and the R6 Mark III regains its D55 + Tungsten
      pair; the RP and R50 spectral rows stay, checked against Canon's own
      white-balance presets (#1579). `scripts/fit-camera-jpeg-matrices.py`,
      `crates/pictura-codec/src/dng/camera_jpeg_matrices.rs`.
- [x] **Canon colour, remaining bodies** — the EOS R8 Mark II opens with
      colour, and the EOS M6 Mark II and PowerShot G7 X Mark III trade their
      same-sensor proxies for their own fits, all against their own camera
      JPEGs from owner-supplied samples; the fit script reads CR2, so the
      PowerShot G1 X Mark III (a CR2 body) opens with a D55 matrix, and CR2
      colour data stored as bytes now gives the as-shot white balance
      (#1583). `scripts/fit-camera-jpeg-matrices.py`,
      `crates/pictura-codec/src/dng/camera_jpeg_matrices.rs`, `cr2.rs`.
- [ ] Every Nikon camera opens with colour: verify each layout, colour sources for ~70 bodies, recent models first (#1498)
- [x] **Raw file workflow** (#473). Review and synchronize selected files,
      choose output RGB profile, depth, pixel size, resolution and sharpening,
      and save numbered JPEG, TIFF or PSD exports. Open Copy preserves the
      source record. Camera defaults, selective presets, per-file snapshots
      and opt-in JPEG/TIFF development share the Raw dialog. Enhance Details
      is a local approximation. HDR and panorama use 8-bit PNG inputs.
      `crates/pictura-app/cpp/pictura_raw_filmstrip.cpp`,
      `crates/pictura-app/cpp/raw_workflow.cpp`.
- [x] **DNG output** — Save Image… in the raw open's Pictura Raw dialog writes
      a mosaic DNG (lossless-JPEG tiles) or, with Convert to Linear Image, a
      linear DNG, with the colour tags, crop, orientation, the dialog's
      settings as `crs:` XMP, a thumbnail and optional JPEG preview developed
      with them, the original raw file on request, and an ACR compatibility
      level (approximate version mapping); linear DNGs open again (#402).
      `crates/pictura-codec/src/dng/write/`,
      `crates/pictura-app/src/cxxqt_object/open_jobs/raw_open/save_dng.rs`.
- [x] **Camera Raw settings stores** — Open Image and Done in the raw open's Pictura
      Raw dialog save every tab's settings as `crs:` XMP in a per-user Camera
      Raw database keyed by the file's content hash or in a `<name>.xmp`
      sidecar (Preferences ▸ File Handling), falling back to the database on a
      read-only folder. The external stores preserve unknown keys and leave
      vendor raw files unchanged (#401, #632).
      `crates/pictura-codec/src/pictura_raw/xmp.rs`,
      `crates/pictura-app/src/cxxqt_object/open_jobs/raw_open/store.rs`.
- [x] Export Settings To XMP, settings inside existing DNGs and Update DNG
      Previews (#1484). File Handling can skip a DNG's `.xmp` sidecar.
- [x] DNG `ProfileToneCurve` is applied in linear ProPhoto and exposure joins
      `BaselineExposure` before the clip; the shared Light tone bands keep
      pure black fixed and reduce the washed rendering of Shadows/Highlights
      (#1484). `crates/pictura-codec/src/dng/develop.rs`,
      `crates/pictura-adjust/src/light.rs`,
      `crates/pictura-render/src/gpu/shader.rs`.
- [ ] JPEG, TIFF and PSD from Save Options, file-naming templates (#633)
- [ ] ACR Workflow Options, ACR preferences, batch raw processing, and Purge
      Camera Raw (#633)
- [ ] A Camera Raw settings and preset menu (#633)

## Panels

- [x] **Nineteen populated panels** — Layers, History, Channels, Paths, Color,
      Swatches, Info, Histogram, Navigator, Notes, Properties, Adjustments,
      Brush, Clone Source, Character, Paragraph, Glyphs, Paragraph Styles and
      Actions. `crates/pictura-app/cpp/frame_build.cpp`.
- [x] **Properties** — compact Document, Pixel Layer and adjustment editors,
      with Sol-style controls for document settings, transforms, layer masks,
      vector masks and shape paths (#1672).
- [x] **Dockable panels**, a dark theme, a remembered layout, and the
      Essentials, Painting, Photography and Typography workspaces.
      `crates/pictura-app/cpp/panel_host_workspaces.cpp`.
- [x] Resize icon rail and floating row flyouts from the bottom edge or the lower corner facing the canvas (#953).
- [x] Window and Help Search reopen History in the icon rail flyout. Search outlines the visible panel (#838).
- [x] Window and Type restore workspace tabs, groups, rails and floats, using the active group for unassigned panels (#928).
- [x] Drop tabs and panel groups into an open icon flyout (#929).
- [x] **The toolbox, the options bar, and the keyboard-shortcuts editor.**
      `crates/pictura-app/cpp/toolbox.cpp`.
- [x] The Adjustments panel icon grid (#509)
- [x] Refine the Adjustments panel icon artwork (#819)
- [ ] Fill-layer presets in the Adjustments panel (#1521)
- [x] Measurement Log in Extended (#510): record Ruler, Count and selection
      measurements, manage data-point presets from the dockable footer panel, and export selected TSV rows
      with histogram CSVs. The panel includes selection and export controls and an Auto Display setting.
- [x] **The Tool Presets panel and `.tpl` libraries (#511)** — captures every tool and its options-bar snapshot, applies through the shared picker, filters by Current Tool Only, sorts by tool, supports the three display modes, and loads/replaces/saves `.tpl` and native `.kpset` libraries. `crates/pictura-app/cpp/panels/tool_presets_panel.cpp`.
- [x] **The Styles panel and `.asl` presets (#512)** — thumbnails in five display modes, click to apply and `Shift`-click to add effects on the selected layers, drag onto Layers rows or the canvas, create/clear/rename/delete, `.asl` load and save, and an original default style set. `crates/pictura-app/cpp/panels/styles_panel.cpp`.
- [x] **The Styles picker on the Shape and Pen options bar (#1910)** — the Shape tools and Pen/Freeform Pen in Shape mode pick a Styles preset before drawing, persisted in the tool options, and each new shape layer carries the style in the creation history state. `crates/pictura-app/cpp/panels/style_preset_button.cpp`.
- [x] Blending Options in layer style presets (#1911) — `.asl` and native presets carry `blendOptions`, the shared New Style dialog offers Include Layer Effects and Include Layer Blending Options, applying a preset replaces or keeps Blending Options by replace/append, and Clear Style resets them. `crates/pictura-codec/src/preset_library/style.rs`; `crates/pictura-app/cpp/new_style_dialog.cpp`.
- [ ] Channel panel spot channels, Split and Merge, and Panel Options (#513)
- [x] History Options, Clear History and purge, and New Document from state
      (#514). Edit > Purge > Histories and All clear states across open documents
      and keep snapshots (#1269).
- [x] Histogram view modes, statistics, the source menu, cache and refresh, and
      the 16/32-bit bins (#515)
- [x] The Histogram original and adjusted preview while an adjustment previews
      (#1890)
- [x] The Histogram channel menu's CMYK and Lab plates for converted documents
      (#1891)
- [x] Individual Info readout cells and colour menus for Color Samplers (#536)
- [x] Info panel document details (dimensions in px/in/cm, colour mode and bits,
      channels, layer count, file size, modified state, path) and active-layer
      details (type, channels, cursor pixel sample) (#1945)
- [x] Color samplers and their Info readout space and depth saved in PSD
      (resources 1073 and 1038) (#1969)
- [x] Info panel sample-size readout and CMYK gamut exclamation (#1970)
- [x] Info panel live gesture readouts: marquee, zoom, and crop size, crop
      angle, the start, ΔX/ΔY, angle, and distance of line, pen, gradient, and
      move drags, and Free Transform scale, angle, and skew (#1971)
- [x] Info panel before/after readouts for adjustments, for the pointer and every
      color sampler, in Image > Adjustments dialogs and Properties edits (#1972)
- [x] Character panel font style, language, tsume, underline, fractional widths,
      faux bold, and italic (#517)
- [x] Font, size, colour, and other character settings on part of a horizontal
      type layer, kept in PSD, undo, and actions (#2015)
- [x] The Paragraph Justification dialog and RTL direction (#518)
- [x] The Character Styles panel (#519)
- [x] Navigator proxy colour, Ctrl-drag proxy positioning, zoom buttons, and
      typed zoom (#520)
- [x] Make Work Path, clipping-path designation, and the panel-options
      thumbnail size (#521)
- [x] The Fill Path and Stroke Path dialogs, their Subpath variants, and History as
      a fill source (#1764)
- [x] Paths and the clipping path in TIFF output (#1761)
- [ ] Notes Author and Colour options, and the PSD, PDF and TIFF annotation
      round-trip (#522)
- [x] **The Actions panel and its engine** — the set/action/step tree, Button
      mode, command and Brush/Pencil tool-stroke recording, playback including
      conditional steps, the panel menu, action/step dialogs, exact version-16
      `.atn` read/write, and atomic `Actions Palette.psp` persistence.
      `crates/pictura-app/cpp/panels/actions_panel.cpp`,
      `crates/pictura-script/`, `crates/pictura-codec/src/action_file.rs`
      (#301).

## Automation

- [x] **A non-interactive `--headless` mode.**
      `crates/pictura-app/cpp/main.cpp`.
- [x] **A local control server** on a Unix socket, with JSON methods for documents,
      layers, selections, filters with parameters, adjustments, commands, history,
      PNG export, and pointer and key input.
      `crates/pictura-app/cpp/control_server.cpp`.
- [x] **An MCP server:** `pictura --mcp` speaks MCP over stdio to a running window
      or a private headless instance. `crates/pictura-mcp/`.
- [x] **Agent Control in Preferences:** enable agents, set their permissions, and
      copy a client configuration. `crates/pictura-app/cpp/preferences_agent_page.cpp`.
- [x] **One-click MCP client registration** from Preferences.
      `crates/pictura-app/cpp/client_registration.cpp`.
- [x] **Agent Control in Flatpak and Snap builds**, with no extra sandbox
      permission. `crates/pictura-app/cpp/agent_control.cpp`.
- [x] MCP protocol revision 2026-07-28 with stateless discovery and tools alongside the legacy handshake
      ([#1080](https://github.com/KookaStudio/KookaPictura/issues/1080)).
- [x] **Live agent sessions with permissions:** a control server in the running
      app, off by default, with permission tiers, allowed folders, and approval
      prompts. `crates/pictura-app/cpp/agent_control.cpp`.
- [x] **A Rust command catalogue and the shared command-recording bus** — the
      catalogue drives the menu tree and the checked-in `command_ids.h`; the
      C++ command bus gains executors, context handlers, a recording sink, and
      `executeRecorded` (#273, #616).
      `crates/pictura-script/src/command_catalogue.rs`,
      `crates/pictura-app/cpp/commands.cpp`.
- [x] **File ▸ Automate ▸ Create Droplet** — saves an action and its Batch
      options as a portable `.opd` file, with an optional `.desktop` launcher on
      Linux; `pictura --droplet <file.opd> <paths…>` runs it, silently with
      `--headless` (#617).
      `crates/pictura-script/src/droplet.rs`, `crates/pictura-app/cpp/frame_droplet.cpp`.
- [x] **File ▸ Automate ▸ Batch** — runs an action over a folder (optionally
      with subfolders) or the open documents, with the Open and Save As
      overrides, None / Save and Close / Folder destinations, CS6 File Naming,
      and Stop or Log error handling; File ▸ Open is now a recordable step and
      Save As steps carry their format options (#618).
      `crates/pictura-script/src/batch/`, `crates/pictura-app/cpp/batch_runner.cpp`.
- [x] The Batch Bridge source from the Files panel selection or current folder (#1406)
- [ ] The Batch Import source (#1406)
- [ ] The remaining Automate commands (#619). Conditional Mode Change uses
      Pictura-native action events, and Crop and Straighten Photos handles flat
      scans with separated, contrasting photos. PDF Presentation, Contact Sheet
      II, Picture Package, Photomerge, and Web Photo Gallery have bounded
      JPEG/PNG workflows. PDF Presentation offers source duplication, name sorting,
      drag ordering, full-screen display, timed page advance and standard transitions.
      PDF slideshow looping, page backgrounds and metadata captions remain open,
      as does Contact Sheet Bridge input. Picture Package uses Pictura layouts, Gallery uses
      original styles, and Photomerge uses approximate alignment and projections.
      Image Processor writes JPEG, PSD and TIFF from eligible folder sources
      or plain open documents and can reuse the first Raw settings for one run.
      Broader source, action and compatibility coverage remain tracked here.
- [x] An isolated QuickJS host with an active-layer DOM, Hide action, and
      approved Open and New notifiers (#620, first stage).
- [ ] Broader scripting DOM, Action Manager events, and JSX compatibility (#620)
- [ ] A script console, sandbox limits, a security prompt, and the progress
      bridge (#621)
- [x] Variables and data-driven graphics (#622)
- [x] A Rust C-ABI plug-in loader and the Plug-in manager dialog (#623): discovery, capability negotiation, selector dispatch, Plug-in manager, Plug-ins preferences page, About Plug-in dialog and error banner
- [x] The Mini-Bridge replacement Files panel (#624): `Window > Panels > Files` with favorites, folder tree, lazy thumbnails, preview/metadata, open/place/drag actions and persisted browser preferences

## Application frame, menus and preferences

- [x] **The application frame** and its ten top-level menus, with 413 live
      commands. `crates/pictura-app/cpp/commands.cpp`.
- [x] **App cursor artwork** (#1736) — mapped tool and standard cursor states
- [x] **External icon and cursor libraries** (#1737) — bundled SVG catalogs, stable JSON bindings, and a persistent render cache
      use the reusable 32×32 SVG library with per-binding hotspot offsets.
- [x] **Preferences** — General, Interface, File Handling, Performance,
      Transparency & Gamut, Units, Guides and Type, with slider/numeric rows,
      the standard Pictura colour picker and the Type pane's two-column layout
      (#1939). `crates/pictura-app/cpp/preferences_dialog.cpp`,
      `crates/pictura-app/cpp/preferences_type_page.cpp`.
- [x] **Settings backup and restore** — Preferences ▸ General exports every user
      store to one `pictura.json` and stages an import that applies before the
      next launch (#1155). `crates/pictura-app/cpp/settings_backup.cpp`.
- [x] **Live UI size** — Window ▸ UI Size row (minus, readout, plus, reset) and
      an Interface ▸ UI Size control, 75–200 % in 10 % steps, applied without a
      restart and persisted. `Ctrl+Alt++`, `Ctrl+Alt+-`, and `Ctrl+Alt+0` step
      or reset it; the tools column scrolls so the frame stays resizable at
      every scale. Not CS6's four-step restart-only setting; added by owner
      decision (#798). `crates/pictura-app/cpp/theme.cpp`.
- [x] **Help ▸ Search** (`Shift+Space`) — finds any command, tool, panel,
      Preferences page or key panel control by name, shows where it lives, and
      runs or reveals it. Not a CS6 feature; added by owner decision.
      `crates/pictura-app/cpp/search_bar.cpp`.
- [x] **Help ▸ System Info and Submit Issue** — a snapshot environment report
      with Copy, and a prefilled GitHub issue carrying the same report.
      `crates/pictura-app/cpp/system_info.cpp`.
- [x] **Help ▸ Developer ▸ Pictura Metrics (#1589)** — a light-yellow floating
      tool window (off at startup, never saved; drag it off the app, resize it,
      close it to stop collecting) refreshed every 2 s, laid out as tables in two columns (titled Pictura Metrics):
      Pictura Resource Usage (RAM, swap, CPU, threads, GPU time, CPU by thread
      group, RAM, CPU and per-group history charts, GPU busy and memory from DRM
      fdinfo), Pictura Memory Budget (governor, scratch disk, tiles), Pictura
      Activity (open files, disk I/O, page faults, context switches, jobs
      running, edit and paint p50/p95), Platform (OS, desktop, memory, swap, a
      per-CPU heat matrix, system GPU) and the build placeholder. Live process
      and machine counters come from procfs on Linux and from Mach, `sysctl`
      and `libproc` on macOS (#1778), where per-process swap, context switches
      and the DRM GPU rows read `n/a`. Platform identity, application timings
      and memory-governor diagnostics are available on other platforms.
      Added by owner decision as a Kooka extension.
      `crates/pictura-app/cpp/debug_toolset_panel.cpp`.
- [x] **Start screen** — a branded card over the empty document area with
      New, Open, and the ten most recent files, shown at launch and after the
      last document closes. Not a CS6 feature; added by owner decision (#1804).
      `crates/pictura-app/cpp/start_screen.cpp`.
- [x] Status bar readouts and the status-bar options popup (#497), with the
      full CS6 readout list in the main status bar and detached-window footers
      (#1899)
- [x] The active layer name in the title bar (#498)
- [x] `Ctrl+Tab` and `Shift+Ctrl+Tab` document cycling (#499)
- [x] Window ▸ Arrange: Float, Tile, Cascade, Match and New Window (#500)
- [x] Window ▸ Arrange layout presets: Tile All Vertically/Horizontally, 2-up,
      3-up H/V/Stacked, 4-up, 6-up, Match Rotation, and the section separators
      (#1836). The CC-era menu placement of Photoshop's Arrange Documents
      layouts; an owner-requested extension.
- [x] Document tab tear-out into floating windows, docking a floating window
      back by its header (drop, Ctrl+drag, or double-click), top-level
      floating windows on Wayland, and the tab and header context menus (#317)
- [x] Floating document windows are separate taskbar windows with minimize and
      maximize, host opened documents as tabs, and carry a per-window zoom and
      readout menu defaulting to Document Dimensions (#1771, #1899)
- [x] The full document label in the tab tooltip (#917)
- [x] The open-document list at the bottom of the Window menu (#923)
- [x] Menu customization: Edit ▸ Menus, hidden and coloured items, Show All
      Menu Items, menu sets, and workspace capture (#501)
- [x] The per-command menu enablement matrix (#501)
- [x] The Type menu: work path, convert to shape, find and replace, and the
      remaining option rows (#502)
- [ ] Check Spelling with a bundled dictionary (#1443)
- [x] Browse and install Google Fonts from the Type menu: a pinned, bundled
      catalogue with search, filters and in-face previews; installs keep
      their licence and provenance and survive a restart; the missing-font
      alert offers the family. Not a CS6 feature (#1442).
      `crates/pictura-app/cpp/google_fonts_dialog.cpp`.
- [x] View ▸ Show/Extras, Show Extra Options, Grid, Pixel Grid, Layer Edges,
      Target Path, Lock/Clear Slices, 200% and Print Size using the current screen’s physical DPI (#503, #803)
- [x] View ▸ Gamut Warning, pixel aspect ratio presets and per-view correction (#503)
- [x] View ▸ Snap and Snap To: guides, grid, layers, slices and document bounds
      for every drag tool, transforms, guides and the ruler origin (#305)
- [x] File ▸ Scripts ▸ Load Files into Stack: the Load Layers dialog, one
      native-size layer per file on a new canvas, Auto-Align, and the embedded
      smart-object option (#1277)
- [x] File ▸ Browse… (the Bridge replacement) and File ▸ Scripts ▸ Statistics…;
      the remaining File-menu leaves are tracked by #617/#619/#620/#630 (#504)
- [x] The Plug-ins preferences page (#623); the Cursors and 3D panes remain
      (#505)
- [x] The sparse existing panes: General, Interface, File Handling, Units and
      Guides gain the settings whose behaviour already existed (#506)
- [x] Beep When Done, Dynamic Color Sliders, Enable Text Drop Shadows, File
      Extension case and Show Slice Badges (#2054)
- [x] Auto-Update Open Documents, Image Previews, the place options and the
      pixel-grid snap for vector tools and transforms (#2054)
- [x] **Memory governor** — one process-wide ceiling (Memory Usage % of RAM,
      default 60 %, capped by the cgroup's `memory.max` and `memory.high`),
      memory-pressure tracking, and fallible reservations. New Document, Add
      Layer, brushing, history, snapshots, Save, Open, the fills, Move, Free
      Transform and Image Size are refused with "not enough memory" instead of
      being OOM-killed. A Memory Usage control on the Performance page (#1211).
      `crates/pictura-core/src/memory/`.
- [x] **Content-sized pixel layers** — a new pixel layer stores no pixels; the
      paint, fill and filter engines grow a layer to their damage, Move and Free
      Transform trim it to its content, and PSD keeps the stored rect (#1208).
      `crates/pictura-core/src/layer_bounds.rs`.
- [x] **Tiled pixel planes** — document planes are 256² tiles per channel that
      are empty, uniform or shared copy-on-write, so a white Background costs
      nothing, an edit forks only the tiles it touches, history shares untouched
      tiles, and PSD read and write stream through them (#1212, #1213).
      `crates/pictura-core/src/tiled_plane.rs`.
- [x] **Tiled history** — undo states and named snapshots hold references to
      tiles, so a snapshot and its restore copy no pixels, and history's budget
      counts each tile it keeps beyond the live document once (#1215).
      `crates/pictura-app/src/history/`, `crates/pictura-core/src/memory/census.rs`.
- [x] The Performance preferences pane: Memory Usage slider and ceiling, History
      States (applied at once), Cache Levels capping the view pyramid with the
      History & Cache presets, the fixed tile size, the Scratch Disks list and
      the graphics processor, plus the Scratch Sizes and Efficiency status-bar
      readouts (#636). `crates/pictura-app/cpp/preferences_performance.cpp`.
- [x] Accessible canvas and native control labels, Interface contrast, patterns and reduced motion, plus light SVG artwork (#507).
- [ ] Verify desktop screen-reader navigation and finish custom control keyboard
      support (#507)
- [x] Shortcut sets: save and load, workspace-assigned, Summarize HTML, and
      Legacy Channel Shortcuts (#508)
- [x] Shortcuts and Menus-tab state for user workspaces, kept across rename
      and scrubbed from every set on delete; Rename Workspace… is not in CS6
      (#1714). `crates/pictura-app/cpp/panel_host_workspace_commands.cpp`.
- [x] Quick fill with Alt+Backspace and Ctrl+Backspace (#524)

## Engine and performance

- [x] Authoritative layer content for pixels, adjustments, fills, text, shapes,
  smart objects, and groups, with PSD preservation and shared render routing (#1344).

- [x] **A Rust engine under a Qt 6 shell** — ten engine crates, with no Qt type
      in any of them. `crates/`.
- [x] **A wgpu/Vulkan compute path** for compositing, the heavy filters, and the
      live paint stroke, gated behind a one-time comparison against the CPU
      reference. `crates/pictura-render/src/gpu/`.
- [x] **Parallel PSD decode** — layer channels, merged RLE rows, and
      ZIP-prediction rows decode on rayon, byte-identical to the serial decode
      with the same first error. `crates/pictura-codec/src/read/`. (#1019)
- [x] **Lazy, file-backed PSD open** — 8-bit raw and RLE layer channels are
      indexed at open and decoded a 256-row band at a time on first read; an
      unedited tile drops back to the file instead of scratch, and the file's
      merged image is the first picture until the first edit (#1218, #1318).
      `crates/pictura-codec/src/lazy.rs`.
- [x] Fit-to-screen first paint without rebuilding every level from level 0
      (#1321)
- [x] **Streamed saves** — the PSD/PSB and row-based raster writers stream a
      band of rows at a time into the temp file, and the save gate reserves
      what a save holds, so a large tiled document saves under a memory limit
      (#1320). `crates/pictura-codec/src/write_stream.rs`.
- [x] A typed `prefs.toml` store, the config and state split, migration,
      quarantine, and the reset gesture (#641)
- [x] Bundled German, Finnish, Arabic, and Hebrew, community translation import,
      and locale number formatting (#642, #1488)
- [x] RTL layout supports imported and bundled catalogs (#1488)
- [x] Live switching of the interface language without restarting (#1501)
- [x] Structured Qt and Rust diagnostics with a rotating file sink, plus the
      opt-in History Log in text files and PSD, PSB, JPEG, and TIFF XMP (#643)
- [ ] Opt-in telemetry and `KOOKA_PICTURA_NO_TELEMETRY` (#644)
- [x] A stable error-code registry, and the FFI `OpStatus` and `catch_unwind`
      boundaries (#645)
- [x] Safe paths and decoder decompression-bomb guards (#646)
- [ ] Flatpak portal confinement (#647)
- [x] An aarch64 (ARM64) AppImage, built natively and self-updating (#1419)
- [x] aarch64 `.deb` and `.rpm` packages (#1433)
- [x] winget, scoop, and AUR (`kooka-pictura-bin`) manifests generated from
      each release's assets and attached to the release (#709)
- [x] Each release publishes those manifests to winget-pkgs, the scoop bucket,
      and the AUR once their secrets are configured, and AUR installs show the
      AUR update command (#1974)
- [ ] A Homebrew cask for the macOS DMG, after signing and notarization (#1973)
- [x] PSNR, windowed grayscale DSSIM, CIEDE2000, seeded metric properties,
      bounded PSD fuzzing, and four CPU Criterion workloads (#648)
- [x] `--version` and About diagnostics for the build, Qt runtime, renderer,
      GPU adapter, and driver (#649). The stable update checker shipped in
      #1146.
- [x] Edition gating for Standard and Extended (#650): `PICTURA_EDITION`
      selects the surface (default Extended); Standard hides the Count tool,
      the 3D commands, the Measurement Log and the Count overlay, while the
      Timeline stays in both editions.
- [x] Opt-in performance metrics: phase timings, edit records and GPU counters
      (#651)
- [x] Parallel CPU kernels for adjustments, effect mattes, clipping and the
      display colour transform, byte-identical to the serial path (#1011)
- [x] Parallel preparation of layer-effect passes before banded CPU compositing,
      with ordered replay and exact output (#1179)
- [x] Cold styled composites within 1000 ms on the acceptance workstation, with
      exact SIMD Gaussian fields and cache-local u8 convolution (#1178, #1179)
- [x] Reuse warm whole-layer effect passes for short sub-region composites
      (#1180)
- [x] A moved or nudged styled layer replays its effect passes translated
      instead of rebuilding them, and a nudge refreshes only its damage (#1956)
- [x] Visibility toggles patch the Layers row in place instead of rebuilding
      the panel snapshot and thumbnails (#1197)
- [x] Frame-budget instrumentation (#941)
- [x] A tile cache with hit-rate accounting (#942): the viewport presents a
      256² display tile pyramid, with no stored full-resolution composite for
      layered documents (#1216); export, selections, previews, conversions and
      dialog backdrops read bands, tiles or reduced levels instead of a whole
      composite (#1274); the whole-level rebuild remains only as an independent
      test oracle, excluded from ordinary app builds (#1349)
- [x] Scratch paging and Efficiency accounting (#943): cold tiles pack (LZ4)
      and spill to checksummed scratch volumes under the memory ceiling, with
      Scratch Sizes and Efficiency in `status` (#1217).
      `crates/pictura-core/src/scratch.rs`, `crates/pictura-core/src/memory/eviction.rs`.
- [x] Tile job batching reports progress and stops at block boundaries in the
      staged Free Transform resampler (#944)
- [ ] Per-tile filter cancellation (#945)
- [x] Global bit-depth and colour-mode availability gating for confirmed rules (#490)

## Development workflow

- [x] **Opt-in shared agent CPU quota** across worktrees and coding harnesses,
  with a stable per-user verification lock (#1490).
- [x] **Managed agent resource guards** with memory and swap limits, a shared
  verification queue, and canonical OpenCode policy enforcement (#1529).

## Specification corpus

- [x] [Build and Packaging](docs/01-architecture/build-and-packaging.md)
      and its [architecture references](docs/TRACEABILITY.md#01-architecture)
      (#494).
- [ ] The architecture specs' crate map, which still names crates that were
      never created (#495)

The [traceability matrix](docs/TRACEABILITY.md) records draft specifications.
Each area still needs cross-review before its status changes.

## Not planned

Kooka Pictura targets photo editing. The following are out of scope by
design rather than merely unscheduled. The rationale and the revisit
condition behind each live in
[`docs/00-overview/feasibility-and-non-goals.md`](docs/00-overview/feasibility-and-non-goals.md).

- 3D tools and 3D layers — the 3D object and camera tools sit in the tool
  catalogue but are not built, and there is no 3D panel
- Video, the timeline, and video layers — exact timeline parity; Render Video
  is deferred Extended-only until a codec backend exists
- DICOM (Extended) — a separate medical-imaging domain; the Count tool and the
  measurement scale ship
- Print fidelity matching Adobe's engine
- Adobe cloud services (Creative Cloud, Cloud Documents, Behance, Stock)
- Adobe Camera Raw parity — Pictura Raw is an independent approximation
- Adobe plug-in (`.8bf`) binary compatibility
- ExtendScript and JSX compatibility — a substitute automation API is planned
  instead
- Bundled Adobe assets (brushes, patterns, gradients, profiles, fonts)
- Artboards — a post-CS6 feature
- Extract and Pattern Maker — removed from the default install in CS4 and
  optional downloads in CS6, so not a parity target. The Filter menu still
  shows the rows
- Byte-exact PSD output (preserve-and-round-trip instead)
