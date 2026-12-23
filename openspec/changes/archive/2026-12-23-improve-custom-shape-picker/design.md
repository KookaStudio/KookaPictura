## Design

Keep the toolbar preview, dropdown, and native theme. Present the current preset store in collapsible Built-in Shapes and Custom Shapes sections. Add a resize grip and a shared gear menu. Show names in text and list modes, and switch between two icon sizes in thumbnail and list modes.

Use preset IDs for picker selection and library actions. Feed the chosen preset bytes back to the existing ShapeOptions model. Preserve the active preset across view changes and store updates while it still exists. Keep Defined Size for presets with verified dimensions. Select the first available preset when the active preset is removed.

Reuse the shared import and native export paths. Append the existing defaults through the preset store. Export only the selected rows when requested and use normal overwrite confirmation for the native output extension.
