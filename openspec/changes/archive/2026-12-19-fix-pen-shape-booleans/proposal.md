## Why

Pen shape booleans can overwrite a protected shape and silently drop a valid
empty result.

## What Changes

- Recheck eligibility before replacing the target and preserve pre-publication
  geometry when the operation is refused.
- Commit empty shape results as undoable geometry that stays empty after PSD
  save and reopen.

## Capabilities

- `tools/pen-tool` covers protected targets and empty shape results.

## Impact

Pen, Freeform Pen and Magnetic shape publication share the commit path. The
vector mask codec and renderer recognize an explicit unfilled mask.
