# Design: compress-native-brush-tips

Payload tag 10 holds the size, a zlib stream, and the settings descriptor; tag 8
stays readable. Three real files of 20 tips each hold 161 MB of pixels. PackBits
stores them in 62 MB and zlib level 1 in 38 MB, with under one second to write
and a quarter second to read, so zlib level 1 is used.

Inflation takes each tip's declared size from a per-library budget before it
allocates, and stops one byte past that size. Encoding applies the same budget,
so a set that saves also loads.
