# Tasks

## 1. Tests

- [x] 1.1 Add the engine tests for the glyph scale and for text too tall for its box.
- [x] 1.2 Add `tst_type_size_scale` for the bar, the Character panel, sessions, and tall commits.

## 2. Implementation

- [x] 2.1 Author an ink-free type layer when no text fits its box or path.
- [x] 2.2 Add the glyph scale and expose it through the type bridge.
- [x] 2.3 Show and set scaled sizes in the Type session, the options bar, and the Character panel.
- [x] 2.4 Keep `tool_type.cpp` under its cap by moving overlay and clipboard helpers out.
- [x] 2.5 Rebuild the display when a preview's damage covers most of the canvas, so an open edit hides the committed text.

## 3. Verification

- [x] 3.1 Build, run the render and type suites, and run the fast gate.
- [x] 3.2 Review ROADMAP.md and PARITY.md, then archive.
