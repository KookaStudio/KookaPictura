## MODIFIED Requirements

### Requirement: Liquify workspace

`Filter ▸ Liquify…` (Shift+Ctrl+X) SHALL be enabled when the active target and this filter are available for the document mode and depth and SHALL open the Liquify workspace over the active layer, titled `Liquify (<document> @ <zoom>%)`, at 100 % zoom. A right click with the Zoom tool SHALL offer 6, 12, 25, 33, 50, 66, 100, 200, 300, 400, 600, 800, 1000, 1200 and 1600 %, Actual Pixels, Fit in View and Fit on Screen. A magnified preview SHALL interpolate the distorted layer at screen resolution rather than enlarge its pixels. Basic mode SHALL show Forward Warp, Reconstruct, Pucker, Bloat, Push Left, Hand and Zoom with Size (default 100, up to 15,000) and Pressure (default 100); Advanced Mode SHALL add Twirl Clockwise, Mirror, Turbulence, Freeze Mask and Thaw Mask, Density (50), Rate (80) and Turbulent Jitter (50), Reconstruct…, the Mask Options and View Options: Show Image (on), Show Mesh (off) with Mesh Size (Small, Medium, Large; Medium) and Mesh Color (Red, Yellow, Green, Cyan, Blue, Magenta, Gray; Gray), Show Mask with Mask Color (Red), and Show Backdrop (off) with Use (All Layers or a pixel layer), Mode (In Front, Behind, Blend; In Front) and Opacity (0–100; 50). Each option's controls SHALL be disabled until its checkbox is on. The mesh SHALL be drawn where the distortion places the grid, and the backdrop SHALL be drawn undistorted in front of or behind the distorted layer at Opacity. Brush strokes SHALL preview in the workspace without changing the document. Cancel SHALL leave the document and history untouched; OK with no distortion SHALL record nothing; OK with a distortion SHALL commit one filter history state. The `liquify` kind SHALL take one slot naming the kept mesh; an empty list SHALL be an identity mesh and an id no longer kept SHALL be refused. Load Last Mesh SHALL reload the mesh of the last OK, and Last Filter Settings SHALL reopen the workspace with it.

#### Scenario: Basic mode shows CS6's short column

- **WHEN** the workspace opens
- **THEN** only Forward Warp, Reconstruct, Pucker, Bloat, Push Left, Hand and Zoom are shown, Size and Pressure read 100, and Advanced Mode reveals the remaining tools and options

#### Scenario: The workspace opens at 100% and the Zoom menu sets levels

- **WHEN** the workspace opens and 400% is chosen from the Zoom tool's menu
- **THEN** it opened at 100% and now shows 400%, and across a stripe edge the magnified view blends rather than repeating pixels in blocks

#### Scenario: The mesh follows the warp and the backdrop shows in front or behind

- **WHEN** Show Mesh is on and a Forward Warp drag is made, then Show Backdrop is turned on with Opacity 100
- **THEN** the drawn mesh changes with the drag; In Front shows the undistorted layers over the warp, Behind leaves the opaque warped layer showing, and Opacity 0 shows the full effect

#### Scenario: A drag previews, Cancel discards, OK commits

- **WHEN** a Forward Warp drag is made and Cancel is pressed
- **THEN** the workspace preview changed but the document and history did not; repeating the drag and pressing OK adds one history state with the `liquify` kind and a nonzero mesh id

#### Scenario: Load Last Mesh reapplies the committed mesh

- **WHEN** the workspace opens after a committed Liquify and Load Last Mesh is pressed
- **THEN** the preview shows that distortion again

### Requirement: Shape Blur dialog

`Filter ▸ Blur ▸ Shape Blur…` SHALL be enabled when the active target and this filter are available for the document mode and depth and SHALL sit after Box Blur in the Blur submenu. It SHALL open the filter dialog with `Radius:` (`5..=1000` pixels, default 10) and a `Shape:` grid holding every Custom Shape in the catalogue's order, each with its name as a tooltip, the first selected by default. The `shape-blur` kind SHALL take 2 slots in order: Radius, then the shape's index; an empty list SHALL be radius 10 with the first shape, an index past the catalogue SHALL clamp to the last shape, and any other length SHALL be refused. Changing the radius or the shape SHALL preview on the canvas as other filter dialogs do, OK SHALL commit one history state labelled `Filter: Shape Blur`, and `Filter ▸ Last Filter` SHALL re-apply the same shape and radius.

