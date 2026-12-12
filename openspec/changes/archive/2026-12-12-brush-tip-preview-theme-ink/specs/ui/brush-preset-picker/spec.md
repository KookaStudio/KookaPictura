## ADDED Requirements

### Requirement: Brush tip previews follow the theme family

Every engine-painted brush tip preview SHALL draw in the active family's icon
ink — light on the dark family and dark grey on the light family — so the tip
stays visible on either surface. This covers the options bar's tip button, the
Brush Preset picker's preview, and its grid thumbnails, shared by the Brush,
Pencil, Clone Stamp, History Brush, Eraser, and every other tool that uses a
brush tip. The picker and the options bar SHALL regenerate those previews when
the palette or style changes, so a live family switch follows. The grid's size
labels SHALL use the theme's content colour.

#### Scenario: Tip previews stay visible in the light family [bpp_light_tip_ink]

- **WHEN** the light family is applied with an options bar tip button and the
  Brush Preset picker present
- **THEN** the tip button, the picker preview, and the grid thumbnails repaint
  in dark ink, and the size labels use the light family's content colour

#### Scenario: Tip previews stay visible in the dark family [bpp_dark_tip_ink]

- **WHEN** the dark family is applied with an options bar tip button and the
  Brush Preset picker present
- **THEN** the tip button, the picker preview, and the grid thumbnails paint in
  light ink
