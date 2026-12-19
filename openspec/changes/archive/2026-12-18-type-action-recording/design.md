## Design

### Type spec payload

A recorded type layer carries a `spec` parameter containing a compact JSON
object with the text, font family, `TypeSetting`, `CharacterSetting`, and
`ParagraphSetting`. The JSON uses camelCase field names and decodes missing
fields from the bridge defaults so an older step still loads. A readable `text`
parameter is kept alongside the spec for the Actions tree. Warp, Dynamic Text,
and mask steps carry small flat parameter objects.

### Recording surfaces

The Type tool reports `type.new.layer` on a committed type layer,
`type.new.mask` on a committed mask, and `type.edit.layer` when it re-edits or
restyles the selected type layer. The Character and Paragraph panels and the
Layers row type menu report `type.edit.layer` after a successful layer update.
Dynamic Text reports `type.dynamic`; the Styles panels report
`type.apply.style`, create, edit, and delete style steps. The Type menu reports
Warp Text and Load Default Type Styles on completion; Find And Replace Text
reports after a successful replacement. Existing simple Type-menu commands keep
the command-bus fallback.

### Replay executors

Executors in `menu_type_actions.cpp` decode the recorded parameters and call
the same type bridge functions as the live UI: commit, update, mask, dynamic,
warp, style apply/create/edit/delete, load defaults, replace fonts, and find and
replace. Warp Text and Find And Replace Text are added to the command registry's
asynchronous exclusion list because their dialogs are non-blocking; a cancelled
dialog records nothing.

### Non-recordable type preferences

Type preferences (font preview size, language options, Save Default Type
Styles) and Browse Google Fonts are classified non-recordable so the command
bus does not append empty steps for them.
