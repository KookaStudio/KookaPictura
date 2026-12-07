# Proposal

## Why

Numbered milestone briefs mix historical work instructions with requirements still cited by the active specs. Moving each to the relevant OpenSpec home makes the current contract easier to find and preserves the evidence behind it.

## What Changes

- Move all 50 numbered development briefs into the archives for the changes they describe, preserving their research, measurements, and rationale.
- Put the stable panel menu groups, row order, and submenu relationships in the panel-column spec. Refer to panel-specific capabilities for their specialized menus and enablement rules.
- Record the layer tree path grammar and projection details in the existing Layers panel spec.
- Update repository references to point to a current capability or the historical evidence, depending on what the reference supports.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/panel-column` records the fixed menu inventory that the per-widget menu requirement used to delegate to the development brief.
- `ui/layers-panel` makes the existing layer path grammar and projected row order explicit.

## Impact

Documentation, existing OpenSpec requirements, and explanatory source comments. Application behavior, feature coverage, APIs, and dependencies are unchanged.
