# ui/google-fonts-browser Specification

## Purpose
Browsing, previewing, and installing families from a pinned Google Fonts catalogue through Type > Browse Google Fonts…, with licence and provenance kept for every install, restore at start, and a route from the missing-font alert.

## Requirements

### Requirement: The Google Fonts catalogue is pinned and bundled

The application SHALL bundle a metadata-only catalogue of the Google Fonts
families at one github.com/google/fonts commit. The catalogue SHALL name that
commit and its raw-file base URL. Each family entry SHALL carry its name,
categories, subsets, licence, licence file, directory, font files and
variable axes. The catalogue SHALL hold no font data. A variant SHALL be a
static file's weight and style. For a variable file with a `wght` axis, the
variants SHALL be the standard weights 100 to 900, in steps of 100, that fall
inside the axis range. A variant SHALL be named by its weight word (Thin,
ExtraLight, Light, Regular, Medium, SemiBold, Bold, ExtraBold or Black),
followed by "Italic" for an italic file; the italic 400 weight SHALL be named
"Italic". `scripts/gen-google-fonts-catalogue.py` SHALL regenerate the
catalogue from a google/fonts checkout. The environment variables
`PICTURA_GOOGLE_FONTS_CATALOGUE` (a catalogue file) and
`PICTURA_GOOGLE_FONTS_URL` (a base URL) SHALL override the bundled catalogue
and its download source.

#### Scenario: The bundled catalogue loads [gf_catalogue_bundled]

- **WHEN** the bundled catalogue is loaded
- **THEN** it names a 40-hex-digit commit and a raw.githubusercontent.com base at that commit, it holds more than 1000 families, and Roboto lists eighteen variants from Thin to Black Italic

#### Scenario: Variants follow the files and the weight axis [gf_variants]

- **WHEN** the fixture catalogue is loaded, with a static family of Regular and Bold Italic files and a variable family whose `wght` axis runs from 300 to 700
- **THEN** the static family's variants are Regular and Bold Italic, and the variable family's variants are Light, Regular, Medium, SemiBold and Bold, all from its one file

#### Scenario: The generator parses METADATA.pb [gf_generator]

- **WHEN** `scripts/gen-google-fonts-catalogue.py --self-check` runs
- **THEN** a sample METADATA.pb with comments, escaped quotes, nested messages and a skipped subset becomes the expected entry, and a family without a licence file is dropped

### Requirement: The dialog browses, searches, filters and previews

**Type > Browse Google Fonts…** SHALL open a dialog that lists the
catalogue's families. A search field SHALL match family and designer names,
ignoring case. Category, language (subset) and style filters (any, has
italic, variable, static) SHALL combine with the search and with each other.
As a row becomes visible, the dialog SHALL fetch that family's regular file
(else its first file) into the download cache. It SHALL then paint the
family name in that face. Until the face arrives, the row SHALL use the
interface font. A preview SHALL NOT add the face to the application font
database. The command SHALL be enabled with no document open.

#### Scenario: The menu command opens the dialog [gf_menu]

- **WHEN** Type > Browse Google Fonts… is dispatched with no document open
- **THEN** the command was enabled and the Google Fonts dialog is shown

#### Scenario: The dialog lists and searches the catalogue [gf_dialog_search]

- **WHEN** the dialog opens over the fixture catalogue, then "serif" is typed into the search field, then a designer's name
- **THEN** every fixture family is listed at first, then only the families whose name contains "serif", then only that designer's families

#### Scenario: The filters combine [gf_dialog_filter]

- **WHEN** the category filter is set to Serif, then the language filter to Cyrillic, then the style filter to Variable
- **THEN** each step lists only the families that meet every filter chosen so far

#### Scenario: A visible row previews its face [gf_preview]

- **WHEN** the dialog shows the fixture catalogue and waits for previews
- **THEN** every visible family whose file is a font has that file in the cache and a loaded preview face of that family, a family whose file is not a font keeps the interface font, and the application font database's family list is unchanged

### Requirement: Installing downloads once and registers the face

Installing a selected family and variant SHALL download only that variant's
font file and the family's licence file, from the catalogue's source, into
`$XDG_STATE_HOME/kooka-pictura/google-fonts/files/<commit>/<dir>/`, keyed by
the catalogue commit. A file already cached at that commit SHALL NOT be
downloaded again, unless its bytes no longer match the digest its install
recorded; then it SHALL be downloaded again. A transfer that stalls for 30
seconds SHALL fail. A download that does not parse as a
font SHALL install nothing, and the dialog SHALL report the failure. A file
over 128 MiB SHALL also install nothing. An installed file SHALL be added to
the application font database. The Type options bar, the Character, Paragraph
and Glyphs panels, and the style dialogs read that database, so they list the
family. Type set in the installed family and variant SHALL render in that
face. A family installed while the application runs SHALL stop counting as
missing at once. Type whose font was looked up before the install, under the
family's name or one of its PostScript names, SHALL render in the installed
face rather than the stand-in resolved earlier. Headless and self-test processes SHALL refuse downloads from a remote
URL, but SHALL read `file://` sources.

