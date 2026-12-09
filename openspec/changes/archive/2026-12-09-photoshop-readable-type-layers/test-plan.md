# Test plan

One row per spec scenario. Coverage names the automated test, or
`manual: <reason>` when it cannot be automated. Checked by
`scripts/check-test-plan.py`. The tests live in
`crates/pictura-codec/src/type_write/layout_tests.rs`. The corpus test
self-skips unless `PICTURA_PSD_CORPUS` names a directory of PSDs (on the
owner's machine, `~/Downloads/PHOTOSHOP`). Those files are never committed.

| Scenario | Steps | Expected | Coverage |
|---|---|---|---|
| `type_layout_matches_reference` | Author a point-type block with no existing EngineData; collect its key paths and value kinds; read `tests/fixtures/photoshop_type_layout.txt` | Path/kind sets equal, ignoring run style data; run style keys ⊆ sheet-set style keys, same kinds | `pictura-codec::type_layout_matches_photoshop_reference` |
| `type_layout_matches_corpus` | With `PICTURA_PSD_CORPUS` set: for each PSD whose XMP CreatorTool names Adobe Photoshop, for each type layer, author a skeleton of the same shape (point or box) | Same layout as the layer under the reference rule; at least one layer compared | `pictura-codec::type_layout_matches_photoshop_corpus` |
| `type_language_index` | Author with language `French`; walk the EngineData; decode the block | Every `/Language` is `Int(0)`; decoded language `French` | `pictura-codec::type_language_is_an_integer_index` |
| `type_language_index_kept` | Author a block, set its run's `/Language` to 4 and drop the private object, re-author with a new size | Run `/Language` is 4 | `pictura-codec::type_reauthor_keeps_photoshop_language_index` |
| `type_private_style` | Author with `Times New Roman` / `Bold`, swash and fractions on; walk the EngineData; decode | No `FontFamily`, `FontStyle`, `Swash`, `Fractions` keys; decoded family, style, swash, fractions match | `pictura-codec::type_private_style_survives_author_and_read` |
| `type_private_style_stale` | Author with `Times New Roman` and swash; rename the EngineData font set face to `ArialMT`, keep the private object; decode | Family `ArialMT`, swash off | `pictura-codec::type_private_style_ignored_after_font_rewrite` |
| `type_legacy_block_reads` | Build a descriptor whose EngineData has the old layout (`FontFamily`, string `/Language`, `DiscretionaryLigatures`, `Swash`), no private object; decode | Family, language, discretionary ligatures, swash reported | `pictura-codec::type_legacy_block_still_reads` |
| `type_legacy_block_rebuilt` | Re-author over that old-layout descriptor | Layout equals the skeleton's; no `FontFamily` | `pictura-codec::type_legacy_block_is_rebuilt_on_reauthor` |
| `type_tysh_rect_zero` | Author point and box blocks; `encode_type_tool`; read the last 16 bytes | Four zero `i32` | `pictura-codec::type_tysh_rect_is_zero` |
| `type_opens_in_photoshop` | In Pictura make a doc with a point and a paragraph type layer; save as PSD and as Photoshop PDF (Preserve Editing on); open both in Photoshop CC 2015; edit the text | No "rasterized" warning; both layers are type layers; text edits | manual: needs Adobe Photoshop, which CI cannot run (owner checks before P-FMT-10 moves to Y) |
