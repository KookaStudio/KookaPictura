# Proposal

## Why

Opening a coated CMYK PSD and placing the same file in a coated document produce different reds (#1978). The embedded reader uses historical conversion settings and the renderer separates already decoded colour again.

## What Changes

Use the application's undithered CMYK decode for CMYK sources in CMYK documents. Reuse matching source colours and their original plate encodings. Continue mapping between distinct profiles.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `document/placed-cmyk-gamut` specifies when a placed source already carries the destination colour.

## Impact

Affects native PSD/PSB placement, replacement, rendering, preview and save hints in pictura-render. No new dependencies or format changes.
