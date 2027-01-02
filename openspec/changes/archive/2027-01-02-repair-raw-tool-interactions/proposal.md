## Why

Pictura Raw can create a local adjustment but cannot select it again. A neutral brush stroke is effectively lost. The sampler hint and pin disagree, the white balance clamp uses the wrong argument order, and the renderer reverses the advertised gradient direction. These affect everyday edits in #473.

## What Changes

- Correct sampling, white balance and targeted adjustments on the displayed image.
- Make individual retouches and local masks editable. Retain the effects, geometry and stroke order through settings reload.
- Add a long-press comparison menu with split views, keep stacked-first navigation and complete keyboard access without intercepting text entry.
- Keep the existing 3200% manual zoom limit and the current three-step comparison cycle.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/pictura-raw-dialog` covers direct manipulation, local processing, comparison and input.
- `codec/pictura-raw` covers compatible extended local correction records.

## Impact

Changes affect the Raw dialog, its Qt tests, the C++ and Rust tool-state mirrors, Raw settings round trips and CPU adjustment tests. Raw sources retain geometry controls. Filters omit them. No new dependency is planned.
