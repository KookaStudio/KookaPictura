## Context

The host now owns splitter changes and workspace application. A group can
temporarily live inside a flyout even while its logical parent stays docked.

## Goals / Non-Goals

Exercise state without an event loop. Preserve drag precedence, overlay
ownership, footer handling, hidden tabs and legacy flat sessions.

## Decisions

Use Qt Core value types and plain C++ records. Keep stable identities through
reparenting. The adapter supplies measured rectangles and applies model
decisions to actual widgets. Store logical order so the same session also
works under a mirrored splitter.

[Qt Test](https://doc.qt.io/qt-6/qtest.html#QTEST_APPLESS_MAIN) documents the
applicationless entry point. [Qt splitter](https://doc.qt.io/qt-6/qsplitter.html#insertWidget)
describes the insertion and move semantics the adapter must follow.

## Risks / Trade-offs

Temporary flyout expansion must not overwrite saved collapse state. Defer
geometry sampling until layout is available and preserve pending heights.
Keep Qt integration tests for rendering, real gestures and workspace wiring.
