# Design

Blend draws the backdrop over the layer with Qt's Multiply composition mode.

- An even mix would duplicate In Front at a lower Opacity.
- Screen washes out bright pictures, and a white backdrop hides the layer.
- Multiply keeps both pictures readable at 100% Opacity. Its limits are a darker
  preview, a white backdrop that has no effect, and a black one that hides the
  layer.

The canvas paints the transparency checkerboard first, so where the layer is
transparent the backdrop multiplies with the checkerboard.
