## Decisions

- Use two content columns and a dialog-action footer. Group the source controls, output-mode radios, and presentation controls in standard Pictura widgets.
- Let Qt move source rows within the list. Copy the selected rows for Duplicate, keep the move buttons for keyboard use, and use the visible order for export.
- Checking Add Open Files adds the current open views. Clearing it removes open-view rows, including duplicates. Folder Browse rows are independent.
- Keep the existing PDF stream configuration. Page backgrounds, captions, and per-page metadata require additional rendering inputs. Slideshow looping remains pending.
