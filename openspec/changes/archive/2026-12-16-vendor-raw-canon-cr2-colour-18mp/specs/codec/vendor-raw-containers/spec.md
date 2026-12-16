## MODIFIED Requirements

### Requirement: A CR2 is normalized to its active area with camera tags

The active area SHALL come from the Canon maker note tag `0x00E0`, whose
signed 16-bit entries 5 to 8 are its inclusive left, top, right and bottom;
without it the whole plane SHALL be active. The black level SHALL be the
mean of the masked photosites left of the active area, or above it when
there is no left mask, taken separately for each position of the 2 × 2 phase
measured from the active area's corner, and 0 without a mask. The white level
SHALL be `2^precision − 1` of the JPEG frame; the white levels the maker
note's colour data records (`NormalWhiteLevel`, `SpecularWhiteLevel`) SHALL
NOT set it, because Canon files store clipped photosites at the ceiling. Samples SHALL be normalized as
DNG samples are, the CFA SHALL be RGGB at the sensor plane's corner, or
GBRG at the corner of a 5344 × 3516 or 5360 × 3516 plane (Canon's 18 MP
APS-C sensor in the EOS 550D, 600D, 60D and 1200D, and in the EOS 7D, whose
phase sits one row lower, observed against the files' embedded previews), and
reported from the active corner, shifted by the active area's offset,
the default crop SHALL be the whole active area, make, model and orientation
SHALL come from IFD0, and the colour tags SHALL be those of
`codec/camera-matrices`: the camera's fitted matrices when its make and model
are in the table, and the as-shot neutral from the maker note's colour data.

#### Scenario: Masked border black [cr2_levels]

- **WHEN** a 12-bit CR2 has an active area at left 8 and top 4 and a masked border with a different level at each 2 × 2 position
- **THEN** the plane has the active size and each sample equals its value normalized by its position's black and the 12-bit white

#### Scenario: Camera tags and the demosaic [cr2_tags]

- **WHEN** a CR2 carries make, model and orientation 6, with a model not in the matrix table and no colour data
- **THEN** they are reported, the CFA is RGGB for an even active corner and shifted for an odd one, the default crop is the active area, the colour tags are empty, and the demosaic accepts the image

#### Scenario: The 18 MP sensor's phase [cr2_18mp_phase]

- **WHEN** a synthetic CR2 has a 5344 × 3516 sensor plane with an active area at left 152 and top 56, another at left 153 and top 56, and another has a 5360 × 3516 plane with an active area at left 168 and top 56
- **THEN** the first and third report the CFA GBRG and the second BGGR, while a 5280 × 3528 plane with an active area at left 84 and top 64 reports RGGB

#### Scenario: Hostile files [cr2_hostile]

- **WHEN** a CR2 is cut at every length, has slices that do not add up to the plane width, an active area outside the plane, or a frame beyond the image budget
- **THEN** reading fails with an error and never panics

#### Scenario: Real camera files [cr2_corpus]

- **WHEN** `PICTURA_RAW_CORPUS` names a directory holding user-supplied `.CR2` files
- **THEN** each one reads, its samples are not all equal, the two positions reported green have means within 5 % of each other, and, when its IFD0 strip holds a JPEG preview of the plane's orientation, the reported CFA is the one of the four 2 × 2 phases whose log chroma correlates best with the preview's

#### Scenario: Colour-data white levels do not set the white [cr2_white_ceiling]

- **WHEN** a 14-bit CR2 carries version-15 colour data recording a normal white level of 4000 and a specular white level of 4500 below most of its samples
- **THEN** its samples equal those of the same CR2 without colour data, normalized to the 14-bit white
