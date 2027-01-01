# Test plan

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `open_as_refuses_raw` | File > Open As, type TIFF, pick a DNG named `shot.dng`, then one named `shot.tif`. | Each is refused with the mismatch reason. | `tst_raw_open::openAsTiffRefusesRaw` |
| `open_as_camera_tiff` | File > Open As, type TIFF, pick an RGB TIFF with `Make` SONY. | It opens with its pixels. | `tst_raw_open::openAsTiffOpensRenderedCameraTiff` |
| `dl_revert_by_content` | Open a misnamed PSD, Photoshop PDF and PNG with Open As; edit; File > Revert. | Layers and pixels match the file. | `tst_open_save::revertReadsMisnamedFilesByContent`, `tst_import_pdf::misnamedPdfRevertKeepsLayers` |
| `dl_save_unknown_extension` | Open `renamed.dat` and `renamed` (PNG) with Open As; File > Save; cancel; Save again and choose a PNG name. | Save As opens; cancelling changes nothing; the chosen file is written. | `tst_open_save::misnamedFileSaveOpensSaveAs` |
