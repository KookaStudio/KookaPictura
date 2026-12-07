## MODIFIED Requirements

### Requirement: Fujifilm bodies take camera-JPEG matrices

Fujifilm RAF bodies SHALL take the matrices
`scripts/fit-camera-jpeg-matrices.py` fits, by the method and acceptance
limits of "Panasonic bodies take spectral or camera-JPEG matrices", from
sample RAFs (raw.pixls.us, and for the X20, S2 Pro, S5000 and X-T2 (#1739)
rawsamples.ch and raw-files.com). The camera rendering SHALL be the JPEG section the
RAF header names, make and model SHALL come from its Exif IFD0, and the
presets from the raw directory's `0xF00C` record of (green, red, blue, EXIF
light source) quadruples: the daylight matrix under D65 (code 21) and the
tungsten matrix under Standard A (code 17). A RAF whose sensor section is
not a TIFF SHALL take its presets from the directory's records instead:
`0x2100` (green, red, green, blue) as Fine Weather (code 9) for the daylight
matrix and `0x2400` as Tungsten (code 3) for the tungsten matrix, their red
and blue corrected as the reader corrects that file's as-shot levels
("A RAF is normalized with its directory's layout and levels"). The
tungsten matrix SHALL be dropped when the pair does not read back its lights
within 2 %. The camera RGB SHALL be the demosaiced, upright image for a
SuperCCD file, and the mosaic otherwise. The script SHALL reject a sample
whose JPEG Exif maker note (`FUJIFILM`, then the offset of a little-endian
IFD counted from the note's start) records a film simulation (`0x1401`)
other than 0, Provia / Standard, or a saturation (`0x1003`) other than 0,
normal; a note that records neither tag is the standard rendering. Of a
body's several accepted samples, the generator SHALL take the first, in the
recorded order, that has both matrices, and else the first. Regional names
SHALL share their body's row (FinePix S5200 the S5600's, S6000fd the
S6500fd's, HS30EXR the HS33EXR's). A body none of whose samples is accepted
SHALL take the row of a fitted body with the same sensor where the
generator's `JPEG_PROXIES` names one: the X-Pro1 and X-E1 the X-M1's, the
X-E2, X100S and X100T the X-E2S's, the X-T3, X100V and X-E4 the X-T30's, the
X-H2 and X100VI the X-T5's, the GFX100S the GFX 100's, the GFX50S II the GFX
50S's, the X-A1 the X-A2's, the X-T100 the X-A5's, the X-T200 the X-A7's, and
the X-S1 and XF1 the X10's, the X-H1, X-Pro2, X-E3, X100F and X-T20 the
X-T2's, the FinePix F600EXR the F550EXR's, the F900EXR the HS50EXR's, the
X-A3 the X-A5's, and the X-A10 the X-A2's. Rows SHALL be keyed by make `FUJIFILM`. These
matrices reproduce Fujifilm's standard rendering and are approximate.

#### Scenario: Fujifilm bodies get their matrices [raf_jpeg_matrices]

- **WHEN** synthetic RAFs name make `FUJIFILM` and each fitted body, and the model `X-T99`
- **THEN** each fitted body has a matrix under its daylight light and, when the table pairs it, one under its tungsten light; the X-T30 differs from the X-T4; and the X-T99 has none

#### Scenario: Regional names share their body [raf_regional_names]

- **WHEN** synthetic RAFs name the FinePix S5200, S6000fd and HS30EXR, and the bodies they are sold as
- **THEN** each body has matrices, and each regional name has its body's matrices under its body's lights

#### Scenario: Proxy bodies take their sibling's row [raf_jpeg_proxies]

- **WHEN** synthetic RAFs name each proxy body and the fitted body it borrows from
- **THEN** each source is a fitted body, no proxy is, and each proxy has its source's matrices under its source's lights

#### Scenario: Only the standard rendering is fitted [raf_film_rendering]

- **WHEN** `scripts/fit-camera-jpeg-matrices.py --self-check` reads synthetic JPEGs, little- and big-endian, whose maker note records film mode 0 and saturation 0; film mode 0x200 or 0x600; saturation 0x100 or 0x8000; neither tag; a note not starting `FUJIFILM`; and no Exif IFD
- **THEN** it names the film simulation or the saturation for the second and third kinds, and accepts the others

#### Scenario: Fujifilm matrices keep white neutral [raf_jpeg_matrices_white]

- **WHEN** each Fujifilm body's as-shot transform is built for an `AsShotNeutral` equal to each of its matrices' response to the white at that matrix's light
- **THEN** each neutral is positive and the reported temperature is that light's within 2 %

#### Scenario: A fitted body's RAF decodes [raf_known_camera_decodes]

- **WHEN** a synthetic `X-T3` RAF with green, red and blue levels 302, 583 and 584 is decoded with `decode_raw_source`
- **THEN** it decodes, and its as-shot white balance equals `as_shot_transform` of its colour tags and lies between 2000 K and 12000 K

#### Scenario: A fitted SuperCCD body's RAF decodes upright [raf_superccd_decodes]

- **WHEN** a synthetic SuperCCD word-section RAF named after a fitted SuperCCD body, with `0x2FF0` levels green 80, red 167, green 80, blue 119, is decoded with `decode_raw_source`
- **THEN** it decodes to the rotated size at an as-shot temperature between 2000 K and 12000 K

#### Scenario: Real Fujifilm files take colour [raf_colour_corpus]

- **WHEN** `PICTURA_RAW_CORPUS` names a directory of user-supplied `.RAF` files
- **THEN** each readable file from a table body decodes with `decode_raw_source` at an as-shot temperature between 2000 K and 12000 K

#### Scenario: The Fujifilm fits are reproducible [raf_jpeg_fits_generated]

- **WHEN** `scripts/fit-camera-jpeg-matrices.py` is run on the RAF samples `camera-jpeg-fits.json` names, then `scripts/gen-camera-matrices.py`
- **THEN** both outputs are rewritten byte for byte

#### Scenario: Fujifilm renders follow the camera's JPEG [raf_render_matches_camera]

- **WHEN** each fitted body's Provia sample is opened through File ▸ Open at its as-shot white balance and compared beside its embedded camera JPEG
- **THEN** its colours follow the camera's rendering, apart from tone and lens corrections the open does not apply

#### Scenario: Presets take LibRaw's white-balance correction [raf_preset_correction]

- **WHEN** `scripts/fit-camera-jpeg-matrices.py --self-check` scales red 167 and blue 119 for the FinePix S5000, FinePixS2Pro, DBP for GX680, FinePix S5500 and X-S20
- **THEN** it gives 150 and 105 for the first two, 127 and 102 for the DBP, and 167 and 119 for the others
