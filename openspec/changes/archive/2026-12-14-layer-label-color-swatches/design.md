# Design: layer-label-color-swatches

Both `LayerNewDialog` constructors built the same eight items. A file-local
`populateLabelColors(QComboBox*)` builds them once. It adds "None" with a
crossed-box icon, a separator, and then labels 1–7, each with a filled box icon
in `layerLabelColor(label)` and a darker 1 px outline. Each item keeps its label
index as item data. `spec()` reads `currentData()`, so the separator row (which
holds no data) does not shift the stored values.

The icons are drawn with `QPainter` at 12×12 and need no new assets. The
name-and-colour variant's combo also gets the `layerNewColor` object name, so
tests can find it.
