# Proposal: slices-overlay-default-off

## Why

Issue #1547 reports a "01" badge in the top-left corner of every new canvas. The
badge belongs to the single auto slice of an unsliced document. `View > Show >
Slices` was on by default, and with `Extras` on the overlay is drawn with every
tool, so each new document showed the badge. The issue asks for the overlay to
be off by default while keeping the setting that turns it back on.

## What Changes

- `View > Show > Slices` defaults to off in the View overlay state, the main
  window and the canvas.
- The session schema moves from 12 to 13. A session stored at schema 12 or
  earlier loads with Show > Slices off once. That migration is needed because
  every earlier session stored `showSlices: true`, the old default. After the
  migration the stored value is honoured.
- The Slice and Slice Select tools still show slices while they are active,
  and `Show > All` still turns Slices on.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `ui/view-menu`: "View overlay state" makes Slices off by default and adds the
  one-time reset of older sessions.
- `tools/slice-tool`: "Slice tool" makes Show > Slices off by default.

## Impact

- `crates/pictura-app/cpp/session.h`, `session.cpp`, `frame.h`,
  `frame_session.cpp`, `image_view.h`: the default and the schema 13 reset.
- `crates/pictura-app/cpp/panels/layers_panel.cpp`: stops downgrading the
  stored schema version when it saves its options.
- `crates/pictura-app/cpp/tests/tst_view_menu.cpp`,
  `tst_session_store.cpp`, `tst_rulers_guides.cpp`: the new default, the
  migration, and a snap test that now turns Slices on itself.
- No new dependencies.
