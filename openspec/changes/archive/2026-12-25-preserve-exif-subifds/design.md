# Design

## Context

The existing GPS projection and PSD resource writer already handle raw Exif. JPEG import ignores APP1 when collecting resources. TIFF export filters offsets because they point into the source file.

## Goals / Non-Goals

Preserve GPS and Interoperability data through ordinary saves. Leave UI and explicit stripping policies unchanged.

## Decisions

Follow [Exif 2.2 §4.6.3](https://exiv2.org/Exif2-2.PDF#page=21) and [CIPA DC-008 §4.6](https://www.carlseibert.com/wp-content/uploads/2021/02/Exif_standard_2019_DC-008-Translation-2019-E.pdf#page=30). Follow single LONG offsets relative to the TIFF header from IFD0 to GPS (0x8825) and Exif (0x8769), then from Exif to Interoperability (0xA005). Keep Interoperability tags separate because their IDs overlap GPS.

Preserve clean JPEG TIFF payloads in place. Apply orientation once at File Open and normalize the stored orientation. Rebuild packets with linked thumbnails or source image properties to remove the original preview pixels and stale dimensions, resolution and color space. Drop MakerNote when moving directories because offsets may be TIFF-relative. For oversized JPEG APP1, retry without bulky notes and skip EXIF if it still exceeds the segment limit. For TIFF, write children before parents in destination byte order. Reuse this relocation for compact TIFF import, selecting camera fields without copying strips or the raster. Preserve unknown supported child values from the original entries because GPS display coordinates lose precision.

## Risks / Trade-offs

Bound indirect copies by the source size and traverse only the fixed edges. Ignore malformed children without dropping siblings. Retaining location on ordinary saves makes regression coverage for deliberate camera filtering important.
