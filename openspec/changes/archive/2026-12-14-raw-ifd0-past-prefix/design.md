# Design

## Context

`raw_sniff_path` (`crates/pictura-app/src/cxxqt_object/open_jobs/raw_open/imp.rs`)
reads `SNIFF_BYTES` (256 KiB) and calls `pictura_codec::sniff_raw_prefix`.
That function parses the TIFF header and reads IFD0's entry table at the
offset the header names. When IFD0 sits after the pixel data, the table is
past the prefix and the sniff returns false. The open coordinator then routes
the file to the raster import, which cannot decode it.

CR2, CR3, ORF, RW2 and RAF are named from leading signature bytes, so they are
unaffected. DNG, NEF and ARW need IFD0: DNG by its `DNGVersion` tag, NEF and
ARW by `Make` (NEF also by `SubIFDs`).

## Goals / Non-Goals

**Goals**

- Route a DNG, NEF or ARW whose IFD0 lies past the 256 KiB prefix to the raw
  open, without reading the bytes between the prefix and IFD0.
- Keep `sniff_raw_prefix` semantics unchanged: it still answers only when the
  prefix holds IFD0's entry table and `Make` value.
- Bound the extra read.

**Non-Goals**

- Reading the whole file for sniffing.
- Changing the raster fallback or its error reporting.
- Extending signature-only containers, which already work.

## Decisions

### Seek to IFD0, do not read the gap

The app reads the first 256 KiB. If `sniff_raw_prefix` is false and the
header is a TIFF or BigTIFF whose IFD0 offset is at or past the prefix, it
reads up to 64 KiB before and after that offset. The bytes before it cover a
`Make` value that a writer stored just before the table; the bytes after it
cover the table and values stored after it. This avoids loading the pixel data
that precedes IFD0. A larger table is truncated; the tag search then stops at
the window, which is enough for the first entries and for `Make`.

### Codec owns the offset arithmetic

`Tiff` keeps offsets absolute. Add a `base` field (0 for full-file readers)
and a `window` constructor that reads a slice starting at an absolute offset,
subtracting the base in `slice` and in the few direct byte reads. The existing
full-file paths are unchanged because their base is 0.

Two public helpers keep the file I/O in the app:

- `raw_ifd0_past_prefix(prefix) -> Option<u64>` parses the header and returns
  IFD0's offset only when it is at or past the prefix's end.
- `sniff_raw_ifd0(prefix, ifd0_at, ifd0) -> bool` builds a windowed `Tiff`
  from the header and the bytes read at `ifd0_at`, then runs the same
  DNG/NEF/ARW tests as `sniff_raw_prefix`.

### App retry

`raw_sniff_path` keeps its signature and returns false on any I/O or parse
failure. The retry runs only after a failed prefix sniff, so the common path
does no extra I/O.

## Risks / Trade-offs

- The IFD0 window is bounded, so an entry table larger than the window is
  truncated. Real IFD0 tables are far smaller than 64 KiB, and the tags that
  name a raw container are not placed after hundreds of kilobytes of entries.
- A malformed header whose IFD0 offset is huge causes one seek and a short
  read; a failed read is a false sniff, not a crash.
- The `base` field touches the shared TIFF reader. It is inert for every
  existing reader (base 0), and the codec suite covers the TIFF-based raw
  readers.
