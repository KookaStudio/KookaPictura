# Design: color-settings-full-dialog

## Context

The color-settings engine already has a profile-aware CMYK path, `OpenOptions`,
`ConversionOptions`, and the dialog's RGB/CMYK policies. The `.csf` codec in
`pictura-codec` already reads and writes `AsCs` version-2 files with embedded
working profiles, Convert policies, intent, black-point compensation, and
dither, preserving unknown tags as opaque records.

## Decisions

- **Built-in working profiles.** Add Gray Gamma 1.8, sGray, and Dot Gain 10–40%
  as synthesized `pictura-color` profiles. Dot Gain uses an effective gamma
  approximation and is marked as an approximation; the profiles exist so the
  dialog and `.csf` carry valid ICC bytes.
- **Profile catalogue in the app.** A Rust catalogue maps stable ids
  (`builtin:...`, `file:<path>`) to profile bytes and display names. Installed
  profiles are scanned from the XDG data directories, `~/.color/icc`,
  `/usr/share/color/icc`, `/var/lib/colord/icc`, and the app's cached-profile
  directory, filtered by colour space and bidirectional tag support. A profile
  loaded from a `.csf` that matches no installed file is cached under
  `$XDG_STATE_HOME/kooka-pictura/color-profiles/`.
- **CSF private extension.** The evidenced subset is written with the existing
  standard tags. A `PtCs` tag carries a versioned byte record for Preserve/Off
  policies, the Gray policy, ask toggles, and text-gamma values. The codec
  treats the tag as a known opaque extension (not unsupported); Adobe does not
  read those extra fields, which is documented rather than hidden.
- **Dialog behaviour.** More Options reveals both the Advanced Controls and
  installed profiles. Save writes the dialog's current values; Load applies a
  file to the dialog controls and does not persist until OK. Invalid files
  report an error and leave the controls unchanged. A missing profile tag loads
  the default placeholder for that space and reports it as unsupported.
- **Persistence.** New string preferences hold the profile ids for CMYK, Gray,
  and Spot, and an integer holds the Gray policy. The old `workingCmyk` code
  stays in the schema for migration and is no longer used.

## Risks / Trade-offs

- Installed profile discovery reads files on each dialog opening; it is bounded
  by size and extension and cached only for the duration of the call.
- The CSF private tag is not Adobe-readable; the evidenced fields remain Adobe
  compatible and the limitation is recorded.
- Dot Gain profiles are approximations; no conversion path uses them yet.
