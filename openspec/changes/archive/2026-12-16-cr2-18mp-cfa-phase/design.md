# Design

## The rule

`rggb_from_sensor_corner(area)` becomes `cfa_at_active_corner(area, width,
height)`. RGGB stays at the plane's corner, but a 5344 × 3516 plane adds one
row to the shift. Key on the plane's geometry, not the model name:

- every 18 MP body (550D, 600D, 60D, 7D, 1200D) writes that plane, under many
  market names (Rebel T2i/T3i/T5, Kiss X4/X5/X70);
- no other Canon CR2 sample in the corpus writes 5344 × 3516.

The geometry comes from the plane size the reader already derives (raw IFD
`ImageWidth`/`ImageLength`, else sensor information). The rule is observed,
not taken from any other decoder: each file's embedded JPEG
(IFD0 strip) was compared with half-resolution renders of the four phases,
using the correlation of log chroma (R/G, B/G) at 120 cells wide.

| Body | Plane | Borders | Best phase (correlation) | Runner-up |
|---|---|---|---|---|
| 550D | 5344 × 3516 | 152 / 56 | GBRG +0.98 | GRBG +0.59 |
| 600D | 5344 × 3516 | 152 / 56 | GBRG +0.94 | GRBG +0.46 |
| Rebel T3i | 5344 × 3516 | 152 / 56 | GBRG +0.58 | RGGB −0.00 |
| 60D | 5344 × 3516 | 152 / 56 | GBRG +0.92 | RGGB −0.16 |
| 1200D | 5344 × 3516 | 152 / 56 | GBRG +0.99 | BGGR −0.06 |
| Rebel T5 | 5344 × 3516 | 152 / 56 | GBRG +0.55 | RGGB +0.05 |
| 1100D | 4352 × 2874 | 72 / 23 | GBRG +0.88 (already reported) | GRBG +0.13 |
| 650D | 5280 × 3528 | 84 / 64 | RGGB +0.56 (already reported) | BGGR −0.23 |
| 760D | 6096 × 4056 | 84 / 46 | RGGB +0.92 (already reported) | BGGR +0.67 |

Green means alone separate the diagonals but not R from B: WB-scaled means
favoured GRBG on two of the six bodies. That is why the corpus test uses the
preview.

## Corpus preview check

For each corpus CR2, the test reads IFD0's `StripOffsets`/`StripByteCounts`
(the full-size preview JPEG) and decodes it with `image`. It reduces the
active plane to four quarter planes, box-averages each and the gamma-2.2
linearized preview onto a 120-cell grid, and scores the four phases. The
reported phase must score highest. A preview whose aspect is transposed
relative to the plane (a rotated preview) skips the check with a note,
because the score assumes the same framing.

## Colour

Of the 18 MP bodies, only the 600D has rawtoaces sensitivities. Its row
returns with the rawtoaces aliases (EOS Rebel T3i, Kiss X5). The others keep
refusing as unsupported camera colour until #1865.
