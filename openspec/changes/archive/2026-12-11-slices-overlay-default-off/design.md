# Design: slices-overlay-default-off

## Default

`SessionState::showSlices`, `PicturaMainWindow::showSlices_` and
`ImageView::slicesVisible_` all start false. The loader's fallback for a
missing `showSlices` key is false.

## One-time reset

Every session written before this change stores `showSlices: true`, because
that was the default and saving writes every flag. Changing only the fallback
would leave existing users with the badge. The loader reads `schemaVersion`.
Below 13, it ignores the stored `showSlices` and loads false. At 13 or above,
it uses the stored value. The window writes schema 13 on save, so a user who
turns Slices back on keeps that choice. Other keys are unaffected.

`LayersPanel::persistOptions` loaded the session, changed its options and saved
it with `schemaVersion = 3`. That would have pushed a migrated session back
below 13, and the next load would reset Slices again. It now keeps the version
it loaded.

## Alternatives considered

- Hide only the lone auto slice while Show > Slices stays on. This was rejected
  by the owner because the issue asks for the setting's default to change.
- Leave stored sessions alone. This was rejected by the owner because existing
  users would keep seeing the badge.
