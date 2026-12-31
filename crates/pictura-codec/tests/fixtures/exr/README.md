# OpenEXR fixtures

Written by `python3 scripts/generate-fixtures.py --exr` (#1507). The images are
Pictura's own formulas; no third-party image is included.

`scripts/generate-exr-fixtures.py` writes the file layout itself, so the
fixtures are independent of the `exr` crate that reads them. The `big-*` files
are its 64x48 image recompressed by ImageMagick with the OpenEXR library.
