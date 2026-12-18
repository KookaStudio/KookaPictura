# Design

- **List commands.** `edit_layer_style_list(layer, action)` acts on the
  layer's effects object, which stays the model:
  - `showAll` switches the master `fx` switch on and switches on every effect
    instance the style carries.
  - `deleteHidden` removes every instance that is off. A repeatable type's
    next instance takes the first slot when the first is removed.
  - `resetList` removes the extra instances (second and later) that are off,
    so each type is back to one row unless its extras are in use.
  It returns false, changing nothing, when nothing applies or when the
  effects block does not parse (a legacy-only `lrFX` style is never
  touched). Repeatable types whose instances can't be authored are skipped.
- **Defaults.** The engine exposes each effect's scalar field names and CS6
  factory values (the `Field` table that already seeds new effects). The
  dialog stores a user default in `QSettings` under
  `layerStyle/defaults/<effect>/<field>`. Make Default writes every field of
  the current instance; Reset to Default writes the stored value, or the
  factory value, into each field of the current instance and rebuilds the
  pages. An effect the style lacks is seeded with the stored values (no
  factory fill) as it is switched on, or as its first instance is added;
  Reset to Default on such a page does nothing, so it never adds a hidden
  effect that Show All Effects would later switch on.
  ponytail: only the scalar fields are stored. Contour shapes, gradient stops
  between the first and last, and the pattern are not part of a default.
- **Placement.** The two default buttons sit in one row under the page stack
  and show only on an effect page (not on Blending Options, Styles, or the
  Bevel Contour / Texture subpages). This looks the same as CS6's
  per-page buttons with one pair of widgets.
- **Bar.** The existing buttons keep their object names; they get icons
  (`layers.newLayer`, `chevron.up`, `chevron.down`, `layers.delete`) and lose
  their text. The menu button is `layers.fx`.
