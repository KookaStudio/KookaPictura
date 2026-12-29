# Proposal: compress-native-brush-tips

## Why

The current brush library has a 128 MB limit and stores tip pixels raw. Two
ordinary Photoshop brush files of 20 large tips each exceed it, so the second
import fails with "Cannot encode preset", which names neither cause nor remedy.

## What Changes

- Native sets store sampled brush tips as zlib streams. Sets with raw tips still
  load, and their tips are compressed the next time the library is saved.
- One library may hold 512 MB of inflated tip pixels.
- A library that is still too large says it is full and what to do.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `codec/preset-libraries`: storage of sampled brush tips.

## Impact

`pictura-codec` and the preset store message. No new dependency: `flate2` is
already used. Older builds reject a set saved with the new payload tag.
