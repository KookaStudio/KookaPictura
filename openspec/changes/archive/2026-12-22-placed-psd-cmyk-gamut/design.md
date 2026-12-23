## Context

`layer_source::embedded_source(so)` decoded and cached a smart object's source
from its payload alone; about a dozen render paths (composite, GPU upload,
filtered stacks, effects, transform and rasterize materialization, lens and raw
previews) read it through `render_smart_source`. None saw the host document.

## Decisions

- **Map where the source is decoded.** `embedded_source` and
  `render_smart_source` take the host document. In a CMYK source document the
  decoded buffer is mapped once, before caching, by the same
  `encode_source_mode` call Image > Mode > CMYK Color uses, without dither. The
  cache key adds the document's image-resource plane ident, so assigning or
  converting a profile misses the cache; RGB, Grayscale, Lab and other modes
  keep the old key and pixels.
- **Embedded bytes keep the source colour.** Raster placement drops its
  pre-mapping; otherwise the render would map it twice. One rule for every
  smart object is simpler than marking pre-mapped payloads. The cost: #1963
  placements saved earlier today drift one round trip once.
- **Record at place time.** `record_placed_cmyk(doc, rgba)` replaces
  `placed_rgba_in_document_mode`: it encodes the placed colours and records the
  (shown, CMYK) pairs without changing them. A native placement and Replace
  Contents record the decoded source's colours the same way. Mode > CMYK of a
  document that already has smart objects records nothing; its save re-encodes
  the shown colour as before.
- **Grayscale and two-channel sources** expand to RGB before mapping, so the
  mapped buffer is always four-channel RGBA.

## Risks

- A CMYK document's first render of each smart source pays one profile parse
  and one transform; the result is cached under the source budget.
