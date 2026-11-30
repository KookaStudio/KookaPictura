//! CC Dynamic Text Block: paragraph type whose lines are each sized to span the
//! box, the stack shrunk to the box height when it would overflow.
//!
//! The words (hard breaks kept) are measured once at a reference size, so the
//! layout depends on the box, the text, the character attributes and the gaps,
//! never on the stored size. Every candidate break from a greedy pass per
//! target line count is scored by the box area its fitted stack covers; the
//! best wins. Word Gap and Line Gap are percent of each line's size.
//!
//! ponytail: CC's Block breaking and sizing are unpublished; this area-scored
//! greedy break is an approximation. Faux Bold strength is not scaled per
//! line, mark offsets are ignored, and at most `MAX_LINES` line counts are
//! tried.

use pictura_core::ShapedGlyph;
use pictura_core::{CharacterAttrs, PixelBuffer, PsdRect, TypeSpec, TypeTool};

use crate::fonts::face_for;
use crate::text_render::{blit_glyph, glyph_matrix, BundledText};
use crate::type_layer::map;
use crate::type_style::{shape_styled, tracking_step, RunStyle};

/// The size the words are shaped and measured at.
const REF: f64 = 100.0;
const MIN_SIZE: f64 = 1.0;
const MAX_SIZE: f64 = 1296.0;
const MAX_LINES: usize = 400;

/// Whether `spec` lays out as Block: horizontal paragraph type with Block on.
pub(crate) fn is_block(spec: &TypeSpec) -> bool {
    spec.block.is_some() && spec.box_bounds.is_some() && spec.path.is_none() && !spec.vertical
}

/// The Block settings a type layer's text descriptor carries, for paragraph
/// type only.
pub(crate) fn tool_block(tool: &TypeTool) -> Option<pictura_core::DynamicBlock> {
    if tool.box_bounds.is_none() || tool.path.is_some() || tool.vertical {
        return None;
    }
    pictura_codec::decode_dynamic_block(&tool.text_desc)
}

/// A word: its first char index in the text, its glyphs shaped at [`REF`],
/// and per-unit-size pens (`pens[k]` before char `k`, `glyph_pens` before
/// each glyph).
struct Word {
    start: usize,
    paragraph: usize,
    glyphs: Vec<ShapedGlyph>,
    glyph_pens: Vec<f64>,
    pens: Vec<f64>,
    unit: f64,
}

/// A laid-out glyph, its baseline pen relative to the origin before the
/// matrix, and the size of its line.
#[derive(Debug, Clone, Copy, PartialEq)]
pub(crate) struct BlockGlyph {
    pub glyph: ShapedGlyph,
    pub u: f64,
    pub v: f64,
    pub size: f64,
}

/// One line: its size, box-local extent (relative to the origin), and the
/// first and last word index it holds.
#[derive(Debug, Clone, Copy, PartialEq)]
pub(crate) struct BlockLine {
    pub size: f64,
    pub left: f64,
    pub width: f64,
    pub top: f64,
    pub baseline: f64,
    pub bottom: f64,
    pub words: (usize, usize),
}

/// The Block layout of a spec.
pub(crate) struct BlockLayout {
    pub lines: Vec<BlockLine>,
    pub glyphs: Vec<BlockGlyph>,
    /// Per char boundary (`chars + 1` of them): the line and the pen `u`.
    pub carets: Vec<(usize, f64)>,
    pub run: RunStyle,
    pub bundled: &'static BundledText,
}

impl BlockLayout {
    /// The smallest line size, the size the layer stores.
    pub fn smallest(&self) -> Option<f64> {
        self.lines.iter().map(|l| l.size).reduce(f64::min)
    }
}

fn reference(c: &CharacterAttrs) -> CharacterAttrs {
    CharacterAttrs {
        size: REF,
        ..c.clone()
    }
}

