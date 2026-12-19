## Why

Mirrored panel tabs need matching drag coordinates. HDR zoom needs the same image anchor in every interface language and should keep the dialog responsive when full-resolution toning is required.

## What Changes

- Match panel tab drop targets and indicators to the visual tab order.
- Preserve the image point under the HDR zoom pointer in right-to-left layouts.
- Render HDR previews off the GUI thread, retain the previous image during rendering, and publish the latest requested preview.

## Capabilities

### Modified Capabilities

- `ui/rtl-interface-layout` defines mirrored panel tab drops.
- `imaging/hdr-merge` defines zoom anchoring in right-to-left layouts and responsive preview updates.

## Impact

Affects Qt panel tab drag geometry, the HDR preview dialog, and the HDR bridge. Uses the existing Qt thread pool and future watcher.
