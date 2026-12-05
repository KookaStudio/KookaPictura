# Design

Use the local app-to-Sol comparison as the starting inventory. Prefer tools,
panels, and commands whose study glyph matches their function. Resolve
same-name ambiguities by checking direction, state, and role. An app ID
without a corresponding Sol glyph retains its current artwork.

Convert the existing hand-authored vector geometry into the bundled SVG
format. Preserve varied line weights through vector outlines for strokes
outside the nominal range. Represent tonal differences with current-color
alpha, and express clipped or patterned shapes as local vector geometry.
The Qt loader continues to supply a single theme color.

Record the original study ID, keep the same resource path, and refresh any
existing site copy. The distributable sheet compares the archived and new
assets with their attribution. The local sheets can show the study context
and mapping confidence. Adobe reference files stay in the local study.

The named remainder uses the specified Sol glyphs or newly hand-drawn
project artwork. The fixed-color dropdown arrows are generated from the
same desktop Down asset. The Light tile and theme sun keep separate IDs and
motifs. Shape filtering uses the model's existing shape role, which
distinguishes shape rows from adjustment rows that supply their fills.

The catalog directory stores authored SVGs by stable filename stem.
The app map supplies an optional catalog glyph ID for provenance and an
optional app asset ID for identical normalized renders. It preserves
separate render assets when controls need different alpha or geometry.
Qt aliases keep public URLs stable when only one render file is needed.
The catalog and its offline comparison are separate from the Qt bundle.

The toolbar requests a 24×20 icon at 96 DPI. Give the tool SVGs that same
viewBox so the existing aspect-preserving renderer can use its full box.
Center each glyph in a 23×19 area with one-half unit of edge clearance.
Scale declared stroke widths inversely to hold their canvas weight. Give
the Crop tool its own render so its Image menu counterpart keeps its art.

Reuse the fitted Pen and Clone Stamp drawings for their variants. Shift the
nib right and the plus or minus sign left within the Anchor Point canvases.
Keep the earlier Brush variants, Slice Select, and Type Mask artwork. Preserve the authored black and red
paint in the Path Selection and tab-close SVGs. In those two SVGs, substitute
the theme color for `currentColor` and apply the usual icon opacity after
rendering. An explicit tint still recolors the whole alpha mask.
