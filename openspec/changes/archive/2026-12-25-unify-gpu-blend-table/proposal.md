# Proposal

## Why

In #1855, the compositor, shader and GPU parity suite each maintain a separate list of blend modes. A missing shader branch can return the source color by default and escape detection on machines without a GPU.

## What Changes

- Define mode IDs, scalar or RGB dispatch and the parity test inventory together. Generate explicit WGSL branches, including Normal.
- Use the same IDs for the shader's Fill comparisons. Keep existing pixel math, PassThrough handling and CPU-only Dissolve.
- Check the compiled-in shader against Rust dispatch without requesting a device. Exercise missing, duplicate, unknown and misplaced branches in negative tests.

## Capabilities

### New Capabilities

- `verification/gpu-blend-dispatch` requires device-free checks of compositor blend dispatch and parity coverage.

### Modified Capabilities

None. The existing GPU compositing tolerance and eligibility rules remain unchanged.

## Impact

Only the optional GPU path in `pictura-render` and its parity suite change. The integration suite needs read-only access to the generated mode list. No new dependencies, build steps or CI jobs are required.
