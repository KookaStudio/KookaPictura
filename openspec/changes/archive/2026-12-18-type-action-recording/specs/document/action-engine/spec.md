## ADDED Requirements

### Requirement: Type layer creation records and replays

When recording is active, the system SHALL record a committed Type-tool layer as
one `type.new.layer` app-native command step carrying the text, font, placement
setting, character attributes, and paragraph attributes. The system SHALL record
a committed Type Mask tool result as one `type.new.mask` step carrying the same
type settings and the selection combine mode. Playing the step SHALL create the
same type layer or merge the same mask into the selection. A cancelled or blank
type session SHALL NOT append a step.

#### Scenario: A new type layer records and replays [ae_type_layer_record_replay]

- **WHEN** recording is active and the user commits a Type-tool layer with text, then plays the action on a new document
- **THEN** one `type.new.layer` step carries the text and type settings and playback creates the type layer with the same text and attributes

#### Scenario: A type mask records and replays [ae_type_mask_record_replay]

- **WHEN** recording is active and the user commits a Type Mask tool result, then plays the action on a new document
- **THEN** one `type.new.mask` step carries the type settings and combine mode and playback produces the same selection coverage

### Requirement: Type layer edits record and replay

When recording is active, the system SHALL record a successful edit to an
existing type layer from the Type tool, options bar, Character panel, Paragraph
panel, or Layers row type menu as one `type.edit.layer` app-native command step
carrying the complete type settings. Playing the step SHALL apply those settings
to the current type layer.

#### Scenario: Editing type records and replays [ae_type_layer_edit_record_replay]

- **WHEN** recording is active and the user changes a type layer's text or character attributes, then plays the action on a document with a type layer current
- **THEN** one `type.edit.layer` step carries the resulting type settings and playback applies them to the current type layer

### Requirement: Type actions record and replay

When recording is active, the system SHALL record Type-menu commands, Dynamic
Text, Warp Text, Load Default Type Styles, Find And Replace Text, and type style
operations with the values that produced them and SHALL replay them through the
type bridge. A cancelled dialog SHALL append no step. Type preference and
browser commands SHALL NOT be recorded.

#### Scenario: Type menu and Dynamic Text actions record and replay [ae_type_actions_record_replay]

- **WHEN** recording is active and the user converts point text to paragraph text or changes Dynamic Text, then plays the action on a document with a type layer current
- **THEN** the recorded command steps replay the conversion and Dynamic Text shape

#### Scenario: Warp Text and Find And Replace record and replay [ae_type_dialog_actions_record_replay]

- **WHEN** recording is active and the user confirms Warp Text or Find And Replace Text, then plays the action on a document with matching type
- **THEN** the recorded steps replay the warp settings and text replacement

#### Scenario: Type style operations record and replay [ae_type_style_record_replay]

- **WHEN** recording is active and the user creates, edits, applies, or deletes a type style, then plays the action
- **THEN** the recorded style steps replay the same style changes
