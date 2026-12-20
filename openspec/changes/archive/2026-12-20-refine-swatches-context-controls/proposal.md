## Why

Swatches needs the same footer icon assets as Layers and direct access to library operations from the swatch and group context menus.

## What changes

- Use the existing Layers catalogue icons for New Group, New, and Delete.
- Show shared library commands in both item context menus, followed by item-specific rename and delete and the two creation commands.
- Preserve a multi-selection when opening a context menu on one of its members. An item outside the selection becomes the sole target.

## Capabilities

- Extend `ui/color-swatches-panel` with footer icon and context-target requirements.

## Impact

Swatches panel controls, Qt regression coverage, and the Swatches panel spec.
