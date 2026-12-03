# Proposal

## Why

JPEG 2000 is available in PDF export but standalone images cannot be opened or saved through the normal workflows (#1508).

## What Changes

- Open JP2 containers and J2K codestreams within a documented supported pixel subset, with bounded decoding and malformed-input refusal.
- Save a flattened image in either standalone format and expose the formats in the file workflows.
- Cover representative files, round trips, refusal, and the existing PDF JPEG 2000 path; update the format trackers.

## Capabilities

### New Capabilities

- `interop/jpeg-2000-file-io`: Standalone JPEG 2000 import and save.

### Modified Capabilities

- `interop/image-import`: Include JPEG 2000 in the engine-decoded formats.

## Impact

The codec and application import/save paths use the existing `jpeg2k` dependency. The PDF writer remains available. Unsupported JPEG 2000 features are refused rather than silently misinterpreted.
