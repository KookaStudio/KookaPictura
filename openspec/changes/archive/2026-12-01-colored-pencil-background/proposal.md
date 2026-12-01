# Proposal

## Why

Colored Pencil's engine accepts a paper color, but the application always builds it with white. The visible result therefore ignores the current background color and cannot preserve that color for reproducible replay.

## What Changes

- Capture the current application background swatch for a new Colored Pencil application, including Filter Gallery and Smart Filter paths, and use it consistently for preview and commit.
- Preserve the captured color in saved and replayed filter parameters; retain white for legacy parameters without color.
- Keep the existing controls and default slider values; do not introduce a color swatch or alter the kernel.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `imaging/filter-app-ui`: replace Colored Pencil's white placeholder with the captured background color and specify consistent application and replay.

## Impact

The filter catalogue parameter mapping, application filter entry points, asynchronous jobs, gallery and Smart Filter serialization/replay need coordination. Existing four-slot parameters and other Artistic filters remain compatible. No new dependency is expected.
