# Proposal

## Why

Image Processor is a disabled command, so users cannot convert PSD, JPEG and supported Camera Raw inputs to multiple formats in one operation. The existing Raw settings and develop paths allow the first Raw file’s accepted settings to be reused in a run (#619).

## What Changes

- Add the Image Processor dialog and a shared per-input pipeline for PSD/JPEG/Raw folder and open-document sources, producing selected JPEG, PSD and TIFF outputs.
- Support the documented format options, resize to fit, sRGB conversion, copyright, ICC embedding, optional action, and settings save/load for this scope.
- Convert supported RGB output copies to 8-bit for JPEG while preserving source depth in PSD and TIFF; report unsupported modes explicitly. Protect destinations with atomic no-clobber publication.
- Process supported Camera Raw inputs using their existing settings, or reuse the first Raw image’s accepted settings when requested; refuse unsupported Raw formats and settings explicitly. Report #619 as partial until all remaining commands are covered.

## Capabilities

### New Capabilities

- `interop/image-processor-ordinary`: Image Processor controls and processing of PSD and JPEG inputs.

### Modified Capabilities

None.

## Impact

The app's command routing, Qt dialog and asynchronous runner, action playback, document resizing, colour conversion, metadata and save paths are affected. Existing codec and rendering facilities are reused; no new dependencies are proposed. Feature tracker updates and archival belong to implementation, not this proposal.