#### Scenario: Install downloads and registers the face [gf_install]

- **WHEN** a fixture family's Bold Italic variant is installed
- **THEN** its font file and licence file are in the cache, no other font file of the family was fetched, and the font database lists the family with a Bold Italic style

#### Scenario: A cached file is not downloaded again [gf_install_once]

- **WHEN** a variant whose file a preview already fetched is installed, and then installed again
- **THEN** no font request is made for either install, and the manifest holds one entry

#### Scenario: The installed face renders in a type layer [gf_render]

- **WHEN** a type layer is set in the installed fixture family, and another in the same text in the bundled face
- **THEN** the two layers' pixels differ, and the installed family is not a missing font

#### Scenario: A font installed while the app runs is no longer missing [gf_install_live]

- **WHEN** a PSD whose type names an uninstalled fixture family's PostScript name is opened, its font is looked up, the document is closed, the family is installed, and the PSD is reopened
- **THEN** no missing-font alert opens, and type in that PostScript name renders the same as type in the installed family

#### Scenario: A cached file is recorded only for its own download [gf_install_provenance]

- **WHEN** an installed file's cached bytes are changed and it is installed again, and then the catalogue moves to another commit and it is installed again
- **THEN** each install downloads the font file again, the manifest digest is that of the source file, and the one manifest entry names the new commit

#### Scenario: A corrupt download installs nothing [gf_bad_download]

- **WHEN** a fixture family whose font file is not a font is installed
- **THEN** the install fails with an error, the cache holds no file for it, the manifest is unchanged, and the dialog shows the error

#### Scenario: Headless processes refuse remote downloads [gf_network_refused]

- **WHEN** the store's source is an https URL and the process mode disallows the network
- **THEN** an install fails without a request, and a `file://` source still installs

### Requirement: Installed families persist with their provenance

Each installed file SHALL be recorded in
`$XDG_STATE_HOME/kooka-pictura/google-fonts/installed.json` with its family,
variant, directory, file name, licence name and licence file, source
repository and commit, download URL, and SHA-256. On start, the application
SHALL add every recorded file whose bytes still match the recorded digest to
the font database, and SHALL skip any other file. When `installed.json`
exists but cannot be read as a manifest, an install SHALL fail with an error
and SHALL leave the file unchanged. A PSD whose type uses an
installed family SHALL keep that font name and SHALL reopen without reporting
the font missing.

#### Scenario: The manifest records licence and provenance [gf_provenance]

- **WHEN** a fixture variant is installed
- **THEN** the manifest entry names the family, variant, licence, licence file, the fixture commit and URL, and the SHA-256 of the cached bytes, and the licence file's text is the fixture's

#### Scenario: Installed families survive a restart [gf_restore]

- **WHEN** a manifest and cache written by an earlier session hold a fixture family the font database does not have, and the store restores at start
- **THEN** the font database lists that family

#### Scenario: A changed cache file is skipped [gf_restore_tampered]

- **WHEN** a cached file's bytes no longer match its manifest digest at restore
- **THEN** that family is not added to the font database

#### Scenario: An unreadable manifest is not overwritten [gf_manifest_unreadable]

- **WHEN** `installed.json` holds text that is not a complete manifest and a fixture variant is installed
- **THEN** the install fails with an error and `installed.json` is unchanged

#### Scenario: A PSD in an installed family round-trips [gf_psd_roundtrip]

- **WHEN** a document whose type layer uses the installed fixture family is saved as PSD and reopened
- **THEN** the reopened layer names the same font, and no missing-font alert opens

### Requirement: The missing-font alert offers Google Fonts

When a document opens with missing fonts and the catalogue has a family for
one of them, the missing-font alert SHALL offer **Find in Google Fonts…**. A
name matches a family by family name, or by the family stem of a PostScript
name, ignoring case and spaces. The button SHALL open the dialog with its
search set to the first matched family and that family selected, even when
the search also lists families whose designer or longer name contains it. With no match, the alert SHALL offer
no such button.

#### Scenario: A catalogued missing font is offered [gf_missing_offer]

- **WHEN** a PSD whose type layer names a fixture family's PostScript name is opened before that family is installed, and the alert's Find in Google Fonts… is clicked
- **THEN** the dialog opens with that family as its search, it is the only family listed, and it is selected

#### Scenario: The named family is selected among other matches [gf_find_selects]

- **WHEN** the dialog is opened for a fixture family whose name another fixture family's designer contains
- **THEN** both families are listed and the named family is selected

#### Scenario: An uncatalogued missing font offers nothing [gf_missing_no_offer]

- **WHEN** a PSD whose type layer names an unknown font is opened
- **THEN** the missing-font alert has no Find in Google Fonts… button
