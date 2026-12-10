# Design

## Source: a pinned google/fonts commit

The official Developer API needs a key. The owner chose the google/fonts
repository instead: it needs no key, and a pinned commit makes every download
reproducible. Each family directory's licence file sits beside its fonts.
`scripts/gen-google-fonts-catalogue.py` parses every `METADATA.pb` (text
protobuf) of a checkout and writes `assets/google-fonts/catalogue.json`. That
file is about 630 KB raw and about 80 KB once rcc compresses the resource.
Downloads come from `https://raw.githubusercontent.com/google/fonts/<commit>/`.

Catalogue entry, one per family:

```json
{"name":"Roboto","category":["SANS_SERIF"],"dir":"ofl/roboto","license":"OFL",
 "licenseFile":"OFL.txt","designer":"…","subsets":["latin",…],
 "files":[["Roboto[wdth,wght].ttf",0,400,"Roboto-Regular"],…],
 "axes":[["wdth",75,100],["wght",100,900]]}
```

A variable family's `METADATA.pb` lists only its default weight, so variants
come from the `wght` axis: the standard weights in range, the way Google's
own site lists them. Google's fontbakery checks name the `fvar` named
instances with the same weight words, and Qt lists those instances as the
font's styles. So the variant the user picks is a style the font picker shows
after install.

## Named instances in the engine

`fonts::register_font(family, style, bytes)` keeps its signature, and the
bridge does not change. When the font has `fvar`, the engine reads the named
instances (subfamily name ID, coordinates, optional PostScript name ID). It
picks the one whose name matches the style, and builds `BundledText` with
those coordinates:

- `ttf_parser::Face::set_variation` for metrics, outlines and glyph boxes;
- `rustybuzz::Face::set_variations` for shaping;
- swash's scaler builder `.variations(...)` for rasterizing and outlines. A
  `BundledText::scaler` helper replaces the four bare `builder(face.swash())`
  sites.

Bytes are deduplicated by content hash, so the instances of one file share a
single leaked buffer. `register_font` keeps a face already registered
under a family and style, as before; `replace_font` swaps in different bytes,
and only the install path (`typeFontsAdded`) calls it, so a font installed
after Qt's stand-in was registered under its name takes over. PDF text export embeds the whole font file, which
a viewer draws at its default coordinates, so `pdf_font` refuses a
non-default instance and that layer stays in the page image (ponytail:
instancing before embedding would keep it live).

The shell's `typeFontBytes` already copies `fvar`, `gvar`, `avar` and `HVAR`.
Only the engine's instance pick was missing, so system variable fonts render
their styles correctly too, and the header ponytail is removed.

## Shell components

- `GoogleFontsCatalogue` (plain C++/Qt JSON): parse, variant expansion,
  search and filter, and the family lookup for a missing font name.
- `GoogleFontsStore` (QObject): cache root, manifest, base URL, and a
  `QNetworkAccessManager` download queue (four at a time, 128 MiB cap, 30 s
  transfer timeout). `fetch(dir, file)` serves both previews and installs;
  files sit under `files/<commit>/`, so a cached file is only recorded for the
  commit it came from, and install fetches again a cached file whose bytes no
  longer match its recorded digest. An unreadable `installed.json` refuses
  the install instead of being overwritten. A file is cached only
  after `QRawFont` accepts its bytes. `install(family, variant)` fetches the
  font and licence files, records SHA-256 and provenance, then adds the bytes
  with `QFontDatabase::addApplicationFontFromData`. `restore()` runs at
  start, and `typeFontsAdded` clears the missing-font answers and hands the
  engine the real face for names looked up before the install. The network
  gate reuses the update checker's
  `processModeDisallowsNetwork`. A `file://` base is always read, and that is
  how the offline tests run.
- `GoogleFontsDialog` (QDialog): search field, three filter combos, a family
  list with a preview delegate, a variant combo, a licence line, and an
  Install button with status. The delegate draws the family name as a
  `QGlyphRun` from a `QRawFont` built from cached bytes. Up to 64 faces are
  cached, least recently used first out. A preview never touches the font
  database.
- The manifest is `installed.json` beside the cache, not a field in
  `state.json`. The font files, their licences and the record of what is
  installed then live and get deleted together, all under the session state
  home.

## Missing-font route

`ImportSaveCoordinator::alertMissingFonts` asks the catalogue for the first
missing name it knows. If there is one, it adds a **Find in Google Fonts…**
button (`missingFontsGoogleButton`) that calls a coordinator hook. The frame
wires that hook to open the dialog with the family as its search.

## Tests offline

`tst_google_fonts` builds a temporary google/fonts layout from copies of
fonts already in the repository (`assets/fonts/Cinzel-Black.ttf`, the Noto
Sans faces). Each copy's `name` table is rewritten to a made-up family, such
as "Pictura Fixture Serif", so that no system font can stand in for it. It writes a fixture catalogue whose base is that
tree's `file://` URL and points `XDG_STATE_HOME` at a temporary directory.
`QNetworkAccessManager` reads `file://` URLs, so the real download path runs
with no network. The Rust tests build a minimal variable TrueType font
(a single-axis `wght` font with `fvar`, `gvar` and `name` tables) in code.
