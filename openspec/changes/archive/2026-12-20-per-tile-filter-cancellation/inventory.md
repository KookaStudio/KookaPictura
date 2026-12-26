# Filter cancellation inventory

This inventory records source coverage and remaining work for all 118 catalogue variants and their shared execution paths. The catalogue-wide test supplies an active fixture for each variant and supplements the stage-specific cases named in the test plan. The entries record drafts and source review. No entries are runtime verification or latency evidence.

| Filter | Catalogue row | Execution stages and checks |
| --- | --- | --- |
| Liquify | `crate::catalogue::rows::paint::LIQUIFY` | Native; mesh scan, scaling, resampling and writeback polling drafted. Workspace viewport, backdrop and grid workers use snapshots with shared mesh blocks; very large brush gestures and render timing await review. |
| AdaptiveWideAngle | `crate::catalogue::rows::paint::ADAPTIVE_WIDE_ANGLE` | Native; draft source copy, fine mesh, constraint/solver, setup and raster polling; workspace solve, viewport, loupe, mesh, constraint geometry and inverse/selection hit workers are wired. Completed transient arcs are cached and reprojected in batches. Embedded Smart Objects resolve their filter-chain input on the viewport worker. The opt-in profile submits Escape from viewport, Detail and constraint-file stages and cancels source, solve, display, geometry and hit work at named worker boundaries. Native timings remain unmeasured. |
| LensCorrection | `crate::catalogue::rows::paint::LENS_CORRECTION` | Native; copy, row and output polling drafted. Workspace uses an asynchronous viewport and prepares embedded sources on the worker; inline external profile and embedded resource processing still require timing evidence. |
| VanishingPoint | `crate::catalogue::rows::paint::VANISHING_POINT` | Native; committed patch and grid checks, staged workspace preparation, snapshot, floated selection and Heal paths drafted. Workspace open, preview and acceptance run on cancellable workers; plane metadata for a pixel edit is staged through Apply. Plane geometry and preview frames publish together. Finish polls through deep plane families and grid lines. The opt-in profile submits Escape during gestures, grid presentation and dirty capture/publication. It cancels source, backdrop, preview, grid acceptance, float Heal and merge work at named boundaries. Native latency and peak process memory remain unmeasured. |
| OilPaint | `crate::catalogue::rows::paint::OIL_PAINT` | Native; luminance, aggregation, height, shading and chunked scratch initialization have draft checks; peak memory and timing unmeasured. |
| ColoredPencil | `crate::catalogue::rows::paint::COLORED_PENCIL` | Ported; source detail map, stroke-map transform, dilation, Gaussian wash and row output are drafted; timing unverified |
| Cutout | `crate::catalogue::rows::paint::CUTOUT` | Ported; median, band map, majority vote, bounded flood, palette and output checkpoint sources drafted. |
| DryBrush | `crate::catalogue::rows::paint::DRY_BRUSH` | Ported; Draft paint preparation, intermediate passes and output; timing unverified |
| FilmGrain | `crate::catalogue::rows::paint::FILM_GRAIN` | Ported; draft Rayon row/chunk polling with completed-work checkpoint; review and timing pending |
| Fresco | `crate::catalogue::rows::paint::FRESCO` | Ported; Draft paint preparation, intermediate passes and output; timing unverified |
| NeonGlow | `crate::catalogue::rows::paint::NEON_GLOW` | Ported; cancellable lightness allocation/rows, shared Gaussian and output; stage tests drafted. |
| PaintDaubs | `crate::catalogue::rows::paint::PAINT_DAUBS` | Ported; Draft paint preparation, intermediate passes and output; timing unverified |
| PaletteKnife | `crate::catalogue::rows::paint::PALETTE_KNIFE` | Ported; draft table, output, palette and blur checks; unreviewed |
| PlasticWrap | `crate::catalogue::rows::paint::PLASTIC_WRAP` | Ported; Draft paint preparation, intermediate passes and output; timing unverified |
| PosterEdges | `crate::catalogue::rows::paint::POSTER_EDGES` | Ported; Draft paint preparation, intermediate passes and output; timing unverified |
| RoughPastels | `crate::catalogue::rows::paint::ROUGH_PASTELS` | Ported; Draft paint preparation, intermediate passes and output; timing unverified |
| SmudgeStick | `crate::catalogue::rows::paint::SMUDGE_STICK` | Ported; cancellable shared median, motion, detail, grain and darkest-line preparations and output; stage tests drafted. |
| Sponge | `crate::catalogue::rows::paint::SPONGE` | Ported; Draft paint preparation, intermediate passes and output; timing unverified |
| Underpainting | `crate::catalogue::rows::paint::UNDERPAINTING` | Ported; Draft paint preparation, intermediate passes and output; timing unverified |
| Watercolor | `crate::catalogue::rows::paint::WATERCOLOR` | Ported; Draft paint preparation, intermediate passes and output; timing unverified |
| FieldBlur | `crate::catalogue::rows::blur::FIELD_BLUR` | Native; Cancellable shared variable-radius pyramid, bokeh and noise; native stage tests drafted. |
| IrisBlur | `crate::catalogue::rows::blur::IRIS_BLUR` | Native; Uses cancellable variable-radius pyramid, bokeh and noise; active-pin case drafted. |
| TiltShift | `crate::catalogue::rows::blur::TILT_SHIFT` | Native; Uses cancellable variable-radius pyramid plus clip copy, distortion vectors and smear stages; tests drafted. |
| PathBlur | `crate::catalogue::rows::blur::PATH_BLUR` | Native; Cancellable vector grid, batched gather and writeback with stage tests drafted. |
| SpinBlur | `crate::catalogue::rows::blur::SPIN_BLUR` | Native; Cancellable batched gather and writeback with stage tests drafted. |
| GaussianBlur | `crate::catalogue::rows::blur::GAUSSIAN_BLUR` | Native; `blur::gaussian` → `kernel::gaussian_blur_planes`: per-plane horizontal rows and 16×128 vertical blocks have draft checks and tests; allocation and full timing pending. |
| MotionBlur | `crate::catalogue::rows::blur::MOTION_BLUR` | Native; `blur::motion`: step preparation and parallel output rows per plane have draft checks; conversion/copy allocation and timing pending. |
| RadialBlur | `crate::catalogue::rows::blur::RADIAL_BLUR` | Native; `blur::radial`: source preparation and allocation, parallel 64×64 tiles and per-plane copyback have draft checks; timing unmeasured. |
| BoxBlur | `crate::catalogue::rows::blur::BOX_BLUR` | Native; `blur::box` → `box_blur_planes` / `box_blur_axis`: conversion, horizontal rows and prefix allocation, vertical strip allocation and processing, and copyback have draft checks; timing unmeasured. |
| ShapeBlur | `crate::catalogue::rows::blur::SHAPE_BLUR` | Native; cancellable shape raster, run generation, prefix buffers and convolution; stage tests drafted. |
| SurfaceBlur | `crate::catalogue::rows::blur::SURFACE_BLUR` | Ported; ported `photorust::dispatch` → convolve surface blur: draft checks in source clone, row work and conversion; timing pending. |
| SmartBlur | `crate::catalogue::rows::blur::SMART_BLUR` | Native; draft copy, row and tap polling; unreviewed |
| LensBlur | `crate::catalogue::rows::blur::LENS_BLUR` | Native; draft radius, aperture, source and sample polling; allocation and timing pending |
| Average | `crate::catalogue::rows::blur::AVERAGE` | Ported; draft accumulation/output polling; unreviewed |
| Blur | `crate::catalogue::rows::blur::BLUR` | Native; draft shared Gaussian polling; unreviewed |
| BlurMore | `crate::catalogue::rows::blur::BLUR_MORE` | Native; draft shared Gaussian polling; unreviewed |
| BlurGallery | `crate::catalogue::rows::blur::BLUR_GALLERY` | Native; Uses cancellable shared radius, smear, motion gather and noise with bounded weight merging; stack case drafted. |
| AccentedEdges | `crate::catalogue::rows::distort::ACCENTED_EDGES` | Ported; Draft field, stroke preparation and output; timing unverified |
| AngledStrokes | `crate::catalogue::rows::distort::ANGLED_STROKES` | Ported; Draft field, stroke preparation and output; timing unverified |
| Crosshatch | `crate::catalogue::rows::distort::CROSSHATCH` | Ported; streaked paint preparation, pen lines, neighbourhood detail, per-pass output and sharpening have draft checks; timing unverified |
| DarkStrokes | `crate::catalogue::rows::distort::DARK_STROKES` | Ported; Draft field, stroke preparation and output; timing unverified |
| InkOutlines | `crate::catalogue::rows::distort::INK_OUTLINES` | Ported; Draft field, outline, mask flood and output; timing unverified |
| Spatter | `crate::catalogue::rows::distort::SPATTER` | Ported; Draft throw, sampling, median and output; timing unverified |
| SprayedStrokes | `crate::catalogue::rows::distort::SPRAYED_STROKES` | Ported; Draft throw, sampling, median and output; timing unverified |
| SumiE | `crate::catalogue::rows::distort::SUMI_E` | Ported; Draft field, stroke preparation and output; timing unverified |
| Displace | `crate::catalogue::rows::distort::DISPLACE` | Ported; draft map scan and shared remap checks; unreviewed |
| DiffuseGlow | `crate::catalogue::rows::distort::DIFFUSE_GLOW` | Native; draft preparation, blur and output polling; unreviewed |
| Glass | `crate::catalogue::rows::distort::GLASS` | Native; draft preparation, blur and output polling; unreviewed |
| OceanRipple | `crate::catalogue::rows::distort::OCEAN_RIPPLE` | Native; draft lattice, copy and row polling; unreviewed |
| Pinch | `crate::catalogue::rows::distort::PINCH` | Ported; draft shared remap, conversion and sampling checks; unreviewed |
| PolarCoordinates | `crate::catalogue::rows::distort::POLAR_COORDINATES` | Ported; draft shared remap, conversion and sampling checks; unreviewed |
| Ripple | `crate::catalogue::rows::distort::RIPPLE` | Ported; draft shared remap, conversion and sampling checks; unreviewed |
| Shear | `crate::catalogue::rows::distort::SHEAR` | Ported; draft shared remap, conversion and sampling checks; unreviewed |
| Spherize | `crate::catalogue::rows::distort::SPHERIZE` | Ported; draft shared remap, conversion and sampling checks; unreviewed |
| Twirl | `crate::catalogue::rows::distort::TWIRL` | Ported; draft shared remap, conversion and sampling checks; unreviewed |
| Wave | `crate::catalogue::rows::distort::WAVE` | Ported; draft shared remap, conversion and sampling checks; unreviewed |
| ZigZag | `crate::catalogue::rows::distort::ZIG_ZAG` | Ported; draft shared remap, conversion and sampling checks; unreviewed |
| AddNoise | `crate::catalogue::rows::render::ADD_NOISE` | Ported; `photorust::dispatch` → `with_seed` mutex → `add_noise`: interleaved conversion, seed-lock wait, per-pixel row loop and conversion back have draft checks; full timing pending. |
| Despeckle | `crate::catalogue::rows::render::DESPECKLE` | Native; draft row and copy polling; unreviewed |
| DustAndScratches | `crate::catalogue::rows::render::DUST_AND_SCRATCHES` | Ported; cancellable shared sliding histogram and threshold writeback; stage tests drafted. |
| Median | `crate::catalogue::rows::render::MEDIAN` | Native; histogram setup, row processing and copyback have draft checks; allocations and timing pending. |
| ReduceNoise | `crate::catalogue::rows::render::REDUCE_NOISE` | Native; allocation, bilateral, chroma, sharpening and deblock checkpoints and tests drafted. |
| ColorHalftone | `crate::catalogue::rows::render::COLOR_HALFTONE` | Ported; draft averaging, copy and output checks; unreviewed |
| Crystallize | `crate::catalogue::rows::render::CRYSTALLIZE` | Ported; draft ownership, accumulation and writeback checks; unreviewed |
| Facet | `crate::catalogue::rows::render::FACET` | Ported; draft medoid, ordered grow and writeback checks; unreviewed |
| Fragment | `crate::catalogue::rows::render::FRAGMENT` | Ported; draft row, premultiplication and copy checks; unreviewed |
| Mezzotint | `crate::catalogue::rows::render::MEZZOTINT` | Ported; grain, recurrence, blend, vertical blur and output cancellation drafted. |
| Mosaic | `crate::catalogue::rows::render::MOSAIC` | Ported; draft cell averaging, output and alpha conversion checks; unreviewed |
| Pointillize | `crate::catalogue::rows::render::POINTILLIZE` | Ported; draft averaging, copy and output checks; unreviewed |
| Clouds | `crate::catalogue::rows::render::CLOUDS` | Native; draft field/output polling; unreviewed |
| DifferenceClouds | `crate::catalogue::rows::render::DIFFERENCE_CLOUDS` | Native; draft field/output polling; unreviewed |
| Fibers | `crate::catalogue::rows::render::FIBERS` | Native; draft field, reduction and output polling; unreviewed |
| LensFlare | `crate::catalogue::rows::render::LENS_FLARE` | Native; draft preparation and row polling; unreviewed |
| Lighting | `crate::catalogue::rows::render::LIGHTING` | Native; draft preparation and row polling; unreviewed |
| PictureFrame | `crate::catalogue::rows::render::PICTURE_FRAME` | Ported; Draft geometry, scanline raster and moulding, and final composition; specialized frame options and timing still need review |
| SmartSharpen | `crate::catalogue::rows::render::SMART_SHARPEN` | Native; Gaussian, disc, motion, iteration, halo, tonal and scratch stage checks are drafted and targeted-reviewed; timing unverified |
| UnsharpMask | `crate::catalogue::rows::render::UNSHARP_MASK` | Native; draft copy, Gaussian and combination polling; unreviewed |
| Sharpen | `crate::catalogue::rows::render::SHARPEN` | Native; draft copy, Gaussian and combination polling; unreviewed |
| SharpenEdges | `crate::catalogue::rows::render::SHARPEN_EDGES` | Ported; cancellable source copies, shared Gaussian, luminance blocks and output rows drafted |
| SharpenMore | `crate::catalogue::rows::render::SHARPEN_MORE` | Native; draft copy, Gaussian and combination polling; unreviewed |
| BasRelief | `crate::catalogue::rows::stylize::BAS_RELIEF` | Ported; Draft sketch field preparation and output; shared helper review and timing pending |
| ChalkCharcoal | `crate::catalogue::rows::stylize::CHALK_CHARCOAL` | Ported; Draft sketch field preparation and output; shared helper review and timing pending |
| Charcoal | `crate::catalogue::rows::stylize::CHARCOAL` | Ported; tone, Sobel, widening, streaks and normalization, and output have draft checks; timing unverified |
| Chrome | `crate::catalogue::rows::stylize::CHROME` | Ported; Draft preparation, exact-rank selection and output; parity and timing unverified |
| ConteCrayon | `crate::catalogue::rows::stylize::CONTE_CRAYON` | Ported; Draft sketch field preparation and output; shared helper review and timing pending |
| GraphicPen | `crate::catalogue::rows::stylize::GRAPHIC_PEN` | Ported; Draft shared streak generation, normalization and output; timing unverified |
| HalftonePattern | `crate::catalogue::rows::stylize::HALFTONE_PATTERN` | Ported; Draft screened output; geometry and math unchanged; timing unverified |
| NotePaper | `crate::catalogue::rows::stylize::NOTE_PAPER` | Ported; Draft sketch field preparation and output; shared helper review and timing pending |
| Photocopy | `crate::catalogue::rows::stylize::PHOTOCOPY` | Ported; Draft sketch field preparation and output; shared helper review and timing pending |
| Plaster | `crate::catalogue::rows::stylize::PLASTER` | Ported; Draft sketch field preparation and output; shared helper review and timing pending |
| Reticulation | `crate::catalogue::rows::stylize::RETICULATION` | Ported; Draft sketch field preparation and output; shared helper review and timing pending |
| Stamp | `crate::catalogue::rows::stylize::STAMP` | Ported; Draft sketch field preparation and output; shared helper review and timing pending |
| TornEdges | `crate::catalogue::rows::stylize::TORN_EDGES` | Ported; Draft sketch field preparation and output; shared helper review and timing pending |
| WaterPaper | `crate::catalogue::rows::stylize::WATER_PAPER` | Ported; Draft sketch field preparation and output; shared helper review and timing pending |
| Emboss | `crate::catalogue::rows::stylize::EMBOSS` | Ported; cancellable source copy, shared box blur and output-row polling drafted |
| Extrude | `crate::catalogue::rows::stylize::EXTRUDE` | Ported; Draft tower planning, stable sorting, walls, faces and writeback; timing unverified |
| FindEdges | `crate::catalogue::rows::stylize::FIND_EDGES` | Ported; cancellable source copy, premultiplication and Sobel rows drafted |
| Solarize | `crate::catalogue::rows::stylize::SOLARIZE` | Native; draft block/row polling; unreviewed |
| Diffuse | `crate::catalogue::rows::stylize::DIFFUSE` | Ported; Source copies and both seeded and iterative diffusion rows poll; stage tests drafted. |
| GlowingEdges | `crate::catalogue::rows::stylize::GLOWING_EDGES` | Ported; Draft source copy, premultiplication, gradient, dilation and output; targeted source review performed, timing unverified |
| Tiles | `crate::catalogue::rows::stylize::TILES` | Ported; cancellable source copy, ground fill, and ordered tile placement; stage tests drafted. |
| TraceContour | `crate::catalogue::rows::stylize::TRACE_CONTOUR` | Ported; Source copy and contour output rows poll; a stage test is drafted. |
| Wind | `crate::catalogue::rows::stylize::WIND` | Ported; Source copy and ordered row processing poll; a stage test is drafted. |
| Craquelure | `crate::catalogue::rows::stylize::CRAQUELURE` | Ported; Draft surface, crack network and output; timing unverified |
| Grain | `crate::catalogue::rows::stylize::GRAIN` | Ported; colour fields, directional streaks, speckle neighbourhood and output have draft checks; timing unverified |
| MosaicTiles | `crate::catalogue::rows::stylize::MOSAIC_TILES` | Ported; Draft luma, grid, shading and output; timing unverified |
| Patchwork | `crate::catalogue::rows::stylize::PATCHWORK` | Ported; Draft square averages and output; timing unverified |
| StainedGlass | `crate::catalogue::rows::stylize::STAINED_GLASS` | Ported; Draft cell ownership, tally, pane reduction and output; timing unverified |
| Texturizer | `crate::catalogue::rows::stylize::TEXTURIZER` | Ported; height allocation/generation, inversion, shared blur and shading checkpoints drafted. |
| Custom | `crate::catalogue::rows::other::CUSTOM` | Native; source copying and row work have draft checks; plane materialization and timing pending. |
| HighPass | `crate::catalogue::rows::other::HIGH_PASS` | Native; Gaussian passes and combine blocks have draft checks; allocations and timing pending. |
| Maximum | `crate::catalogue::rows::other::MAXIMUM` | Native; draft shared morphology polling; unreviewed |
| Minimum | `crate::catalogue::rows::other::MINIMUM` | Native; draft shared morphology polling; unreviewed |
| Offset | `crate::catalogue::rows::other::OFFSET` | Native; source copying and row work have draft checks; plane materialization and timing pending. |
| NtscColors | `crate::catalogue::rows::video::NTSC_COLORS` | Native; draft block/row polling; unreviewed |
| DeInterlace | `crate::catalogue::rows::video::DE_INTERLACE` | Native; draft block/row polling; unreviewed |
| HdrToning | `crate::catalogue::rows::engine_only::HDR_TONING` | Native; luminance, shared box passes, pivot and tonal output cancellation and stage tests drafted. |
| EmbedWatermark | `crate::catalogue::rows::digimarc::EMBED_WATERMARK` | Native; draft row polling; unreviewed |

