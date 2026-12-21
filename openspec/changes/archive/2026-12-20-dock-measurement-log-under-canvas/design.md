## Context

The [Photoshop CS6 Measurement Log reference](https://help.adobe.com/archive/en/photoshop/cs6/photoshop_reference.pdf#page=732) documents the Window menu and Record Measurements workflow. Adobe's [illustrated Measurement Log guide](https://helpx.adobe.com/uk/photoshop/desktop/use-grids-measurement-guides/measure-scale/manage-measurement-logs.html) shows the table below the canvas.

## Decisions

- Use the existing panel tab and flyout container in a vertical splitter with the document area. The existing horizontal splitter still controls the side rails.
- Keep one Measurement Log widget for all entry points. Opening or closing the footer changes visibility while retaining rows and selection.
- Store the requested visibility and footer height as session chrome. Read visibility from legacy side layouts when the footer settings are absent.