#### Scenario: The dialog opens on radius 10 and the first shape

- **WHEN** the Shape Blur dialog opens on a document
- **THEN** its values are `10, 0`, the radius box ranges `5..=1000`, and the grid lists every Custom Shape with the Heart second

#### Scenario: Picking a shape fills the second slot

- **WHEN** the third shape in the grid is selected
- **THEN** slot 1 of the dialog's values is 2

#### Scenario: Picking previews, commits, and repeats

- **WHEN** the dialog is opened from the menu, the Heart and radius 6 are chosen, and OK is pressed
- **THEN** the canvas changes before OK, one `Filter: Shape Blur` history state is added, and `Filter ▸ Last Filter`, labelled `Shape Blur`, blurs the picture again

### Requirement: Smart Blur dialog

`Filter ▸ Blur ▸ Smart Blur…` SHALL be enabled when the active target and this filter are available for the document mode and depth. It SHALL open the filter dialog with `Radius:` and `Threshold:` (`0.1..=100`, one decimal, defaults 3.0 and 25.0), `Quality:` (Low, Medium, High; default Low) and `Mode:` (Normal, Edge Only, Overlay Edge; default Normal). The `smart-blur` kind SHALL take 4 slots in that order; an empty list SHALL be the defaults, a radius or threshold outside `0.1..=100` SHALL clamp into it, and any other length SHALL be refused. Changing a control SHALL preview on the canvas as other filter dialogs do, OK SHALL commit one history state labelled `Filter: Smart Blur`, and `Filter ▸ Last Filter` SHALL re-apply the same values.

#### Scenario: The dialog opens on CS6's controls

- **WHEN** the Smart Blur dialog opens on a document
- **THEN** its values are `3, 25, 0, 0`, both value boxes range `0.1..=100`, and the menus list Low, Medium, High and Normal, Edge Only, Overlay Edge

#### Scenario: Edge Only previews, commits, and repeats

- **WHEN** Mode is set to Edge Only on a picture of two flat halves and OK is pressed
- **THEN** the canvas turns black-and-white before OK, one `Filter: Smart Blur` state is added with white along the split, and `Filter ▸ Last Filter`, labelled `Smart Blur`, applies Edge Only again

### Requirement: Custom dialog

`Filter ▸ Other ▸ Custom…` SHALL be enabled when the active target and this filter are available for the document mode and depth and SHALL sit first in the Other submenu, ahead of High Pass. It SHALL open the filter dialog with a 5×5 grid of integer weight cells, each `-999..=999`, then `Scale:` (`1..=9999`) and `Offset:` (`-9999..=9999`) as value boxes with no slider. The dialog SHALL open on the pass-through kernel: centre cell 1, every other cell 0, Scale 1, Offset 0. The `custom` kind SHALL take 27 slots in order: the 25 cells left to right, top to bottom, then Scale, then Offset; an empty list SHALL be the pass-through kernel and any other length SHALL be refused. Editing a cell or box SHALL preview on the canvas as other filter dialogs do, OK SHALL commit one history state labelled `Filter: Custom`, and `Filter ▸ Last Filter` SHALL re-apply the same kernel.

#### Scenario: The dialog opens on the pass-through kernel

- **WHEN** the Custom dialog opens on a document
- **THEN** it shows 25 cells ranged `-999..=999`, two value boxes and no slider, and its values are 12 zeros, a 1, 12 zeros, then `1, 0`

#### Scenario: The grid reads row by row

- **WHEN** the first cell of the grid's second row is set to -3
- **THEN** slot 5 of the dialog's values is -3

#### Scenario: Inverting through the grid previews, commits, and repeats

- **WHEN** the dialog is opened from the menu, the centre cell is set to -1 and Offset to 255, and OK is pressed
- **THEN** the canvas changes before OK, one `Filter: Custom` history state is added, every channel reads `255 - v`, and `Filter ▸ Last Filter`, labelled `Custom`, inverts the picture back