/// Split `text` into words with their paragraph index; blank paragraphs drop.
fn words(bundled: &BundledText, text: &str, c: &CharacterAttrs) -> Vec<Word> {
    let reference = reference(c);
    let track = f64::from(tracking_step(&reference, REF as f32));
    let mut out = Vec::new();
    let mut paragraph = 0;
    let mut current: Option<(usize, String)> = None;
    let mut flush = |current: &mut Option<(usize, String)>, paragraph: usize| {
        if let Some((start, word)) = current.take() {
            out.push(measure(bundled, start, &word, paragraph, &reference, track));
        }
    };
    for (i, ch) in text.chars().enumerate() {
        if ch == '\r' || ch == '\n' {
            flush(&mut current, paragraph);
            paragraph += 1;
        } else if ch.is_whitespace() {
            flush(&mut current, paragraph);
        } else {
            current.get_or_insert_with(|| (i, String::new())).1.push(ch);
        }
    }
    flush(&mut current, paragraph);
    out
}

fn measure(
    bundled: &BundledText,
    start: usize,
    word: &str,
    paragraph: usize,
    c: &CharacterAttrs,
    track: f64,
) -> Word {
    let glyphs = shape_styled(bundled, word, c);
    let mut glyph_pens = Vec::with_capacity(glyphs.len());
    let mut pen = 0.0;
    for glyph in &glyphs {
        glyph_pens.push(pen / REF);
        pen += f64::from(glyph.advance) + track;
    }
    let unit = pen / REF;
    let offsets: Vec<usize> = word.char_indices().map(|(b, _)| b).collect();
    let mut pens: Vec<f64> = offsets
        .iter()
        .map(|&byte| {
            glyphs
                .iter()
                .zip(&glyph_pens)
                .find(|(g, _)| g.cluster as usize >= byte)
                .map_or(unit, |(_, &p)| p)
        })
        .collect();
    pens.push(unit);
    Word {
        start,
        paragraph,
        glyphs,
        glyph_pens,
        pens,
        unit,
    }
}

/// Greedy lines for a target unit width: a new line at each paragraph and
/// whenever the next word would pass `target`.
fn greedy(words: &[Word], gap: f64, target: f64) -> Vec<(usize, usize)> {
    let mut lines = Vec::new();
    let mut first = 0;
    let mut width = 0.0;
    for (i, word) in words.iter().enumerate() {
        if i > first {
            let wider = width + gap + word.unit;
            if word.paragraph != words[first].paragraph || wider > target {
                lines.push((first, i - 1));
                first = i;
                width = word.unit;
                continue;
            }
            width = wider;
        } else {
            width = word.unit;
        }
    }
    if !words.is_empty() {
        lines.push((first, words.len() - 1));
    }
    lines
}

fn unit_width(words: &[Word], gap: f64, (a, b): (usize, usize)) -> f64 {
    words[a..=b].iter().map(|w| w.unit).sum::<f64>() + gap * (b - a) as f64
}

/// Each line's size before the stack is fitted, and the stack's height.
fn sizes(
    words: &[Word],
    lines: &[(usize, usize)],
    block: pictura_core::DynamicBlock,
    width: f64,
    unit_height: f64,
) -> (Vec<f64>, f64) {
    let gap = block.word_gap / 100.0;
    let sizes: Vec<f64> = lines
        .iter()
        .map(|&line| width / unit_width(words, gap, line).max(1e-9))
        .collect();
    let lead = block.line_gap / 100.0;
    let stack = sizes.iter().map(|s| s * unit_height).sum::<f64>()
        + sizes.iter().skip(1).map(|s| s * lead).sum::<f64>();
    (sizes, stack)
}

/// A candidate break, its line sizes before the fit, the fit, and its score.
struct Candidate {
    score: f64,
    breaks: Vec<(usize, usize)>,
    sizes: Vec<f64>,
    fit: f64,
}

