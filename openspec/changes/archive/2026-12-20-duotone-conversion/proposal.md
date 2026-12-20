
# Proposal

## Why

Image > Mode > Duotone is disabled, and the engine only reads existing Duotone as grayscale working pixels. #553 adds authoring of a single gray image printed with one to four configurable inks.

## What Changes

- Convert 8-bit Grayscale through Duotone Options and reopen the same options on a supported Duotone document.
- Provide per-ink name, color and transfer curve, display overprints, preview, and version 1 .ADO settings.
- Save the original gray plane and complete settings in mode 8 PSD/PSB. Preserve compatibility for opaque imported settings.
- Write a spot plate for each ink when converting Duotone to Multichannel.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `color/image-mode-conversion` adds creation, editing and separation of Duotone.
- `codec/psd-color-modes` adds .ADO v1 settings and recognized Duotone mode-8 previews.
- `ui/image-mode-menu` adds mode gating, the Options dialog and transactional preview and commit.

## Impact

The Rust codec, render mode operations, Qt mode menu and color dialog bridge are affected. Existing color models, the Color Picker and spot display metadata are reused. Physical print separations, DCS export, Info ink readouts and proprietary ink libraries remain separate. Preview and intermediate interpolation are documented approximations.
