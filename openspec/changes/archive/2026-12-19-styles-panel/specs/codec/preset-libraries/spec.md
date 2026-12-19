## ADDED Requirements

### Requirement: Adobe styles library export

The codec SHALL write a Photoshop styles library (`.asl`: version 2, `8BSL`,
patterns sub-version 3) from an ordered set of named layer-style entries. Each
style record SHALL carry a version-16 identity descriptor with the style name
(`Nm  `) and a unique identifier (`Idnt`), and a version-16 `Styl` descriptor
with `documentMode` and the style's `Lefx` effects. Records SHALL be padded to
a multiple of four bytes. The patterns block SHALL hold each pattern that the
written styles carry, once per pattern identifier. A written library SHALL
decode through the `.asl` reader to the same order, names, effects and
patterns. An entry that is not a layer style, or whose retained patterns are
malformed, SHALL be reported by name and no library SHALL be produced.

#### Scenario: Styles round-trip through an Adobe library [asl_codec_export]

- **WHEN** two named styles, one of which references an embedded pattern, are written as an `.asl` library and read back
- **THEN** the library has the same order, names and `Lefx` effects, every style record length is a multiple of four, and the pattern decodes from the patterns block

#### Scenario: Shared patterns are written once [asl_codec_export_shared_patterns]

- **WHEN** two styles that carry the same pattern are written as an `.asl` library
- **THEN** the patterns block holds that pattern once

#### Scenario: A non-style entry is reported [asl_codec_export_limits]

- **WHEN** a styles export contains an entry that is not a layer style
- **THEN** the writer returns a diagnostic naming the entry and produces no library
