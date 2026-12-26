## Context

The three Layers test units define widget members. The widget and two menu files also define test helpers. Qt Test and the packaged self-test use the same widget instances.

## Goals / Non-Goals

Separate test declarations and preserve existing assertions. Other panels, delegate refactoring and self-test migration remain separate work.

## Decisions

- A friend `LayersPanelTestAccess` borrows the live widget for each call. [Qt object identity](https://doc.qt.io/qt-6/qobject.html#no-copy-constructor-or-assignment-operator) rules out copying. Subclass casts would be invalid for ordinary LayersPanel instances.
- Declare hooks once in `layers_panel_test_access.h`. Keep the implementation in the shell's explicit source list because the packaged self-test still requires it. [CMake target sources](https://cmake.org/cmake/help/latest/command/target_sources.html) documents source ownership. Gating on BUILD_TESTING would leave unresolved calls.
- The existing Rust build configuration suite can check the header directly without requiring a new lint tool.

## Risks / Trade-offs

Other widgets share hook names. Migrate calls by receiver and preserve menu dispatch, Qt event targets and model roles. Friend access still requires care with lifetimes, so tests use temporary accessors and retain ownership of their existing fixtures.
