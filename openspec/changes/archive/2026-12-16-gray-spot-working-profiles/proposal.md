# Proposal: gray-spot-working-profiles

## Why

PR #1866 (#569) made Color Settings persist the Gray incoming-profile policy and
the Gray and Spot working profiles, and `.csf` save/load carries them. Nothing
reads them yet (`IMG-17`, #1868):

- Opening applies the RGB policy to every file, so the stored CMYK and Gray
  policies have no effect. A Grayscale PSD passes through with its embedded
  profile ignored.
- A Grayscale document shows its gray values as sRGB, whatever its profile.
- Image > Mode > Grayscale and RGB use Rec. 601 luma and replication, with no
  Gray profile involved.
- Assign Profile and Convert to Profile are disabled for Grayscale documents.
- The Spot dot gain affects no ink preview.

## What Changes

- **Policy by colour model.** Open applies the RGB, CMYK, or Gray policy that
  matches the file's colour model, for PSD/PSB and for the raster formats. The
  profile-mismatch check compares an embedded Gray profile with the working
  Gray.
- **Gray policy on open.** Preserve keeps a Grayscale document's embedded Gray
  profile; Convert transforms the pixels to the working Gray and tags it; Off
  drops the profile. An untagged Grayscale document stays untagged.
  JPEG 2000 and AVIF gray files stay Grayscale under Convert (they were
  converted to RGB before). A gray-tagged raster that decodes to RGB is
  transformed through its Gray profile to sRGB, unless the policy is Off.
- **Gray display.** The canvas shows a Grayscale document through its Gray
  profile, or the working Gray when untagged, mapped to sRGB. Only the shown
  pixels change; stored pixels are untouched.
- **Mode conversions.** With a working Gray profile supplied (the app always
  supplies one), RGB → Grayscale is a colorimetric lcms2 conversion from the
  document's RGB profile to the working Gray, and Grayscale → RGB converts
  through the document's Gray profile (or the working Gray). Library callers
  without a profile keep Rec. 601 luma and replication.
- **Assign/Convert for Grayscale.** Both dialogs list Gray profiles (built-in
  and installed) for a Grayscale document. Assign retags; Convert transforms
  Gray → Gray with the chosen options, with preview and Flatten.
- **Spot dot gain.** The selected Spot profile's dot gain applies to the ink
  previews that exist today: Multichannel spot-plate display, and the Photoshop
  PDF writer's Duotone preview colours. Approximate, and
  marked as such. Canvas ink preview for spot channels and Duotone stays with
  #513.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `color/color-settings`: per-model open policy, the Gray policy on open, and
  the working Gray and Spot spaces reaching display and ink previews.
- `color/image-mode-conversion`: RGB ↔ Grayscale through the working Gray.
- `color/color-profile-assignment`: Assign and Convert for Grayscale documents,
  and Gray display.
- `color/profile-warnings`: a Gray profile's mismatch compares with the working
  Gray.

## Impact

`pictura-color` (gray transforms and the dot-gain curve), `pictura-codec`
(per-model open options, the Gray open pass, gray display, dot-gain ink
previews), `pictura-render` (mode conversions take a working Gray),
`pictura-app` (open, Assign/Convert bridges, Color Settings registration, profile
dialog), tests, `PARITY.md`, `ROADMAP.md`, and
`docs/dev/doc-code-parity-gaps.md` (`IMG-17`). Closes #1868.
