## ADDED Requirements

### Requirement: Persisted palettes upgrade compiled-in default actions

When loading an `Actions Palette.psp` written before a new compiled-in default
action existed, the system SHALL add the missing compiled-in default actions to
the `Default Actions` set once. Existing actions, edits, and order SHALL be
preserved, and the new Vignette (selection) action SHALL be inserted first. An
existing Vignette action whose command steps carry modal dialog replay SHALL
have that modal replay cleared so playback never opens its step dialogs. The
session SHALL record the applied default-actions revision so that a later
deliberate deletion is not undone on the next launch.

#### Scenario: Older palette gains Vignette [ae_default_palette_upgrade]

- **WHEN** the app starts with a persisted palette whose `Default Actions` set
  lacks Vignette (selection), or whose existing Vignette action's command steps
  still have modal dialog replay enabled, and the recorded revision is below the
  current one
- **THEN** Vignette (selection) is inserted first if missing, existing Vignette
  command steps lose modal dialog replay, existing actions remain, and the
  current default-actions revision is persisted
