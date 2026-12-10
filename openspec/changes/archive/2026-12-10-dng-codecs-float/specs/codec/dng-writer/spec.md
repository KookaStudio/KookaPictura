## ADDED Requirements

### Requirement: The image encoding is chosen per write

`DngWrite.encoding` SHALL choose how the full-resolution tiles are stored:

- `LosslessJpeg`, the default: as before.
- `Deflate`: compression 8, 16-bit samples, predictor 34892 for a mosaic and
  2 for a linear image.
- `PackBits`: compression 32773, 16-bit samples, with each tile row packed
  on its own.
- `Float16` and `Float32`: compression 8, `SampleFormat` 3, each sample
  `v / 65535` as an IEEE half or single, predictor 34894 for a mosaic and 3
  for a linear image, with `WhiteLevel` 1.
- `LossyJpeg`: a linear image only. Compression 34892, 8-bit samples
  `round(255 · (v / 65535)^(1/2.2))` in baseline JPEG tiles at quality 90,
  with a 256-entry `LinearizationTable` `round(65535 · (i / 255)^2.2)`.

Tiles SHALL stay 256 × 256. Every encoding except `LosslessJpeg` SHALL fail
with `PsdError::Invalid` below Camera Raw 6.6 (DNG 1.4). `LossyJpeg` SHALL
fail with `PsdError::Invalid` for a mosaic, and so SHALL any mosaic whose
pattern has a reduction.

#### Scenario: Exact encodings round-trip [dng_write_encodings]

- **WHEN** a 300 × 270 noise mosaic and a 37 × 21 noise camera RGB are each written with `Deflate`, `PackBits` and `Float32`, and read back
- **THEN** each read equals the written samples, and the image IFD carries the table's compression, predictor and `SampleFormat`

#### Scenario: Half floats round-trip within half precision [dng_write_float16]

- **WHEN** the mosaic is written with `Float16` and read with `read_dng`
- **THEN** every sample is within `65535 · 2⁻¹¹` of the written one

#### Scenario: Lossy linear DNG [dng_write_lossy]

- **WHEN** a 300 × 200 smooth camera RGB is written with `LossyJpeg` and read with `read_linear_dng`
- **THEN** the IFD has compression 34892, 8 bits, and a 256-entry `LinearizationTable`, and the mean absolute difference from the source is below 1 % of full scale

#### Scenario: Refused combinations [dng_write_encoding_refuses]

- **WHEN** `Deflate` is written at Camera Raw 5.4, `LossyJpeg` is written for a mosaic, and a mosaic whose pattern has a reduction is written
- **THEN** each write fails with `Invalid`

#### Scenario: Reference decoders read the new encodings [dng_write_encodings_reference]

- **WHEN** 300 × 270 mosaics are written with `Deflate`, `PackBits` and `Float32`, and a 300 × 270 linear image with `LossyJpeg`
- **THEN** LibRaw (through `rawpy`) opens the `Float32` and `LossyJpeg` files at 300 × 270. LibRaw implements neither integer deflate nor PackBits DNGs, so an independent Python decode (zlib, a PackBits unpacker, predictor 34892) of the `Deflate` and `PackBits` tiles sums to the written samples. The test skips when `rawpy` is absent
