# Design

## Context

The import probe and PICT path provide the budget and Qt-free routing pattern; save has a raster path and a separate streaming path. The historical ZSoft reference is available at https://www.neperos.com/article/rntibjd550e697a4; KDE's independent implementation is at https://codebrowser.dev/kde/kimageformats/src/imageformats/pcx.cpp.html. The requested moon-soft copy returned HTTP 403.

## Goals / Non-Goals

**Goals:** Cover standard historical PCX layouts without trusting unbounded input. Characterize palette and bit-plane interpretation with independent fixtures, not self-round-trips alone.

**Non-Goals:** Infer vendor-specific alpha from an unmarked fourth 8-bit plane. Preserve a file's original layout after image editing where the document model has normalized the pixels.

## Decisions

Decode one complete padded scanline at a time: ZSoft permits a run to cross a plane boundary but specifies a scanline break. Check dimensions and combined output, index and scanline allocations against `ImageBudget`. For indexed geometry each plane contributes successive low-to-high sample groups; explicit palettes win and version-based defaults handle palette-free legacy files. The retained PCX indices and palette, or grayscale samples, populate the document's source state on Open; Place remains a normalized raster. Before reusing retained indices the writer verifies that they still expand to the current composite. The writer selects lossless packed monochrome, a matching CGA palette, 16-color indexed or VGA indexed output; grayscale and RGB retain their natural layouts. Width is limited by the actual padded row stride. The 8-bit four-plane extension is refused because no reliable discriminator separates vendor alpha and intensity conventions. The writer uses the existing atomic whole-image path rather than claiming streaming support.

The plane-group rule and palette precedence are implementation compatibility choices within the approved scope. The supplied ZSoft reference does not independently establish every multi-bit planar permutation, and independent readers disagree on grayscale-flag precedence. Asymmetric hand-characterized cases cover the selected behavior; they do not establish parity with every historical producer.

## Risks / Trade-offs

- [Palette and plane conventions vary by producer] → Include independent fixture expectations for CGA, EGA, palette-free and VGA cases; document any remaining ambiguity.
- [A decoder and encoder can share an error] → Test against hand-checked bytes and an independent implementation, including writer output.
- [Extra formats can exceed image limits] → Check all lengths and fail before allocation; test malformed packets, palette and stride.