## Shared execution stages

| Path | Stages needing cancellation audit | Status |
| --- | --- | --- |
| `pictura-render/src/filter.rs::apply_op_region` | Alpha crop, planar extraction, mask preparation, filter dispatch, crop and mask/alpha writeback | Draft chunked alpha/planar reads, staged crop and direct tiled blend/writeback. Layer metadata and all-stage latency remain to audit. |
| `pictura-filters/src/photorust/dispatch.rs::apply` | Validation and plan, planar/interleaved conversion, seed-lock acquisition, kernel, conversion back | Draft interleave, seed wait/reset and planar copyback checkpoints. Engine allocation and stage profiles are unverified. |
| `pictura-app/src/cxxqt_object/filter_tools/jobs/imp.rs` | Exact filtering, reduction, preview handoff, staged commit, composite, history and publication | Draft commit staging, composite, history and source publication. Retained-history and document snapshots remain a latency risk. |
| `pictura-app/src/cxxqt_object/impl_filters.rs` | Synchronous section/canvas and layer-mask paths | Normal filter dialogs route canvas work through the exact worker. Specialized Lens Correction, Liquify, Adaptive Wide Angle and Vanishing Point workspaces still have open paths. |
| `pictura-app/src/cxxqt_object/quick_mask/filter.rs` | Quick Mask filter path | Draft staged preview and commit, including coverage and display state. Pyramid publication cost is unverified. |
| `pictura-app/src/cxxqt_object/filter_tools/smart_apply.rs` and Smart Filter render | Smart Object authoring, evaluation and composite | Draft matching preview reuse, re-edit state and scoped composite. Scoped embedded decoding, native planes, ICC, linked payloads, and common normalization drafts are present. Resource parsing, source preparation and timing remain under audit. |
| `pictura-app/src/cxxqt_object/filter_tools/jobs/imp/preview.rs` | Preview requests, source identity, worker retirement and publication | Exact worker, pending handoff, closed-document worker retirement and cancel/reopen regression sources. |
| `pictura-app/src/cxxqt_object/filter_tools/jobs/imp/gallery.rs` | Gallery stack, thumbnail sample, preview pad and reduced workspace render | Draft worker supersession and projection; timing unverified. |
| `pictura-app/cpp/filter_commit.cpp` | Progress presentation and keyboard cancellation | Cancel button, visible Escape and early Escape reach the same token; active-kernel and post-filter GUI profiles are drafted. |
| `pictura-codec/src/read.rs` and codec helpers | Cold embedded PSD parse, pixel decoding, color normalization and linked payload handling | Cooperative RAW/RLE/ZIP, tile writes, prediction, native samples, indexed and ICC conversion, resource block copies and descriptor text/byte parsing. Metadata-heavy file timings remain unmeasured. |
| Specialized Lens Correction, Liquify, Picture Frame, and Vanishing Point workspaces | Active source, viewport, overlays and preview lifecycle | Draft viewport, backdrop, grid, picker and snapshot paths. Older source/render APIs remain for unscoped callers and reference fixtures. End-to-end cancellation and native platform timing are unverified. |
