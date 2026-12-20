# Design: apply the remaining DNG opcodes (#1814)

Built from the DNG 1.4 specification, chapter 7. Every opcode list is
big-endian: a `u32` count, then per opcode `u32` id, `u32` DNG version,
`u32` flags (bit 0 Optional, bit 1 preview-skippable), `u32` parameter byte
count and the parameters.

## Module layout

`dng/opcodes.rs` becomes `dng/opcodes/`:

- `mod.rs`: the list parser, the `Op` enum, the bounds walk and
  `apply_list`, the `Sample` trait, and the public `DngOpcodes`.
- `values.rs`: per-sample value opcodes: `MapTable`, `MapPolynomial`,
  `DeltaPerRow/Column`, `ScalePerRow/Column` and `GainMap`.
- `bad_pixels.rs`: `FixBadPixelsConstant` and `FixBadPixelsList`.
- `warp.rs`: `WarpRectilinear`, `WarpFisheye` and `FixVignetteRadial`.
- `tests.rs`: unit tests per opcode.

## Samples

One `Sample` trait covers `u16` (lists 2 and 3, and integer list 1) and
`f32` (float list 1). `unit()` maps a sample to the value the opcodes work
in: `v / 65535` for `u16`, and the stored value for `f32`. `from_unit()`
goes back, clipping `u16` to 0–65535. `MapTable` and `MapPolynomial` keep
their 65 536-entry lookups for `u16`. For `f32` they look up
`round(clamp(v, 0, 1) · 65535)`.

## Bounds and TrimBounds

Each list runs over a buffer of fixed size and a current `bounds`
rectangle, which starts as the whole buffer. `TrimBounds` intersects
`bounds` with its rectangle. Every opcode's area is intersected with
`bounds`. Warps, vignette and gain maps normalize on `bounds`, which is how
the DNG SDK's `dng_image::Trim` behaves: the bounds shrink, and the
coordinates are kept.

Pixels are never cropped. The reader carries the bounds from list to list:

- list 1 runs in full-image coordinates;
- list 2 starts at the active area intersected with list 1's bounds, moved
  to the active area's origin;
- list 3 starts where list 2 ended.

List 3's `TrimBounds` are walked at read time, before any pixel work, so
`default_crop` is intersected with list 3's final bounds when `read_dng`
returns. The demosaic changes no geometry, so this holds.

## Opcode math

Each `Area` opcode (`MapTable`, `MapPolynomial`, `GainMap`, `Delta*`,
`Scale*`) starts with `Top, Left, Bottom, Right, Plane, Planes, RowPitch,
ColPitch` (`u32`s) and reaches the samples of planes `Plane` to
`Plane + Planes − 1`, rows `Top` to `Bottom − 1` stepped by `RowPitch` and
columns `Left` to `Right − 1` stepped by `ColPitch`.

- **DeltaPerRow / DeltaPerColumn**: then `Count` and `Count` `f32`s;
  `Count` SHALL be `⌈(Bottom − Top) / RowPitch⌉` (columns:
  `⌈(Right − Left) / ColPitch⌉`). The sample in row `y` gets
  `delta[(y − Top) / RowPitch]` added in unit terms.
- **ScalePerRow / ScalePerColumn**: the same shape; the sample is
  multiplied.
- **GainMap**: then `MapPointsV, MapPointsH` (`u32`),
  `MapSpacingV, MapSpacingH, MapOriginV, MapOriginH` (`f64`),
  `MapPlanes` (`u32`), and `V · H · MapPlanes` `f32` gains in
  `[v][h][plane]` order. A pixel at `(x, y)` has relative coordinates
  `((x + ½ − bounds.left) / bounds.width,
  (y + ½ − bounds.top) / bounds.height)`. Map indices are
  `(rel − origin) / spacing`, clamped to the map, and the gain is the
  bilinear mix of the four points. Plane `p` uses map plane
  `min(p − Plane, MapPlanes − 1)`.
