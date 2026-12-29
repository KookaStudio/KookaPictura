# Design: import-modern-abr-versions

The subversion alone selects the sample preamble: 10 bytes for 1, 264 for 2. The
layout follows the AbrKit wire notes and was checked against a Photoshop 6.2
export of 20 sampled brushes. The NUL is trimmed where a brush looks up its
sample, so the stored descriptor keeps the file's own text.
