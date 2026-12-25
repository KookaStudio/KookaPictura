## Context

The cxx-qt root holds declarations. Its helper files mix Qt types, layer operations, geometry and pixel conversions. Several bridge methods decode paths that render already validates.

## Goals / Non-Goals

Limit dependencies at call sites and exercise pixel conversions in engine-only tests. Keep the existing algorithms, document semantics, C++ API and test assertions. Leave the unrelated job and I/O submodules in place.

## Decisions

- Use sibling modules with parent-scoped functions and explicit imports. The Rust Reference documents [restricted visibility](https://doc.rust-lang.org/reference/visibility-and-privacy.html) and [named and glob imports](https://doc.rust-lang.org/reference/items/use-declarations.html). A flat re-export would hide dependencies again.
- Place the planar routines in pictura-render. The [Qt QImage format table](https://doc.qt.io/qt-6/qimage.html#Format-enum) distinguishes straight RGBA8888 and premultiplied RGBA8888. Keep conversion math and channel ordering intact, and keep QImage construction in the app.
- Export parse_path directly. Canonical parsing rejects leading zeroes. Share the existing permissive numeric behavior among app consumers that previously used usize parsing. Preserve text-only path edits and leaf lookups that do not validate ancestors.

## Risks / Trade-offs

Moving tests can change module prefixes. Preserve test names and assertions, and run existing bridge tests alongside engine checks for noncanonical paths and partial alpha.
