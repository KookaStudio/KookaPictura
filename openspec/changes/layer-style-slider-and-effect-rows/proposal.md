## Why

A Layer Style slider track press currently page-steps toward the pointer. The Layers panel also collapses repeated styles to one row per effect family, which hides authored instances and their individual controls.

## What Changes

- Seek directly on a Layer Style slider track press and update while held. Keep ordinary handle dragging and the current numeric and preview behavior.
- Show one Layers panel row per stored, supported effect instance in dialog order. Route each row's eye and double-click to that instance.

## Capabilities

### Modified Capabilities

- `ui/layer-style-dialog`
- `ui/layers-panel`

## Impact

Layer Style numeric sliders and the Layers panel's existing Effects group change. The Blend If split handles, layer-wide effects controls, and PSD data layout retain their existing contracts.
