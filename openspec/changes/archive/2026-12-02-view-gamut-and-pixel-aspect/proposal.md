# Proposal

## Why

Editors need to find colours a proof profile cannot reproduce and preview artwork for displays that use rectangular pixels. The remaining View work in #503 adds those controls to Pictura's existing canvas.

## What Changes

- Enable Gamut Warning on the canvas using the active proof setup and a configurable warning colour and opacity.
- Assign square, video, or named custom pixel ratios from View. Save the document ratio in PSD and PSB and keep correction independent in each canvas.
- Add View commands to manage the named ratio presets.

## Capabilities

### New Capabilities

- `document/pixel-aspect-ratio` covers document metadata, preset management, and corrected canvas display.

### Modified Capabilities

- `color/proof-setup` adds the canvas gamut warning.

## Impact

The change touches the View command catalogue, canvas geometry, proof display, preferences and PSD/PSB resource handling. It adds no dependencies. New Document, import scaling, Snap To (#305) and HDR Preview Options (#570) are outside this View change.
