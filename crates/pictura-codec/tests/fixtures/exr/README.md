# OpenEXR fixtures

Written by `python3 scripts/generate-fixtures.py --exr` (#1507). The images are
Pictura's own formulas; no third-party image is included.

`scripts/generate-exr-fixtures.py` writes the file layout itself, so the
fixtures are independent of the `exr` crate that reads them. The `big-*` files
are its 64x48 image recompressed by ImageMagick with the OpenEXR library.

ImageMagick also writes one luminance/chroma file per compression (#2067),
50x38, or 210x38 for PIZ, which would store a smaller image raw. The
`yc-*-reference.exr` files are the OpenEXR library's own decodes of them to
RGB; the lossless compressions other than PIZ share `yc-zip-reference.exr`.

`parts.exr`, `passes.exr`, `gray-main.exr`, `gray-parts.exr`, `vector.exr` and the
`*-part.exr` files cover several images in one file (#2068). `damaged-part.exr`
repeats a block on purpose.
