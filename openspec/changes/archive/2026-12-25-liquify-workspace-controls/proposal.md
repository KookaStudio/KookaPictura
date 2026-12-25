# Proposal

Tracking issue: #883.

## Why

Liquify's Advanced mode lacks controls the CS6 Help documents: saving and
loading a mesh, building the freeze mask from a selection, layer mask,
transparency or Quick Mask, brush sizing and zooming from the canvas, and seeing
a Reconstruct amount before accepting it. The issue also asks for Show Guides
and Pin Edges.

## What Changes

- **Save Mesh / Load Mesh** write and read a `.msh` file. Adobe's `.msh` layout
  is unpublished, so the file is Pictura's own versioned format and a Photoshop
  mesh is refused with a message.
- **Mask sources**: five buttons (Replace, Add To, Subtract From, Intersect
  With, Invert), each offering Selection, Layer Mask, Transparency and Quick
  Mask.
- **Quick Mask mode**: Liquify opens on the layer while Quick Mask is active and
  commits to the layer. It used to refuse to open, which would leave the Quick
  Mask source permanently unavailable.
- **Show Guides** draws the document's guides over the preview.
- **Pin Edges** keeps the processed rectangle's border pixels in place.
- **Live Reconstruct**: the preview follows the amount; Cancel restores it.
- **Canvas gestures**: Alt+right-drag sizes the brush; holding Ctrl is a
  temporary Zoom tool, and Ctrl+Alt zooms out.

Show Guides and Pin Edges do not appear in the CS6 Help's View Options. They are
built because the issue asks for them and are not claimed as CS6 behaviour.

## Capabilities

### Modified Capabilities

- `imaging/liquify-filter`: requirements for the controls above.
- `imaging/liquify-history`: the new mesh and mask actions are undo steps.

## Impact

- `crates/pictura-filters/src/distort/liquify/`: mesh file, mask combine, pinned
  edges.
- `crates/pictura-app/src/cxxqt_object/filter_tools/`: Liquify session, the
  shared coverage planes, commit routing in Quick Mask mode.
- `crates/pictura-app/cpp/liquify_canvas.*`, `liquify_dialog.*`,
  `liquify_dialog_options.cpp`.
- No new dependency.
