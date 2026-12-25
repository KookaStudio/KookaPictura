# Design

## Context

The canvas owns zoom, offsets and preview presentation. The dialog owns tool selection and keyboard shortcuts.

## Decisions

Use the panel and recessed theme tokens for the dialog and canvas surround. Show the ruler as disabled so active tools retain their IDs. Keep zoom in canvas coordinates and follow Adaptive Wide Angle's fractional levels. Fit in View caps at actual size while Fit on Screen can enlarge. Keep each preview turn bounded while scheduling more work promptly.

## Risks

Enter in the percentage field must commit zoom without accepting the dialog. Preview work must yield between batches and retain cancellation and stale-frame checks.
