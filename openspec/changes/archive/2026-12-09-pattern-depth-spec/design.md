# Design

The codec change in #1790 broadened the shared pattern decoder without updating
this capability's requirement. This change is a contract-only alignment: the
requirement describes the modes, depths, indexed palette handling and depth
field precedence the decoder implements, and its scenarios point at the tests
that already cover them.

`pixel_depth` is the sample-layout field psd-tools follows; the primary depth is
used only when the pixel depth is absent or invalid. 16-bit integer samples use
the full 0–65535 range, matching the rest of the codec.