### Requirement: Lens Blur dialog and depth source

`Filter ▸ Blur ▸ Lens Blur…` SHALL be enabled when the active target and this filter are available for the document mode and depth and SHALL open CS6's Lens Blur dialog with these controls in order: Preview (`Faster` checked / `More Accurate`), Depth Map Source (None / Transparency / Layer Mask / Selection), Blur Focal Distance (`0..=255`), Invert, Shape (`Triangle (3)` through `Octagon (8)`), Radius (`0..=100`), Blade Curvature (`0..=100`), Rotation (`0..=360`), Specular Brightness (`0..=100`), Specular Threshold (`0..=255`), Noise Amount (`0..=100`), Distribution (Uniform / `Gaussian` checked), and Monochromatic, plus a depth-map id and a noise seed carried through without widgets. The `lens-blur` kind SHALL take 15 slots in that order; an empty slot list SHALL default to `Faster, None, 126, off, Triangle (3), 50, 33, 191, 44, 93, 47, Gaussian, off, 0, 1`, and a list of the wrong length SHALL be refused without changing the document. The dialog SHALL preview the whole layer (the depth map is positional), and the Preview radio SHALL change sampling density only: a commit SHALL always use the More Accurate path. Before every preview and commit the system SHALL materialize the source slot into a depth map — Transparency from the active layer's alpha, Layer Mask from its mask, Selection from the document selection, None as no map — cropped to the active layer's rectangle, and SHALL carry its id in the hidden slot. An unavailable source (a layer with no mask, no active selection) SHALL refuse the commit with a message and leave the pixels unchanged. `Filter ▸ Last Filter` SHALL re-apply Lens Blur with the same settings without reopening the dialog, and `Last Filter Settings` SHALL reopen the dialog prefilled.

#### Scenario: The dialog follows CS6's layout and defaults

- **WHEN** the Lens Blur dialog opens on a document
- **THEN** its 15 slots are `0, 0, 126, 0, 0, 50, 33, 191, 44, 93, 47, 1, 0, 0, 1`, the source list reads `None`, `Transparency`, `Layer Mask`, `Selection`, the shape list starts at `Triangle (3)`, and the preview covers the whole layer

#### Scenario: A transparency source blurs out of focus

- **WHEN** Lens Blur with Source `Transparency`, focal 126, and radius 50 is committed on a layer whose alpha varies
- **THEN** pixels whose alpha is far from the focal value blur more than pixels near it, and the layer's pixels change

#### Scenario: An unavailable source refuses the commit

- **WHEN** Lens Blur with Source `Layer Mask` is committed on a layer that has no mask, or Source `Selection` with no active selection
- **THEN** the commit fails with a message and the pixels are unchanged

#### Scenario: A Faster preview still commits More Accurate

- **WHEN** Lens Blur is committed with Preview `Faster`
- **THEN** the stored last-filter settings carry `More Accurate`, and the result equals the same commit made with `More Accurate`

#### Scenario: Last Filter reuses the settings

- **WHEN** `Filter ▸ Last Filter` is chosen after a Lens Blur commit, or `Last Filter Settings` is opened
- **THEN** Last Filter applies Lens Blur again with the same slots and one more history state, and Last Filter Settings prefills the dialog with them

### Requirement: Displace dialog and map file

`Filter ▸ Distort ▸ Displace…` SHALL be enabled when the active target and this filter are available for the document mode and depth, and SHALL open CS6's Displace dialog: `Horizontal Scale:` and `Vertical Scale:` (percent, `-999..=999`, default 10), a `Displacement Map:` radio pair (`Stretch To Fit` checked, `Tile`), and an `Undefined Areas:` radio pair (`Wrap Around`, `Repeat Edge Pixels` checked). The dialog SHALL have no preview pane and no Preview checkbox, and SHALL leave the canvas untouched while open. After OK the system SHALL ask for the displacement map in a file dialog filtered to Photoshop files; Cancel there, an unreadable file, or a Bitmap-mode file SHALL abandon the filter with no history state, and an unusable file SHALL say so. The map SHALL be the file's flattened composite with its embedded profile ignored: the first channel drives horizontal and the second vertical, and a one-channel file drives both. The `displace` kind SHALL take 5 slots in order: Horizontal Scale, Vertical Scale, Displacement Map (`0` Stretch To Fit, `1` Tile), Undefined Areas (`0` Wrap Around, `1` Repeat Edge Pixels), and the map id. The dialog SHALL carry the id slot through without a widget. Map id `0` SHALL be the neutral map, and an id the store no longer holds SHALL refuse the commit without touching pixels. The store SHALL keep at least the most recent map, so `Filter ▸ Last Filter` re-applies Displace with the same map without asking for a file, and `Last Filter Settings` SHALL reopen the dialog with the last settings and ask for a map again.

