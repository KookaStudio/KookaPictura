# Proposal

## Why

Issue #551 tracks TOOL-27. The toolbox allows Blur, Sharpen and Smudge on HDR images, yet the bridge and engine refuse their strokes. [Adobe's HDR tool list](https://helpx.adobe.com/photoshop/desktop/adjust-color/hdr-and-channel-manipulation/features-that-support-32-bpc-hdr-images.html) and docs/03-tools/smudge-blur-sharpen.md support these tools.

## What Changes

Enable the three tools at 16 and 32 bpc for direct and recorded strokes. Preserve native precision, signed HDR colour and cancellation.

## Capabilities

### New Capabilities

- `tools/deep-retouch` covers high-depth focus and smudge strokes.

### Modified Capabilities

None. The operation availability contract already enables these tools.

## Impact

The Rust paint engine, Qt bridge, mode availability tests and coverage trackers change. No new dependencies.
