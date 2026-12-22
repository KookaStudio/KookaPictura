## Why

Several Preferences controls do not match the rest of the application or
Photoshop CS6: Brightness is a bare numeric box, Warning opacity is a spin box
without a slider, Gamut warning colour opens the generic Qt colour dialog, and
the Type pane is a single flat checkbox list instead of CS6's two-column
layout. Issue #1939 asks for these layout fixes.

## What Changes

- General > Brightness: show a horizontal slider beside the numeric field,
  keeping both in step.
- Transparency & Gamut > Gamut warning colour: open the standard Pictura
  Color Picker instead of `QColorDialog`.
- Transparency & Gamut > Warning opacity: add a horizontal slider beside the
  numeric spin box, keeping both in step.
- Type: arrange the pane as Photoshop CS6 does, with a **Type Options** group
  (Use Smart Quotes, Enable Missing Glyph Protection, Show Font Names in
  English, Use ESC key to commit text, Fill New Type Layers With Placeholder
  Text) and a **Choose Text Engine Options** group (East Asian, Middle Eastern
  and South Asian, and the restart-note text). Wire the three new options:
  Smart Quotes converts typed straight quotes to typographic quotes, Show Font
  Names in English displays English family names in font lists, and Use ESC
  key to commit text makes Escape commit an active type session.

Plug-in downloading from the dialog is tracked separately in #1942.

## Capabilities

### Modified Capabilities

- `ui/application-shell`: General preferences Brightness gains a slider.
- `color/proof-setup`: gamut warning colour uses the Pictura picker and opacity
  gains a slider.
- `ui/type-preferences`: Photoshop two-column Type pane and the new type
  options.
