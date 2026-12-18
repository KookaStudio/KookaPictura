## ADDED Requirements

### Requirement: A CR2 sRAW is decoded to camera RGB as LibRaw decodes it

A CR2 whose raw strip is a lossless JPEG with its first component sampled
2 × 1 (sRAW2) or 2 × 2 (sRAW1, mRAW) and two further 1 × 1 components SHALL be
named a CR2 sRAW by `is_cr2_sraw`, refused by `read_raw` as unsupported (it
has no CFA plane), and read by `read_cr2_sraw` into linear camera RGB, as
LibRaw 0.22.1's `canon_sraw_load_raw` reads it. Each unit of the frame SHALL
hold `h·v` luma samples, then Cb, then Cr; a luma sample other than a row's
first SHALL be predicted from the previous luma sample. Units SHALL fill the
image slice by slice (tag `0xC640`), two columns and `v` rows per unit; the
chroma SHALL be offset by −16384 and interpolated to every pixel by rounded
averages of its neighbours. The image size SHALL be the frame's, swapped when
taller than wide, with LibRaw's fixes: 7200 × 3888 becomes 6480 × 4320, a
height-to-width ratio outside 0.57–0.75 takes the maker note's sensor size and
active area, an EOS 80D's 4032 × 3402 becomes 4536 × 3024 cropped at left 28
and top 8, and widths 3344 and 3872 show 3272 and 3866 columns. YCbCr SHALL
become RGB with LibRaw's formula for the EOS 5D Mark II, 7D, 50D, 1D Mark IV
and 60D (model ID tag `0x0010`; hue offset by firmware tag `0x0007`), and its
other formula for the rest, then be scaled by the colour data's sRAW white
balance (`sraw_mul`) and clipped to 0–32767, and normalized with 16383 as
white. A file whose colour data has no sRAW white balance SHALL be refused.
Make, model, orientation and colour SHALL be those of a full-size CR2 of the
same camera, and the default crop the whole image.

#### Scenario: sRAW2 units and chroma [cr2_sraw2]

- **WHEN** a synthetic 7D sRAW2 CR2 (2 × 1 luma, two slices) is read whose luma ramps and whose chroma is constant
- **THEN** it is named a CR2 sRAW, `read_raw` refuses it as unsupported, and `read_cr2_sraw` returns the frame's size with every pixel equal to the 7D formula applied to its luma and the chroma, scaled by `sraw_mul`

#### Scenario: mRAW rows and interpolation [cr2_sraw1]

- **WHEN** a synthetic sRAW1 CR2 (2 × 2 luma) of a body outside the 7D group carries chroma that differs between neighbouring units
- **THEN** the luma lands at each unit's four pixels, the odd rows and columns take the rounded average chroma of their neighbours (edges copied), and the other formula with the −512 offset applies below the 5D Mark II's model ID

#### Scenario: sRAW geometry [cr2_sraw_geometry]

- **WHEN** a synthetic sRAW CR2's frame is taller than wide, or its ratio is outside 0.57–0.75 with a maker-note sensor size and active area
- **THEN** the image is the swapped size, or the sensor size cropped to the active area

#### Scenario: Refused sRAW files [cr2_sraw_refused]

- **WHEN** a synthetic sRAW CR2 has no sRAW white balance in its colour data, is cut at every length, or declares a frame beyond the image budget
- **THEN** reading fails with an error and never panics

#### Scenario: Real sRAW files [cr2_sraw_corpus]

- **WHEN** `PICTURA_SRAW_CORPUS` names a directory of user-supplied sRAW and mRAW `.CR2` files
- **THEN** each one reads with samples not all equal, and each whose camera has colour develops at its as-shot white balance to blocks whose median chroma difference from its embedded JPEG, at matched luminance, is within the bound the test names