/// Lay out Block `spec`. `None` when it is not Block, has no words, a missing
/// face, or an empty box.
pub(crate) fn layout(spec: &TypeSpec) -> Option<BlockLayout> {
    if !is_block(spec) {
        return None;
    }
    let block = spec.block?;
    let [bl, bt, br, bb] = spec.box_bounds?;
    let (width, height) = (br - bl, bb - bt);
    if !(width > 0.0 && height > 0.0) {
        return None;
    }
    let bundled = face_for(&spec.character.font_family, &spec.character.font_style)?;
    let words = words(bundled, &spec.text, &spec.character);
    if words.is_empty() {
        return None;
    }
    let ascent_unit = f64::from(bundled.ascent(REF as f32)) / REF;
    let descent_unit = f64::from(bundled.descent(REF as f32)) / REF;
    let unit_height = ascent_unit + descent_unit;
    let gap = block.word_gap / 100.0;
    let total = unit_width(&words, gap, (0, words.len() - 1));
    let mut best: Option<Candidate> = None;
    let mut last: Vec<(usize, usize)> = Vec::new();
    for n in 1..=words.len().min(MAX_LINES) {
        let breaks = greedy(&words, gap, total / n as f64 + 1e-9);
        if breaks == last {
            continue;
        }
        let (sizes, stack) = sizes(&words, &breaks, block, width, unit_height);
        let fit = (height / stack).min(1.0);
        let score = fit * fit * stack;
        if best.as_ref().is_none_or(|b| score > b.score * (1.0 + 1e-9)) {
            best = Some(Candidate {
                score,
                breaks: breaks.clone(),
                sizes,
                fit,
            });
        }
        last = breaks;
    }
    let Candidate {
        breaks,
        sizes: line_sizes,
        fit,
        ..
    } = best?;
    let lead = block.line_gap / 100.0;
    let mut lines = Vec::with_capacity(breaks.len());
    let mut glyphs = Vec::new();
    let mut carets = vec![(usize::MAX, 0.0); spec.text.chars().count() + 1];
    let mut top = bt;
    for (index, (&range, &raw)) in breaks.iter().zip(&line_sizes).enumerate() {
        let size = (raw * fit).clamp(MIN_SIZE, MAX_SIZE);
        if index > 0 {
            top += lead * size;
        }
        let line_width = unit_width(&words, gap, range) * size;
        let left = bl + (width - line_width) / 2.0;
        let baseline = top + ascent_unit * size;
        let mut pen = left;
        for word in &words[range.0..=range.1] {
            for (glyph, unit_pen) in word.glyphs.iter().zip(&word.glyph_pens) {
                glyphs.push(BlockGlyph {
                    glyph: *glyph,
                    u: pen + unit_pen * size,
                    v: baseline,
                    size,
                });
            }
            for (k, unit_pen) in word.pens.iter().enumerate() {
                carets[word.start + k] = (index, pen + unit_pen * size);
            }
            pen += (word.unit + gap) * size;
        }
        let bottom = top + unit_height * size;
        lines.push(BlockLine {
            size,
            left,
            width: line_width,
            top,
            baseline,
            bottom,
            words: range,
        });
        top = bottom;
    }
    // Whitespace and breaks between words stand at the end of the word before
    // them (before the first word: at its start).
    let first = carets.iter().copied().find(|c| c.0 != usize::MAX)?;
    let mut previous = first;
    for caret in &mut carets {
        if caret.0 == usize::MAX {
            *caret = previous;
        } else {
            previous = *caret;
        }
    }
    Some(BlockLayout {
        lines,
        glyphs,
        carets,
        run: RunStyle::of(bundled, &reference(&spec.character)),
        bundled,
    })
}

/// A glyph's outline matrix: the reference run scaled to its line, then the
/// spec's linear part.
pub(crate) fn outline_matrix(spec: &TypeSpec, run: &RunStyle, glyph: &BlockGlyph) -> [f32; 4] {
    let mut m = glyph_matrix(run, glyph.glyph.scale * (glyph.size / REF) as f32);
    m[0] *= glyph.glyph.x_scale;
    m[2] *= glyph.glyph.x_scale;
    let a = spec.matrix.map(|v| v as f32);
    [
        a[0] * m[0] + a[2] * m[1],
        a[1] * m[0] + a[3] * m[1],
        a[0] * m[2] + a[2] * m[3],
        a[1] * m[2] + a[3] * m[3],
    ]
}

/// A glyph's baseline pen in document pixels.
pub(crate) fn pen(spec: &TypeSpec, glyph: &BlockGlyph) -> (f64, f64) {
    map(spec, glyph.u, glyph.v)
}

