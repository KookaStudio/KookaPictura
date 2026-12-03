## Why

JPEG 2000 export stretches a fixed sample at every zoom and only exposes a fixed lossless setting and profile choice.

## What Changes

- Display the appropriate document pyramid level over the visible region with interactive zoom and panning.
- Offer lossless and lossy compression, quality, target size, wavelet, tiles, packet progression, and supported JP2 inclusion settings.
- Keep the preview explicitly labelled as a source preview.

## Capabilities

### Modified Capabilities

- `interop/jpeg-2000-file-io`

## Impact

JPEG 2000 Save As and Save a Copy, their packaged Qt dialog, and JP2/J2K encoding.