- **FixVignetteRadial**: `k0..k4, cx, cy` (`f64`). Centre
  `c = (bounds.left + cx · bounds.width, bounds.top + cy · bounds.height)`.
  `m` is the largest distance from `c` to a corner of `bounds`. For a pixel
  centre `p`, `r = |p − c| / m`, and every plane is multiplied by
  `1 + k0 r² + k1 r⁴ + k2 r⁶ + k3 r⁸ + k4 r¹⁰`.
- **WarpRectilinear**: `N` (1 or the image's planes), then per plane
  `kr0..kr3, kt0, kt1`, then `cx, cy` (`f64`). For the output pixel centre
  `p`, `d = (p − c) / m`, `r² = d·d`,
  `f = kr0 + kr1 r² + kr2 r⁴ + kr3 r⁶`, and the source is
  `c + m · (f d + t)`, where
  `t = (2 kt0 dx dy + kt1 (r² + 2 dx²), 2 kt1 dx dy + kt0 (r² + 2 dy²))`.
- **WarpFisheye**: `N`, per plane `kr0..kr3`, then `cx, cy`. With
  `r = |d|` and `θ = atan r`, `rs = kr0 θ + kr1 θ³ + kr2 θ⁵ + kr3 θ⁷`, and
  the source is `c + m · (rs / r) d`, or `c` when `r = 0`.

Both warps sample the source bilinearly, clamped to `bounds`, into a new
buffer. `ponytail:` bilinear sampling and pixel-centre conventions are
Pictura's; Adobe's kernels are not published.

- **FixBadPixelsConstant**: `Constant, BayerPhase` (`u32`). A sample equal
  to `Constant` is bad.
- **FixBadPixelsList**: `BayerPhase, BadPointCount, BadRectCount`, then the
  points (`row, col`) and the rectangles (`top, left, bottom, right`).

A bad pixel takes the mean of its good neighbours of the same colour. For a
one-plane buffer, `BayerPhase` gives the colour of `(0, 0)`: 0 red, 1 green
on a red row, 2 green on a blue row, 3 blue. A green pixel's neighbours are
its four diagonals and the four pixels two steps away in a straight line.
A red or blue pixel's neighbours are the eight pixels two steps away
(straight and diagonal). Several planes give a pixel its eight adjacent
pixels in each plane. With no good neighbour, the offsets double, up to 64
pixels away; past that the pixel is kept. Bad pixels are marked first in a
bit mask, so a fix reads only good samples, and the result does not depend
on the order.

## Limits

A list holds at most 256 opcodes and 64 map lookups. `FixBadPixelsList`
holds at most 1 000 000 points and 10 000 rectangles, whose areas within the
bounds add up to at most four times the bounds. `GainMap` holds at
most 1 000 000 points. Counts that disagree with the parameter length, a
zero pitch, a warp with neither 1 nor the image's planes, or a map plane
count of zero fail with `PsdError::Invalid` or `PsdError::Truncated`. A
warp's output copy is charged to `max_alloc_bytes`.

## Reporting

`parse` keeps unknown opcode ids. Without the Optional flag they are named,
`WarpRectilinear2` for id 14 and `opcode N` otherwise, in
`DngOpcodes::skipped`, de-duplicated, in list order. Optional unknown
opcodes are dropped silently.

```rust
pub struct DngOpcodes {
    list3: Vec<u8>,          // raw bytes, validated at read
    list3_bounds: Rect,      // where list 3 starts
    pub skipped: Vec<String>,
}
```

`DngImage` and `LinearDng` gain `opcodes: DngOpcodes` (vendor readers use
`DngOpcodes::default()`), and `RawSource` gains `skipped_opcodes`. The app's
`photo_info` adds a `skipped_opcodes` row (the names joined by `, `). The
Pictura Raw dialog shows a `rawOpcodeWarning` label above the preview when
the row is present, and hides it otherwise.

## Save Image

`DngWrite` gains `opcode_list3: &[u8]`. When the list is not empty and the
pixels are a mosaic, the writer puts it in the image IFD as tag 51022. The app's `read_image`
keeps the source's list 3 for a mosaic save and for the Full Size preview.
When the list is not empty and the compatibility level writes a DNG version
below 1.3, it takes the demosaic branch instead, which applies the list.
