# Proposal

## Why

The Clone Source controls work, but their scroll background, oversized numbered source buttons and symbol-based controls do not read as a cohesive Pictura dock. A compact, accessible layout will make the existing controls easier to use in a narrow panel.

## What Changes

- Give the panel, scroll viewport and content the shared dock surface across themes.
- Present five compact, accessible source icon buttons with visible slot identities and theme-tinted transform icons, with clear checked and keyboard focus states.
- Group offset, scale, link and flip, angle and reset, disabled frame controls, and overlay controls in a responsive dock layout.
- Preserve existing slot, transform, frame and overlay behavior; cover surface, accessibility, narrow layout and wiring with focused Qt tests.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/clone-source-panel`: Add presentation, accessibility and responsive-layout requirements for the existing controls.

## Impact

The Qt Clone Source panel, theme styling, icon resources and `tst_clone_source_overlay` are affected. New icon assets, if needed, require provenance and resource registration. No engine, persistence or dependency changes are planned.
