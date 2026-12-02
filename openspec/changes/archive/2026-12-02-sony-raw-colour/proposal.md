## Why

The ARW reader opens supported Sony mosaics, but RAW develop still requires a camera-specific colour source. Issue #1525 lists 90 models in addition to the Sony spectral rows and aliases already in the table.

## What Changes

- Prefer lawfully reusable, camera-specific measurements. For the remaining bodies, admit documented approximate fits to the camera's embedded JPEG only after validation on a separate capture.
- Record the result for every issue-listed model, including where the published samples, license, decoder or colour evidence leave it uncovered. Keep existing refusals for unsupported colour and encodings.
- Use explicit small batches of local samples with per-file attribution and immutable hashes. Keep RAW samples outside the repository.

## Capabilities

### Modified Capabilities

- `codec/camera-matrices`: qualified Sony colour sources, fit evidence and corpus coverage.