/// Render Block `spec` over `rect`.
pub(crate) fn render(spec: &TypeSpec, rect: PsdRect) -> Option<PixelBuffer> {
    let layout = layout(spec)?;
    let color = spec.rgba().map(|c| f64::from(c) / 255.0);
    let faces = crate::fonts::faces_in_order(layout.bundled);
    let mut out = PixelBuffer::new(rect.width() as u32, rect.height() as u32, 4);
    let mut painted = false;
    for glyph in &layout.glyphs {
        let (x, y) = pen(spec, glyph);
        let fx = x - f64::from(rect.left);
        let fy = y - f64::from(rect.top);
        let (px, py) = (fx.floor(), fy.floor());
        let request = pictura_core::RasterRequest {
            glyph: glyph.glyph.id,
            px_size: layout.run.size,
            subpixel_x: (fx - px) as f32,
            subpixel_y: (py - fy) as f32,
        };
        let face = faces
            .get(glyph.glyph.face as usize)
            .copied()
            .unwrap_or(layout.bundled);
        let matrix = outline_matrix(spec, &layout.run, glyph);
        if let Some(mask) =
            face.rasterizer()
                .rasterize_styled(&request, matrix, layout.run.embolden)
        {
            painted |= blit_glyph(&mut out, &mask, px as i32, py as i32, color);
        }
    }
    painted.then_some(out)
}

/// The caret at every UTF-16 boundary, across its line's ascent and descent;
/// empty when `spec` does not lay out as Block.
pub(crate) fn caret_stops(spec: &TypeSpec) -> Vec<[f64; 4]> {
    let Some(layout) = layout(spec) else {
        return Vec::new();
    };
    let chars: Vec<char> = spec.text.chars().collect();
    let mut stops = Vec::new();
    for (k, &(line, u)) in layout.carets.iter().enumerate() {
        let line = &layout.lines[line];
        let (x0, y0) = map(spec, u, line.top);
        let (x1, y1) = map(spec, u, line.bottom);
        for _ in 0..chars.get(k).map_or(1, |c| c.len_utf16()) {
            stops.push([x0, y0, x1, y1]);
        }
    }
    stops
}

/// Each line's baseline, `[x0, y0, x1, y1]` in document pixels.
pub(crate) fn baselines(spec: &TypeSpec) -> Vec<[f64; 4]> {
    layout(spec).map_or_else(Vec::new, |layout| {
        layout
            .lines
            .iter()
            .map(|line| {
                let (x0, y0) = map(spec, line.left, line.baseline);
                let (x1, y1) = map(spec, line.left + line.width, line.baseline);
                [x0, y0, x1, y1]
            })
            .collect()
    })
}

/// `spec` turned into Block with `block`, sized to fit. Paragraph type keeps
/// its box; point, path, and area type take their layer rect (the path, warp,
/// and matrix dropped). `None` for vertical type or nothing to place.
pub fn apply_block(spec: &TypeSpec, block: pictura_core::DynamicBlock) -> Option<TypeSpec> {
    if spec.vertical {
        return None;
    }
    let mut out = spec.clone();
    if spec.box_bounds.is_none() || spec.path.is_some() {
        let rect = crate::type_placement(spec)?.rect;
        out.origin = (f64::from(rect.left), f64::from(rect.top));
        out.box_bounds = Some([0.0, 0.0, f64::from(rect.width()), f64::from(rect.height())]);
        out.matrix = TypeSpec::IDENTITY;
        out.path = None;
    }
    out.warp = pictura_core::warp::TextWarp::default();
    out.block = Some(block);
    Some(crate::type_dynamic::fit_dynamic(&out).into_owned())
}

/// Free Transform of Block type: a scale without rotation or skew (on an
/// unrotated box) resizes the box about the transformed origin, so the lines
/// refit; `false` leaves the caller to fold `a` into the matrix.
pub(crate) fn transform_box(spec: &mut TypeSpec, a: [f64; 6]) -> bool {
    if !is_block(spec) || spec.matrix != TypeSpec::IDENTITY || a[1] != 0.0 || a[2] != 0.0 {
        return false;
    }
    let Some([l, t, r, b]) = spec.box_bounds else {
        return false;
    };
    let (x0, x1) = (l * a[0], r * a[0]);
    let (y0, y1) = (t * a[3], b * a[3]);
    spec.box_bounds = Some([x0.min(x1), y0.min(y1), x0.max(x1), y0.max(y1)]);
    true
}

#[cfg(test)]
#[path = "type_block/tests.rs"]
mod tests;
