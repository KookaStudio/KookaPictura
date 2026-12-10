# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `vf_instance_render` | Register the generated variable font as "Regular" and "Bold" under one family; render and outline glyph "I" in each | Bold covers more pixels; the outlines differ | `pictura-render::bold_instance_renders_heavier` |
| `vf_unknown_style` | Register the generated font as "Condensed"; render "I" | Same coverage as the Regular face | `pictura-render::unknown_style_keeps_default_coordinates` |
| `vf_shared_bytes` | Register the generated font for two styles | Both faces' byte slices have the same address | `pictura-render::instances_share_font_bytes` |
| `vf_replace` | Register a family as Regular with Noto Regular, register Noto Bold, then replace with Noto Bold twice | The registration keeps NotoSans-Regular; the first replacement makes it NotoSans-Bold and advances the generation; the second keeps the face | `pictura-render::new_bytes_replace_a_registered_face` |
| `vf_pdf_raster` | Register the generated font as Regular and Bold; ask for each face's PDF font | Regular embeds; Bold does not | `pictura-render::non_default_instance_is_not_embedded_in_pdf` |
| `vf_postscript` | Register the generated font as "Bold" | PostScript name `GenVar-Bold`; `font_family("GenVar-Bold")` is the family | `pictura-render::instance_postscript_name_resolves` |
| `gf_catalogue_bundled` | Load the catalogue from the Qt resource | 40-hex commit, raw base at that commit, >1000 families, Roboto has 18 variants Thin…Black Italic | `tst_google_fonts::bundledCatalogueLoads` |
| `gf_variants` | Load the fixture catalogue | Static: Regular, Bold Italic; variable 300–700: Light…Bold, one file | `tst_google_fonts::variantsFollowFilesAndAxis` |
| `gf_generator` | `python3 scripts/gen-google-fonts-catalogue.py --self-check` | The sample entry matches, and the unlicensed family is dropped | `gen-google-fonts-catalogue::self_check` |
| `gf_menu` | Dispatch `type.browse.google.fonts` with no document | Enabled; the dialog is visible | `tst_google_fonts::menuOpensDialog` |
| `gf_dialog_search` | Open the dialog over the fixture; type "serif", then a designer | All, then the serif families, then that designer's families | `tst_google_fonts::dialogListsAndSearches` |
| `gf_dialog_filter` | Set category Serif, language Cyrillic, style Variable | Each step narrows to the families meeting every filter | `tst_google_fonts::filtersCombine` |
| `gf_preview` | Show the dialog; wait for previews | Files cached; rows report a loaded face of that family; font database families unchanged | `tst_google_fonts::visibleRowsPreview` |
| `gf_install` | Install a fixture family's Bold Italic | Font and licence cached, no other file fetched; database lists the family with Bold Italic | `tst_google_fonts::installRegistersFace` |
| `gf_install_once` | Preview, then install twice | Zero font requests during the installs; one manifest entry | `tst_google_fonts::cachedFileNotFetchedAgain` |
| `gf_render` | Render the same text in the installed family and in the bundled face | Pixels differ; the family is not missing | `tst_google_fonts::installedFaceRenders` |
| `gf_install_live` | Open a PSD in the uninstalled fixture PostScript name, look its font up, close; install the family; reopen; render the same text in the PostScript name and in the family | No alert on reopen; the two renders match | `tst_google_fonts::installClearsMissingFont` |
| `gf_install_provenance` | Install; change the cached bytes; install; move the catalogue to another commit; install | The font is fetched again both times; manifest digest is the source's; one entry naming the new commit | `tst_google_fonts::installRecordsOnlyItsOwnDownload` |
| `gf_bad_download` | Install a fixture whose font file is junk | Error; no cached file; manifest unchanged; the dialog shows the error | `tst_google_fonts::corruptDownloadInstallsNothing` |
| `gf_network_refused` | https base with the network disallowed; then a `file://` base | Refused without a request; the `file://` install succeeds | `tst_google_fonts::headlessRefusesRemote` |
| `gf_provenance` | Install a fixture variant; read the manifest | Family, variant, licence, licence file, commit, URL, SHA-256 match; licence text matches | `tst_google_fonts::manifestRecordsProvenance` |
| `gf_restore` | Write a manifest and cache for an unregistered fixture family; restore | The font database lists the family | `tst_google_fonts::restoreAddsInstalledFamilies` |
| `gf_restore_tampered` | Change a cached file's bytes; restore | That family is not added | `tst_google_fonts::restoreSkipsChangedFile` |
| `gf_manifest_unreadable` | Write a truncated `installed.json`; install a fixture variant | Error; the file's bytes are unchanged | `tst_google_fonts::unreadableManifestIsKept` |
| `gf_psd_roundtrip` | Type layer in the installed family; save PSD; reopen | Same font name; no missing-font alert | `tst_google_fonts::psdRoundTripKeepsFont` |
| `gf_missing_offer` | Open a PSD naming a catalogued, uninstalled fixture PostScript name; click Find in Google Fonts… | Dialog open, search is that family, one row, selected | `tst_google_fonts::missingFontOffersGoogleFonts` |
| `gf_find_selects` | Open the dialog for a fixture family named inside another's designer | Both listed; the named family selected | `tst_google_fonts::findSelectsExactFamily` |
| `gf_missing_no_offer` | Open a PSD naming an unknown font | No Find in Google Fonts… button | `tst_google_fonts::unknownMissingFontOffersNothing` |
| live download | Run `./build/pictura`, open Type > Browse Google Fonts…, search "Roboto", install Bold, then set type in Roboto Bold; restart | Rows preview in their faces; Roboto Bold renders bold; after a restart, Roboto is still in the font menu | manual: needs the live network and github.com, which tests must never touch |

## Verification record

- `pictura-render` and `pictura-script` (nextest): 2174 passed, including the four variable-instance tests.
- `tst_google_fonts` (offscreen): 17 passed.
- Related suites (type menu, text gamma and missing fonts, UI localization, menu enablement, customization and registrar, command tree, fonts, type tools and panels, character/paragraph panels, search bar, shortcuts, native menu bar, updater, dialog chrome, start screen, warp text): 18 CTest entries passed.
- `gen-google-fonts-catalogue.py --self-check`, `openspec validate --all --strict`, `check-test-plan.py`, `check-parity.py`: passed.
