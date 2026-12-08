# Design

## Sources

Adobe's help page ("Compare edits with Quick Compare") refused automated
access. The behaviour comes from Photoshop 28.0 release coverage (CG Channel,
LooksLikeFilm, Glyn Dewis, PhotoshopRoadmap) and from an owner-supplied
screenshot of the 28.0 interface. That screenshot fixes the toolbox position,
the options-bar content and the floating bar's anatomy. The decisions marked
**owner** came from the issue owner. The rest are our choices where the
sources are silent, and they are not CC parity claims.

- Size change (**owner**): the before image is drawn at its original size,
  anchored at the origin.
- Single View flip: the sources say only that it "switches between before
  and after with one click". We flip on a non-dragging canvas click, and also
  from the "…" menu.
- Enter and Escape end the comparison. This is our choice; the ✓ on the
  options bar suggests a commit-style exit.

## Baseline

`PictureViewRust::replace_document` is the single point where every view
receives a new document: open, new, duplicate, New Document from state,
Calculations' new document, HDR merge, and Load Files into Stack. It stores
`compare_baseline = Some(Baseline::new(doc.clone()))`. Layer planes are
`TiledPlane`s with `Arc`-shared bodies, so the clone copies descriptors only,
and an edit's copy-on-write leaves the baseline's tiles intact. The baseline
is only as heavy as what has been edited since opening, which history already
retains. Clear History therefore cannot drop it: it lives outside `History`.

`Baseline` owns a `TilePyramid` sized to the baseline document. A crop asks the
pyramid; missing tiles are built at once with the existing `tiles::rebuild::
build_keys` (composite source, no mask solo, no merged-file preview, no HDR
options), so the before side uses the same display conversion as the canvas.
ponytail: tiles are built synchronously even for large documents, so the first
compare frame of a huge document can stall while the visible tiles build. The
ceiling is the visible area at the presented level; an async worker is a
follow-up if profiling asks for it.

`tiles/quick_compare.rs` is a plain module that holds the implementation.
The four functions are declared in the existing `color_management` bridge,
next to `hdr_canvas_image`, the canvas's own display crop. A bridge file holds
only declarations, and the bridge-file count has a budget, so there is no new
bridge file:

- `quick_compare_available(view) -> bool`
- `quick_compare_width(view)` / `quick_compare_height(view) -> i32`
- `quick_compare_crop(view, level, x, y, w, h) -> QImage`: premultiplied, null
  when the rect misses the level.

## Canvas

`ImageView` gains a `QuickCompare` member, which is a friend helper
(`image_view_compare.{h,cpp}`). It holds the active flag, the mode, the divider
fraction, the Single View side, the navigation mode (Hand or Zoom), the crop
source, and the floating bar. `image_view.h` is near its 1200-line cap; moving
`WarpedTransformPreview` to its own header (a pure move) makes room for the few
lines that hook the helper in.

- **Paint.** After the base composite and before overlays, `paintBefore` clips
  to the before region in widget space (the half-plane of the divider, or the
  whole canvas in Single View before). The region is mapped through the
  painter's inverse transform, so Rotate View is honoured. Inside the clip it
  fills the transparency tile, then draws the baseline crop for the presented
  level over the visible document rect, scaled into document coordinates.
  After the overlays it draws the divider line, the handle and the labels in
  widget space.
- **Input.** While comparing, `mousePressEvent` hands the press to the helper
  before the tool path. The helper grabs the divider within 6 px of the line;
  otherwise it pans (Hand) or arms a zoom click (Zoom). A press that never
  moves more than 3 px is a click; in Single View it flips the side, in Zoom
  it zooms about the pointer (Alt: out). `mousePressed` / `mouseMoved` /
  `mouseReleased` are never emitted, so no tool sees the input. Space-pan,
  the wheel and the zoom commands keep their existing paths.
- **Keys.** Enter or Escape ends the comparison (a signal the frame handles).

## Bars and frame

- `QuickCompareBar` (`quick_compare_bar.{h,cpp}`) is a child `QFrame` of the
  canvas: a grip, "Compare", a mode combo, a "…" tool button with the Show
  After / Show Before action, and Done. A grip drag moves it, clamped to the
  canvas. It is recentred near the bottom on entry and on resize, unless the
  user has moved it.
- The options-bar compare page is built by the frame wiring and added to the
  bar's page stack through `OptionsBar::showPage(QWidget*)`, the same mechanism
  the Puppet Warp page uses. It holds an icon label, a mode combo, Zoom and Hand
  checkable buttons in an exclusive group, and ✓.
- `QuickCompareUi` (`frame_quick_compare.{h,cpp}`) is a small controller
  that the frame owns. It keeps `frame.h` within its shell-seam cap, where the
  frame adds only one member. It registers the command handler and the enabled
  and checked providers. It wires the toolbox button and the tool-change exit
  (`ToolController::activeToolChanged` ends the active canvas's comparison).
  On every frame refresh, its `sync()` projects the active canvas's state onto
  the button, the command and the options bar. `wireCanvas` gives each canvas
  its crop source from the bridge functions above.

## Toolbox footer

The footer becomes a `QGridLayout`. In one column, Quick Mask, Quick Compare
and Screen Mode are rows 0–2. In two columns, Quick Mask and Screen Mode sit
on row 0, and Quick Compare sits on row 1, column 0. `layoutFooter` re-places
the three buttons when the column count changes. The footer's width is never
more than two slots, so `contentWidth` keeps following the grid.

## Command

`view.quickCompare` is added to the catalogue after `view.quickMask`, checkable,
with no shortcut, and to `NON_RECORDABLE` (a view, never an action step).
`command_ids.h` is regenerated, and each golden TSV gains its row.

## Icon

`assets/icons/view.quickCompare.svg` is a custom outline-style icon: a rounded
rectangle split by a vertical line, with the left half lightly filled
(`fill-opacity`). Its entry goes in `the previous outline set-map.json` (custom, base
`square-split-horizontal`), and it is added to `pictura.qrc`.
`scripts/check-icon-provenance.py` verifies the mapping.
`docs/dev/icon-provenance.md` was already behind the map before this change,
so it is left for its own refresh rather than edited here.
