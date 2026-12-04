# Proposal

## Why

Standalone JPEG 2000 currently narrows every file to 8-bit RGB and refuses indexed and ICC-tagged JP2. This loses the native samples, palette and colour identity required by #1508.

## What Changes

- Import and losslessly save unsigned 8/16-bit Gray and RGB, including straight JP2 alpha and white-matted raw J2K output, through normal and headless workflows.
- Interpret and preserve JP2 indexed palettes, per-entry alpha, original indices and matching Gray/RGB ICC profiles; embed selected profiles on JP2 save.
- Validate palette/channel mappings, depth, resource limits, brands and malformed input; retain atomic saves and PDF JPEG 2000 behavior.
- Accept JP2 content under the matrix's suffix aliases without treating actual JPX/JPM Part 2/6 as Part 1 JP2. Record the unconfirmed CS6 quality slider separately from lossless encoding.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `interop/jpeg-2000-file-io`: Native depth and colour, indexed palette/alpha, profiles and container distinctions.

## Impact

`pictura-codec`, `pictura-core` source metadata, native document construction and app open/save routes use the existing `jpeg2k` and colour libraries. New independent fixtures and tests cover native values and the normal application workflow. No new dependency is planned.
