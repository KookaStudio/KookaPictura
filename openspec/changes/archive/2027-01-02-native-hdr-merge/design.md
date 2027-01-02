## Context

[Adobe’s merge guidance](https://helpx.adobe.com/photoshop/desktop/adjust-color/hdr-and-channel-manipulation/merge-photos-into-an-hdr-image.html) treats the 32-bit white point as a display adjustment. [Qt TIFF decoding](https://codebrowser.dev/qt6/qtimageformats/src/plugins/imageformats/tiff/qtiffhandler.cpp.html) exposes native high-depth formats.

## Goals / Non-Goals

Preserve native precision and selected display exposure through acceptance and reopen. Keep Pictura's approximate response model and private preview resource.

## Decisions

Retain the byte path and decode deep files to normalized floats with Qt. Apply inverse sRGB and fitted response to integer codes. Float TIFF samples already represent linear radiance. Use native values for exposure estimation, registration and fusion. Reserve extra storage before decoding. Reject unsupported native layouts visibly to prevent silent narrowing.

Use the existing document preview exposure resource, where white is 2 raised to minus EV. Install before history creation. Write the RGB float TIFF composite in bands and recover its native channels on open, since an 8-bit composite cannot display the persisted options.

## Risks / Trade-offs

Native Qt TIFF formats depend on plugin availability. RGB float output uses interleaved pixels for Qt interoperability. The existing display proxy still serves thumbnails. No claim of Adobe algorithm parity.
