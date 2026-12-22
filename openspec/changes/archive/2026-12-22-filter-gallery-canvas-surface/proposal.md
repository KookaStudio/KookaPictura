# Proposal

## Why

The Filter Gallery preview pane uses `QPalette::Dark` for its canvas background.
That palette role is mapped to the theme's `border` token, so in Business Class
the empty canvas around the preview turns yellow/gold instead of dark gray.

## What Changes

- **Filter Gallery canvas background.** Paint the preview pane's viewport from
  the active theme's `surface-canvas` token using `QPalette::Window`, so
  Business Class shows dark gray `#1f2125` and every other family follows its
  own workspace canvas colour.
- **Regression test.** Add a Filter Gallery test that applies Business Class,
  opens the dialog, and checks both the viewport palette and rendered corner
  pixel equal the `surface-canvas` token.

## Capabilities

### Modified Capabilities

- `imaging/filter-gallery`: the preview canvas background follows the theme's
  canvas surface token.

## Impact

- `crates/pictura-app/cpp/filter_gallery_dialog.cpp` — preview palette setup.
- `crates/pictura-app/cpp/tests/tst_filter_gallery.cpp` — canvas background
  test.
- No new dependency, preference change, or engine-crate change.
