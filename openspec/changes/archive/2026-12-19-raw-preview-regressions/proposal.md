# Proposal

## Why

Camera Raw geometry and local gestures can change position between preview and commit, and reopening a committed Smart Filter can apply its geometry again. DNG preview refresh can leave stale primary JPEGs at smaller sizes.

## What Changes

- Make Straighten follow the angle of a drawn reference line.
- Compose a second crop with the crop shown in the preview.
- Keep local adjustments aligned with the geometry used by the preview.
- Consume document geometry when applying it and keep the Smart Filter's pixel settings editable.
- Refresh primary JPEG variants while preserving alternate renderings, auxiliary images, and raw data.

## Capabilities

### Modified Capabilities

- `ui/pictura-raw-dialog` specifies gesture coordinates and geometry commit behavior.
- `codec/dng-metadata-update` specifies refresh of primary JPEG size variants.

## Impact

Pictura Raw preview gestures, document apply, Smart Filter settings, and the DNG update codec.
