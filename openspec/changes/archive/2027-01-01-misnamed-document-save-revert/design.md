## Revert

`decode_for_revert()` reads the file's first 1024 bytes. `8BPS` selects the Photoshop decoder, a PDF header the PDF decoder, and anything else the raster decoder, which already reads content. Remembering the decoder the document was opened with was the alternative. It would go stale when another program rewrites the file in a different format.

## Save

`savePathNeedsFormatDialog()` returns true for an extension without a save format. A linked Smart Object source still fails as before, because Save As would break the link.

## Camera raw

The check is in the raster decoder, which has the whole file. It uses `holds_raw_image()` and not the header sniff that File > Open routes by. The header sniff also names an ordinary TIFF that kept a Sony or Nikon `Make` tag, and Open As is how a user opens such a TIFF.
