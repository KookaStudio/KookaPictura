## Why

Issue #1849 tracks hundreds of GUI checks linked into the shipped application. Their private exit codes and token stream duplicate Qt Test reporting.

## What Changes

- Move the ordered GUI and editing checks into the offscreen Qt Test driver with named data rows.
- **BREAKING** Retire the corresponding CLI check tokens and failure codes. Keep a small headless startup and composition smoke test.
- Consolidate parsing and validation of smoke captures and lower the legacy budget.

## Capabilities

### New Capabilities

### Modified Capabilities

- `verification/test-reporting` distributes the previous combined capture between the smoke stream and Qt JUnit.

## Impact

Affects the application build, test sources, reporter and guards. No new dependencies or editor features.
