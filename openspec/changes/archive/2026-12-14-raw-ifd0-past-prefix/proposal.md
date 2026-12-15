# Proposal

## Why

`raw_sniff_path` reads only the first 256 KiB and passes it to
`pictura_codec::sniff_raw_prefix`. A TIFF-based raw whose IFD0 lies after its
pixel data — a DNG written pixels-first, for example — never reaches the raw
open: the prefix does not hold IFD0's entry table, the sniff misses, the file
falls through to the raster route, and the open fails without the Pictura Raw
dialog (#1815).

## What Changes

- Add codec helpers: one reports IFD0's offset when a TIFF or BigTIFF header
  points at or past the end of the prefix; the other names a DNG, NEF or ARW
  from that header plus the IFD0 bytes read at the offset, using IFD0's entry
  table and its `Make` value.
- `raw_sniff_path` seeks to IFD0 and retries the sniff when the prefix does
  not reach it, covering DNG, NEF and ARW. Signature-only containers (CR2,
  CR3, ORF, RW2, RAF) are unchanged.
- Cover the past-prefix DNG in the codec and app tests, and add a Qt open
  test for the routing.

## Capabilities

### Modified Capabilities

- `codec/vendor-raw-containers`: sniffing a TIFF raw whose IFD0 lies past the
  sniff prefix.
- `document/raw-open`: raw routing when IFD0 lies past the 256 KiB prefix.

## Impact

`pictura-codec` (TIFF reader, vendor sniff, tests), `pictura-app`
(`raw_sniff_path`, Rust and Qt tests), and the two capability specs. No new
dependency. The silent failure of a file that is neither raw, native, PDF/EPS
nor a decodable raster is a separate, broader change and is deferred.
