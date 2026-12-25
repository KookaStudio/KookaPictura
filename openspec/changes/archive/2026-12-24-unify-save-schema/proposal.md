# Proposal

## Why

Qt and Rust interpret the same save values differently (#1850). The shell also repeats codec facts that can drift as formats are added.

## What Changes

- Share a typed Rust schema for dialog values, validation and one-shot JPEG 2000 controls.
- Preserve saved session keys and legacy TIFF migration.
- Populate Qt rows from codec facts and retain local translations.

## Capabilities

### New Capabilities

### Modified Capabilities

- `interop/save-format-options` gains consistent bounds across restored and submitted settings, transient controls and codec-derived rows.

## Impact

Changes the internal pictura-app export bridge, Qt save coordinator, session adapter and tests. Existing session files, save routes and supported formats remain compatible. No new dependencies.