#### Scenario: The dialog follows CS6's layout and defaults

- **WHEN** the Displace dialog opens on a document
- **THEN** its values are `10, 10, 0, 1, 0`, the radios read `Stretch To Fit`, `Tile`, `Wrap Around`, `Repeat Edge Pixels` in that order, and no preview pane or Preview checkbox is present

#### Scenario: A loaded map displaces the picture and Last Filter reuses it

- **WHEN** a flattened RGB PSD whose red channel is 255 and green channel 128 is loaded as a map and Displace is committed with its id at 10%
- **THEN** each pixel shows the colour from about 12.7 px to its right with its row unchanged, and `Filter ▸ Last Filter`, labelled `Displace`, adds one more history state that displaces again

#### Scenario: Unusable maps are refused

- **WHEN** a missing file, a non-PSD file, or a Bitmap-mode PSD is loaded as a map, or Displace is committed with an id the store never issued
- **THEN** the load returns no id, and the commit fails with the pixels unchanged


### Requirement: Artistic filter family exposure

The `Filter` menu SHALL contain an `Artistic` submenu listing all fifteen CS6 Artistic filters in CS6 order (`Colored Pencil`, `Cutout`, `Dry Brush`, `Film Grain`, `Fresco`, `Neon Glow`, `Paint Daubs`, `Palette Knife`, `Plastic Wrap`, `Poster Edges`, `Rough Pastels`, `Smudge Stick`, `Sponge`, `Underpainting`, `Watercolor`). Each entry SHALL open its parameter dialog, map to the corresponding engine kind, and be enabled when the active layer is a filter target and the filter is available for the document mode and depth; a filter with no parameters SHALL apply directly.

#### Scenario: Every Artistic entry opens its dialog and applies

- **WHEN** each `Filter ▸ Artistic` entry is chosen on an 8-bit RGB document with an editable pixel layer
- **THEN** it maps to its engine kind and either opens the parameter dialog or applies directly, and the layer's colour planes change

#### Scenario: Disabled without a filter target

- **WHEN** no editable pixel layer is active
- **THEN** the Artistic entries are disabled


### Requirement: Filter menu wiring

Every `Filter`-menu entry whose kind has a descriptor MUST be enabled when its target and document mode and depth permit it, and MUST dispatch its parameter dialog, or apply directly when it has no parameters. A dialog-opening entry's menu label MUST end with an ellipsis (`…`); a parameterless entry MUST not. Entries whose kind has no engine kernel MUST remain disabled. `Custom` is a normal parameterized kind and opens its dialog on the pass-through kernel. A filter command MUST be disabled when the active layer is not an unlocked normal pixel layer.

#### Scenario: An implemented entry is enabled and dispatches

- **WHEN** an 8-bit RGB document has an unlocked normal pixel layer active and the user opens the Filter menu
- **THEN** implemented entries are enabled and choosing one runs its filter or dialog

#### Scenario: Dialog entries carry an ellipsis

- **WHEN** the Filter menu is shown
- **THEN** every entry that opens a parameter dialog ends with `…`, and every parameterless entry does not

#### Scenario: An unimplemented entry stays disabled

- **WHEN** the user opens the Filter menu
- **THEN** entries with no engine kernel, such as `Filter > Extract…`, are disabled

#### Scenario: No pixel layer disables the filters

- **WHEN** the active layer is missing or is not an unlocked normal pixel layer
- **THEN** the filter commands are disabled
