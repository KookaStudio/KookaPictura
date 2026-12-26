# Proposal

## Why

Issue #702 reports ways a new type size does not take:

- Setting a paragraph layer to a size whose first line is taller than its box renders no glyph. The commit treats that as a failure and silently restores the old layer, dropping the size and any text typed in the session.
- Free Transform scales type through the layer's `TySh` matrix, but the options bar and the Character panel show the stored size, so 36 px text stretched to 147 px still reads 36.
- Reopening text whose box covers most of the canvas leaves the committed text on screen, so a resize shows two copies.

## What Changes

- Text that does not fit its box or path at all commits as a type layer with no ink. It keeps its text, size and box, and shows again when the box grows or the size shrinks.
- The size fields show and set the size as it measures on the canvas: the stored size times the height the transform gives a glyph. The Character panel's fixed leading and baseline shift follow the same rule.
- A preview whose damage covers most of the canvas rebuilds the display, so an open edit hides the committed text.
- Leaving a field untouched never stores its rounded value.

## Capabilities

### New Capabilities

- `tools/type-canvas-size` defines the size a user reads and sets on transformed type, and what happens to text too large for its box.

### Modified Capabilities

None.

## Impact

pictura-render type layers, the type bridge, the Type tool, its options bar and the Character panel. Stored type data, the file format, paragraph indents and spacing, saved styles and recorded actions keep the stored values.
