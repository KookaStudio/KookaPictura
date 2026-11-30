# Design: Dynamic Text Block

## Model

`pictura_core::TypeSpec` gains `block: Option<DynamicBlock>`:

```rust
pub struct DynamicBlock { word_gap: f64, line_gap: f64 } // percent of size
```

Block is meaningful only for horizontal paragraph type (`box_bounds` set, no
path). It is not a `DynamicShape` because those live on `TextPath`, which a
box has none of. The per-line sizes are derived during layout and never
stored. `character.size` holds the smallest line size, so the Character panel,
the `TySh` fallback, and None all see one representative size.

## Layout (`pictura-render::type_block`)

Measured once at a reference size of 100 px, so the layout does not depend on
the stored size:

- The text splits at hard breaks into paragraphs and each paragraph into words
  at whitespace. Blank paragraphs are dropped.
- Word `j`'s unit advance `a_j` is its shaped advance with tracking, per pixel
  of size. The unit height is `h = (ascent + descent) / size`.
- A line of `k` words has unit width `u = Σa + (k − 1)·g` (`g` is Word Gap /
  100), so it spans the box width `W` at size `s = W / u`.
- The stack height is `Σ s_i·h + Σ_{i>0} L·s_i` (`L` is Line Gap / 100: the
  gap above each line after the first is a share of that line's size).
- Candidate breaks: for every target `n` from 1 to the word count, a greedy
  pass over each paragraph starts a new line when the next word would take the
  line's unit width past `T = total / n` (`total` is the summed unit width of
  all words and their gaps). Duplicate breaks are skipped.
- Each candidate gets `f = min(1, H / stack)` (`H` is the box height) and the
  score `f² · stack`, proportional to the area the shrunk stack covers. The
  highest score wins; ties go to fewer lines.
- Final sizes are `f · s_i`, clamped to 1–1296. Lines narrower than `W` are
  centred horizontally. The stack is top-aligned, as paragraph type is.

ponytail: CC's Block breaking and sizing are unpublished. This greedy,
area-scored break is an approximation, and Faux Bold strength is not scaled
per line.

## Rendering, caret, outline

`block_layout(spec)` returns lines of glyphs. Each glyph has a box-local pen,
a line size, and the shaping scale. Rendering and the outline map pens with
`map(spec, u, v)` (the box's `origin` and `matrix`), and compose each glyph's
outline with `spec.matrix`. A glyph rasterizes at the run size with an outline
scale of `line_size / run_size`, so one `RunStyle` serves every line.

Caret stops: one per UTF-16 boundary. A word's interior uses its prefix
advances at the line size. Whitespace and hard breaks between words stand at
the end of the previous word. The caret spans the line's ascent and descent.
Block never overflows.

Dispatch: `type_render`, `type_caret_stops`, `type_baselines`,
`type_overflows`, and `outline_paths` check `spec.block` before the paragraph
path. Placement is unchanged: paragraph type already occupies its box.

## Applying and editing

`apply_block(spec, DynamicBlock) -> Option<TypeSpec>`:

- Refused (None) for vertical type or a spec without a placement.
- Paragraph type keeps its box, origin, and matrix.
- Point type, path type, and area type take the layer rect as the box (origin
  at its top-left, identity matrix). The path and warp are cleared.

`apply_dynamic` (None or a path shape) clears `block`. None on a Block layer
leaves paragraph type at the stored size. A preset takes the layer rect's
frame, which for Block is the box.

`transform_type_layer`: for a Block layer whose transform and matrix are both
free of rotation and skew, the box corners are transformed and the box is
re-set from them. Otherwise the transform folds into the matrix, as for
paragraph type. Either way the sizes refit.

## Bridge and UI

- `TypeSetting.dynamic_shape` 5 means Block; `block_word_gap` and
  `block_line_gap` carry the gaps (defaults 25 and 0 when unset or off).
- `type_dynamic_commit(view, path, shape, position, reverse, word_gap,
  line_gap)`: shape 5 calls `apply_block`, the others `apply_dynamic`.
- The options bar's menu and the Properties Shape list come from
  `dynamicTextShapeLabels()`, which gains "Block". Block is enabled for
  horizontal type only.
- `DynamicTextSection` gains Word Gap and Line Gap spin boxes (0–100 %),
  enabled for Block, committing on `editingFinished`. Position and Reverse are
  enabled only for the path shapes.
- `TypeFrame` carries the gaps so a reopened Block layer stays Block through
  edits and box resizes.

## PSD

`text_descriptor` writes `picturaDynamicText` with `shape` 5 and `wordGap` and
`lineGap` as doubles. `decode_dynamic_block` reads them, and `decode_dynamic_text`
already rejects shape 5. `type_layer_spec` decodes Block for paragraph type
only.
