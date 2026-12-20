## Context

Adobe documents [Swatches panel controls](https://helpx.adobe.com/photoshop/desktop/adjust-color/choose-colors/work-with-the-swatches-panel.html) and [group and file management](https://helpx.adobe.com/photoshop/desktop/adjust-color/choose-colors/manage-color-swatches-and-swatch-libraries.html). The supplied screenshots document the built-in group names, display modes, search and recents, and menu commands.

## Decisions

- Keep PresetStore authoritative so changes propagate to Preset Manager. Store group metadata alongside the existing native payload. Old flat libraries open with their colors at the root.
- Use original Pictura colors for the built-in folders and reuse Pictura's original stock colors for Legacy Swatches.
- Keep display, search visibility and recent color visibility independent of preset data. Search temporarily reveals matching groups without changing their saved disclosure state.
- Export native swatch records. ASE represents group structure and ACO represents the selected colors as a flat sequence.
