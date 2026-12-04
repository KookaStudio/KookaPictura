# Design

## Context

The PDF writer already uses `jpeg2k` and writes raw codestreams. Raster import probes headers before decode and applies an allocation budget; Save As uses a central format catalog and a transactional writer.

## Goals / Non-Goals

**Goals:** Use the existing library for plugin-independent JP2 and J2K, and retain the PDF path.

**Non-Goals:** High-bit-depth, subsampled, signed, indexed, ICC-managed, CMYK, and multi-image JPEG 2000, nonzero image/component origins and tiles whose nominal area exceeds the import budget are outside this first supported subset.

## Decisions

Use `DecodeParameters::strict(true)` and `DecodeLimits` for maximum width, height, tile area, metadata and dominant component/tile allocation before library allocations; parse the bounded JP2 box and codestream SIZ geometry and check the RGBA budget before decoding, then check actual output again. Set the library component limit to four times the RGBA budget for i32 planes. A zero budget is refused because the library interprets a zero limit as unlimited or default. Validate component geometry, precision, color interpretation, data lengths, and actual output size before producing RGBA. A JP2 declares its color and alpha; raw one- and three-component codestreams are interpreted as grayscale and RGB. Reject ambiguous raw alpha. Save JP2 with declared alpha and raw J2K as RGB flattened over white. Use reversible compression and select the container through the existing format catalog and suffix fallback. Route both through the existing atomic save mechanism; retain the existing PDF encoder untouched. This avoids an additional dependency or reliance on an optional Qt plugin.

## Risks / Trade-offs

- Untrusted compressed input may declare excessive allocations → configure library limits and enforce the existing budget before and after decoding.
- Codec interoperability and malformed stream handling need independent fixtures → add external fixtures and refusal cases; do not infer parity from round trips alone.
- Raw codestreams lack color declarations → only one and three components are interpreted, and transparency is flattened for output.
