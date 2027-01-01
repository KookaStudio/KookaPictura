# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `open_as_lists_any_extension` | File > Open As in a folder with `renamed.dat` and `renamed`; choose each type in turn. | Both files are listed for every type. | `tst_multi_file_open::openAsListsAnyExtension` |
| `open_as_dialog_misnamed` | Rename an OpenEXR file to `renamed.dat`; File > Open As; choose OpenEXR; pick the file; Open. | It opens as an OpenEXR document. | `tst_multi_file_open::openAsOpensMisnamedFile` |
| `open_as_dialog_mismatch` | Name a PNG `picture.dat`; File > Open As; choose OpenEXR; pick the file; Open. | The status gives the mismatch reason; no document opens. | `tst_multi_file_open::openAsRefusesOtherFormat` |
| Desktop portal dialog | In the Flatpak or Snap build, or with `PICTURA_PORTAL_FILE_DIALOG=1`, repeat the misnamed file steps. | The file is listed and opens. | manual: the portal draws its dialog in another process, which Qt Test cannot drive. |
