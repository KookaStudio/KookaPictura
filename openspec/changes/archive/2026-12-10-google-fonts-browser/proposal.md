# Browse and install Google Fonts from the Type menu

## Why

A document can name a font the machine does not have, and the Type menu offers
no way to get it. #502 wired the Type menu without Adobe Fonts or any Adobe
API, so missing-font coverage is still a gap (#1442). Google Fonts is a free,
openly licensed catalogue (OFL, Apache 2.0, UFL) that needs no account. CS6 has
no font service, so this is a non-parity feature.

Many Google families ship only as variable fonts. Today the engine renders a
variable font's named instance ("Bold") in the font's default instance, so
installing such a family would not render its styles. System variable fonts
have the same defect.

## What Changes

- **Type > Browse Google Fonts…** opens a dialog over a bundled catalogue of
  the families at one pinned github.com/google/fonts commit. The dialog
  searches by family or designer and filters by category, language (subset)
  and style. Each row previews the family name in its own face once that
  face has been fetched.
- Installing a variant downloads only its font file and the family's licence
  file from the same commit into
  `$XDG_STATE_HOME/kooka-pictura/google-fonts/`. The face is added to the
  application font database, so the Type options bar, the Character and
  Paragraph panels, the Glyphs panel and the style dialogs list it.
  `registerTypeFont` hands it to the engine.
- An `installed.json` manifest beside the cache records each installed file
  with its licence, source commit, URL and SHA-256. The next start
  re-registers every installed file whose digest still matches.
- The missing-font alert offers **Find in Google Fonts…** when the catalogue
  has a missing family. It opens the dialog filtered to that family.
- The engine applies a variable font's named instance: registering a family
  and style whose name matches an `fvar` instance sets that instance's axis
  coordinates for shaping, metrics, rasterizing and outlines. The face also
  takes that instance's PostScript name.
- `scripts/gen-google-fonts-catalogue.py` regenerates the catalogue from a
  google/fonts checkout. Tests use a fixture catalogue and a `file://` source
  built from fonts already in the repository. Tests never touch the network,
  and no font binaries are added.

## Capabilities

### New Capabilities

- `ui/google-fonts-browser`: the catalogue, the dialog, install and cache,
  restart persistence, provenance, and the missing-font route.
- `tools/variable-font-instances`: named-instance selection in the type
  engine.

## Impact

- `pictura-render`: `fonts.rs` and `text_render.rs` (instance coordinates,
  shared font bytes), with a generated variable test font.
- `pictura-app` C++: `GoogleFontsCatalogue`, `GoogleFontsStore` and
  `GoogleFontsDialog`; the Type menu wiring; the missing-font alert button;
  startup restore; `tst_google_fonts`.
- `pictura-script`: the `type.browse.google.fonts` command in the catalogue
  and its goldens.
- Assets: `assets/google-fonts/catalogue.json` (metadata only) in the Qt
  resource file and `assets/PROVENANCE.md`.
- Network: Qt Network is already linked, and the dialog is the only caller.
  Headless and self-test runs refuse remote downloads.
