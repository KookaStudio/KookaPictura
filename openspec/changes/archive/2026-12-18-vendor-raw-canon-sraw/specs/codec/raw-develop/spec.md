## ADDED Requirements

### Requirement: A CR2 sRAW decodes without a demosaic

`decode_raw_source` SHALL read a CR2 sRAW with `read_cr2_sraw`, refuse a
camera without colour as for its full-size CR2s, and keep its camera RGB as
the source without demosaicing, with the as-shot white balance from the maker
note. `is_linear_raw` SHALL name a linear DNG or a CR2 sRAW, and
`read_linear_raw` SHALL read either.

#### Scenario: An sRAW decodes to a raw source [raw_source_sraw]

- **WHEN** a synthetic EOS 7D sRAW2 CR2 with as-shot colour data is decoded, and the same file with model "Canon EOS 1100D"
- **THEN** the first source's camera RGB equals `read_cr2_sraw`'s and its as-shot white balance is the 7D's for that neutral, and the second is refused naming camera colour
