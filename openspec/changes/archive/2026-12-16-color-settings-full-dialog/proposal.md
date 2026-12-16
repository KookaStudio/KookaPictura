# Proposal: color-settings-full-dialog

## Why

PR #949 shipped the Color Settings working CMYK space, RGB/CMYK policies,
conversion options, and profile warnings, and left three gaps named in
`docs/dev/doc-code-parity-gaps.md` (`IMG-17`) and `ROADMAP.md` for #569:
`.csf` save/load, Gray/Spot working spaces, and installed-profile discovery.
The dialog still shows static Gray text, a one-item CMYK combo, and no way to
save or restore settings as a Photoshop Color Settings file.

## What Changes

- Color Settings shows Gray and Spot working-space pickers with built-in
  profiles (Gray Gamma 1.8 / 2.2, sGray; Dot Gain 10–40%), and the CMYK picker
  can select installed CMYK profiles. A Gray policy picker is added alongside
  RGB and CMYK. The RGB working space stays fixed at sRGB IEC61966-2.1.
- Installed profiles are discovered from the standard XDG, colord, and legacy
  ICC directories. Only profiles matching the picker's colour space and
  carrying both directions of a transform are offered; More Options reveals
  them, matching CS6.
- The dialog gains Save and Load actions for `.csf` files. The evidenced CSF
  fields (working profiles, Convert policies, rendering intent, black-point
  compensation, dither) use the standard tags; Preserve/Off policies, the ask
  toggles, and the text-gamma controls travel in a Pictura private tag so a
  round trip is exact without claiming Adobe interoperability for those fields.
- The selected working-profile identifiers and Gray policy persist as
  application preferences; the CMYK profile bytes reach the view and picker.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `color/color-settings`: Gray and Spot working spaces, installed-profile
  discovery, the Gray policy, and `.csf` save/load.
- `codec/preset-libraries`: the Pictura CSF extension tag round-trips without
  being reported as unsupported and without changing Adobe's evidenced subset.

## Impact

`pictura-color` (Gray/sGray/Dot Gain built-in profiles and bidirectional
profile test), `pictura-codec` (CSF extension accessors), `pictura-app` (profile
catalog, CSF bridge, view settings, preferences, Color Settings dialog), tests,
`ROADMAP.md`, `PARITY.md`, and `docs/dev/doc-code-parity-gaps.md`. Part of
#569.
