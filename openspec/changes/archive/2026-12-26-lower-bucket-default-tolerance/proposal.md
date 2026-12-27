## Why

At the default Tolerance of 32, a Paint Bucket click inside a closed outline
whose colour is close to the background fills the outline and the whole canvas
(#2039). In the reported picture the two colours differ by at most 23 levels.

## What Changes

- The Paint Bucket's default Tolerance becomes 16 instead of 32.
- The matching rule, the 0-255 range, and the Magic Wand and Magic Eraser
  defaults do not change.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `tools/paint-bucket-tool`: states the default Tolerance.

## Impact

`BucketOptions` in `tool_options.h`, its test, and the default in two `docs/`
tables. Tool options already saved by a user keep their Tolerance.
