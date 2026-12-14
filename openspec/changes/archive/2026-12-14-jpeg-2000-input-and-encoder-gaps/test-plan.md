# Test plan

The accepted-input ceilings are already enforced by the decoder predicates; the
new tests generate valid codestreams (including subsampled components) so the
decoder reaches the predicate instead of failing during packet decode. The
transform test reads the COD transform byte, which is the byte-level contract,
and also checks the reversible lossless round trip.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `jp2-geometry-ceiling` | Decode a J2K/JP2 with a nonzero SIZ grid origin; encode and decode a valid 4:2:2 and a valid 4:2:0 JP2. | Each decode returns `None`; no shifted or replicated pixels are produced. | `pictura-codec::jpeg2000_refuses_nonzero_origin`, `pictura-codec::jpeg2000_refuses_subsampled_components` |
| `jp2-signed-ceiling` | Decode a signed 8-bit J2K and a four-component JP2 whose alpha component is signed. | Each decode returns `None`. | `pictura-codec::jpeg2000_refuses_signed_samples` |
| `jp2-colour-ceiling` | Mutate a valid JP2 `colr` enumerated colourspace to SYCC (18), CMYK (12) and CIELab (14). | Each decode returns `None`. | `pictura-codec::jpeg2000_refuses_unsupported_colorspaces` |
| `jp2-transform` | Save with Lossless + Irreversible, with Lossy + Reversible, and with Automatic at both rates; read the COD transform byte. | Explicit choices record 9/7 or 5/3 regardless of rate; Automatic follows the rate; reversible lossless round-trips exactly. | `pictura-codec::jpeg2000_transform_is_independent_of_lossless`, `tst_jpeg2000_options::jpeg2000TransformIndependentOfLossless` |
