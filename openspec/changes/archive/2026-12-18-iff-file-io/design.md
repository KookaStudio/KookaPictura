# Design

## Context

The CS6 file-format contract lists IFF (ILBM) as an indexed raster with Amiga screen modes. The public EA ILBM specification and the AmigaOS ILBM documentation define the `FORM ILBM` container, the `BMHD`, `CMAP`, `CAMG` and `BODY` chunks, planar bitplane packing, ByteRun1 compression, mask/transparent-color masking, Extra Half-Brite (EHB) and hold-and-modify (HAM). The owner-supplied sample files are 6-bitplane HAM6 with `CAMG` `0x800` and an 8-bitplane indexed image with a 256-entry `CMAP`.

## Goals / Non-Goals

**Goals:** Decode the CS6-baseline ILBM variants safely and deterministically, including the sample files' HAM6/EHB modes; retain plain indexed palette and samples for lossless re-save; write valid indexed ILBM through the normal file workflows.

**Non-Goals:** PBM (`FORM PBM `) files, deep 24/32-bit ILBM, lasso masks, vertical RLE, DEST/SPRT animation semantics, and non-indexed write output. Preserve a source's original HAM encoding after editing; HAM opens as normalized RGB.

## Decisions

Parse the `FORM ILBM` container to its declared length and walk chunks, ignoring unknown chunks. Require `BMHD` and `BODY`; accept `CMAP` (up to 256 entries) and `CAMG`; reject malformed or truncated chunk boundaries. `BMHD` dimensions, planes (1-8), masking (none, mask plane, transparent color; lasso refused) and compression (none, ByteRun1; others refused) are validated against `ImageBudget` before allocation. Row data is `ceil(width/16)*2` bytes per plane, read plane by plane within each scanline; a mask plane follows the color planes. ByteRun1 decodes each row independently and ignores trailing bytes after the last row.

Color resolution: plain indexed images expand `CMAP` entries (missing entries black; missing `CMAP` uses a monochrome or grayscale ramp) and retain indices, palette and count when opaque. `CAMG` bit `0x80` selects EHB (6 planes; indices 32-63 are the first 32 entries shifted right one bit), exposed as a 64-entry palette so a plain indexed write is lossless. `CAMG` bit `0x800` selects HAM6 (6 planes, 16-color palette) or HAM8 (8 planes, 64-color palette): control bits 01 replace blue, 10 replace red, 11 replace green, 00 select the palette index; 4-bit HAM6 components expand as `n * 0x11`, 6-bit HAM8 as `(n << 2) | (n >> 4)`. HAM opens as normalized RGB.

The writer always emits a plain indexed `FORM ILBM` with `BMHD`, `CMAP` and ByteRun1 `BODY`. It preserves a current indexed palette and indices when they still expand to the composite, uses a 256-level grayscale palette for grayscale, and otherwise builds an exact palette when the image has at most 256 colors or an adaptive 256-color palette. Transparency is composited over white; non-sRGB working colors are converted to sRGB and the profile omitted. The writer chooses the smallest 1-8 bitplane layout that covers the used indices and preserved palette entries, compresses every row independently, and refuses dimensions above the 16-bit `BMHD` limits.

## Risks / Trade-offs

- [HAM/EHB mode constants and HAM control order vary in secondary references] -> Pin them with generated EHB/HAM6/HAM8 fixtures and the owner-supplied samples; document the selected convention.
- [RGB quantization is lossy] -> Use an exact palette when possible and disclose quantization, white matte and profile omission before saving.
- [Attacker-controlled dimensions and chunk lengths] -> Validate all lengths, check the budget before allocation, and refuse malformed input without panicking.
