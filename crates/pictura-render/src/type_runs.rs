//! Horizontal type with several character styles (`TypeSpec::runs`).
//!
//! One layout places every glyph; the pixels, caret, baselines, overflow and
//! outlines all read it. A line shares one baseline and takes the largest
//! ascent, descent and leading of its runs. Type with one style never comes
//! here, so its layout and pixels stay those of `text_render::layout_type`.
//!
//! ponytail: CS6's line metrics for mixed type have no oracle here, and kerning
//! and ligatures stop at a run boundary.

use std::ops::Range;

use pictura_core::{
    CharacterAttrs, CharacterOverrides, CharacterRun, PixelBuffer, PsdRect, RasterRequest,
    Rasterizer, ShapedGlyph, TextDirection, TextStyle, TextStyleSheet, TypeSpec,
};
use unicode_bidi::{BidiInfo, Level};

use crate::text_render::{glyph_matrix, BundledText};
use crate::type_box::{flat_rect, TextBox};
use crate::type_justify::{spreads, spreads_last};
use crate::type_layer::{align_factor, compose, leading_px, map, named_run};
use crate::type_paragraph::{wrap_ranges, FIT};
use crate::type_style::{shape_styled_faces, tracking_step, RunStyle};

/// Whether type of this kind can hold several styles.
fn supported(spec: &TypeSpec) -> bool {
    !spec.vertical
        && spec.path.is_none()
        && !crate::type_block::is_block(spec)
        && !crate::type_warp::is_warped(spec)
}

/// Whether `spec` sets by run. Other kinds of type use its first run's style.
pub(crate) fn is_mixed(spec: &TypeSpec) -> bool {
    !spec.runs.is_empty() && supported(spec)
}

/// `spec` with its runs fitted to its text, and none for a kind of type that
/// cannot mix styles.
pub fn fit_type_runs(mut spec: TypeSpec) -> TypeSpec {
    let runs = std::mem::take(&mut spec.runs);
    if let Some(first) = runs.iter().find(|run| run.len > 0) {
        spec.character = first.character.clone();
    }
    if supported(&spec) {
        spec.runs = pictura_core::normalize_runs(runs, &spec.text);
    }
    spec
}

/// Set the fields the saved style `name` defines on every run of `spec`, whose
/// `character` is already resolved, keeping its manual overrides.
pub(crate) fn restyle_runs(
    spec: &mut TypeSpec,
    styles: &TextStyleSheet,
    name: &str,
    paragraph: bool,
) {
    let style = if paragraph {
        styles.paragraph_style(name).map(|style| &style.character)
    } else {
        styles.character_style(name).map(|style| &style.attrs)
    };
    let Some(style) = style else {
        return;
    };
    let kept = spec.overrides.character.clone();
    set_on_runs(spec, style, &kept);
    *spec = fit_type_runs(spec.clone());
}

/// Set the fields `style` holds, except those `kept` sets, on every run.
pub(crate) fn set_on_runs(
    spec: &mut TypeSpec,
    style: &CharacterOverrides,
    kept: &CharacterOverrides,
) {
    for run in &mut spec.runs {
        let family = run.character.font_family.clone();
        style.apply_except(kept, &mut run.character);
        if run.character.font_family != family {
            run.font = None;
        }
    }
}

/// Replace the byte `range` of `spec`'s text; the runs follow.
fn splice_text(spec: &mut TypeSpec, range: Range<usize>, replacement: &str) {
    let units = |text: &str| text.encode_utf16().count();
    pictura_core::splice_runs(
        &mut spec.runs,
        units(&spec.text[..range.start]),
        units(&spec.text[range.clone()]),
        units(replacement),
    );
    spec.text.replace_range(range, replacement);
}

/// Replace the byte ranges `matches` (in text order) of `spec`'s text, each
/// replacement in the style of the characters it stands for.
pub(crate) fn replace_text_ranges(
    spec: &mut TypeSpec,
    matches: &[(usize, usize)],
    replacement: &str,
) {
    for &(start, end) in matches.iter().rev() {
        splice_text(spec, start..end, replacement);
    }
}

/// Set `spec`'s text to `text`: what they share at either end keeps its styles.
pub(crate) fn change_text(spec: &mut TypeSpec, text: &str) {
    let shared = |a: &str, b: &str| -> usize {
        let pairs = a.chars().zip(b.chars());
        pairs
            .take_while(|(x, y)| x == y)
            .map(|(x, _)| x.len_utf8())
            .sum()
    };
    let start = shared(&spec.text, text);
    let (old, new) = (&spec.text[start..], &text[start..]);
    let pairs = old.chars().rev().zip(new.chars().rev());
    let tail: usize = pairs
        .take_while(|(x, y)| x == y)
        .map(|(x, _)| x.len_utf8())
        .sum();
    let end = spec.text.len() - tail;
    splice_text(spec, start..end, &text[start..text.len() - tail]);
}

/// Give the runs that name no face the PostScript name `old`, the layer's
/// stored style, already uses for their family and style.
pub(crate) fn keep_face_names(runs: &mut [CharacterRun], old: &TextStyle) {
    let whole = CharacterRun {
        len: 0,
        font: old.font.clone(),
        character: old.character.clone(),
    };
    let known: Vec<CharacterRun> = std::iter::once(&whole)
        .chain(&old.runs)
        .map(named_run)
        .collect();
    for run in runs.iter_mut().filter(|run| run.font.is_none()) {
        run.font = known
            .iter()
            .find(|k| {
                k.character.font_family == run.character.font_family
                    && k.character.font_style == run.character.font_style
            })
            .and_then(|k| k.font.clone());
    }
}

/// One run's face, paint and metrics.
pub(crate) struct Style {
    face: &'static BundledText,
    faces: Vec<&'static BundledText>,
    pub paint: RunStyle,
    color: [f64; 4],
    c: CharacterAttrs,
    ascent: f32,
    descent: f32,
    leading: f32,
    tracking: f32,
}

impl Style {
    fn of(run: &CharacterRun, auto_leading: f64) -> Option<Self> {
        let c = &run.character;
        let size = c.size as f32;
        if size.is_nan() || size <= 0.0 {
            return None;
        }
        let face = crate::fonts::face_for(&c.font_family, &c.font_style)?;
        Some(Self {
            face,
            faces: crate::fonts::faces_in_order(face),
            paint: RunStyle::of(face, c),
            color: c.rgba().map(|v| f64::from(v) / 255.0),
            ascent: face.ascent(size),
            descent: face.descent(size),
            leading: leading_px(size, c.leading, auto_leading),
            tracking: tracking_step(c, size),
            c: c.clone(),
        })
    }

    pub(crate) fn face(&self, glyph: &Glyph) -> &'static BundledText {
        self.faces.get(glyph.face).copied().unwrap_or(self.face)
    }
}

/// A placed glyph: its pen on its own baseline, relative to the type's origin
/// before the matrix.
pub(crate) struct Glyph {
    pub id: u16,
    face: usize,
    /// Its run, an index into [`Layout::styles`].
    pub style: usize,
    pub x: f32,
    pub y: f32,
    /// The outline transform, as [`glyph_matrix`].
    pub matrix: [f32; 4],
}

struct Line {
    /// Its characters, a range of [`Layout::chars`].
    start: usize,
    end: usize,
    soft: bool,
    glyphs: Vec<Glyph>,
    /// Underline and strikethrough rectangles with their run.
    decorations: Vec<([f32; 4], usize)>,
    /// The caret's x before each character and after the last.
    stops: Vec<f32>,
    baseline: f32,
    ascent: f32,
    descent: f32,
}

/// Mixed type laid out relative to its origin, before the matrix.
pub(crate) struct Layout {
    pub styles: Vec<Style>,
    /// The text's characters, line breaks as `\r`, with their runs.
    chars: Vec<(char, usize)>,
    lines: Vec<Line>,
    /// How many lines fit the box (all, for point type).
    visible: usize,
    /// The glyphs' box in document pixels, and that box grown over hanging and
    /// raised ink.
    pub boxes: (TextBox, TextBox),
}

struct Shaped {
    glyph: ShapedGlyph,
    style: usize,
    /// The character it was shaped from.
    at: usize,
    rtl: bool,
}

/// Shape `chars[start..end]` run by run in visual order, with the paragraph's
/// desired word, letter and glyph spacing applied.
fn shape(
    chars: &[(char, usize)],
    styles: &[Style],
    spec: &TypeSpec,
    (start, end): (usize, usize),
) -> Vec<Shaped> {
    let line = &chars[start..end];
    let text: String = line.iter().map(|(ch, _)| ch).collect();
    let bytes: Vec<usize> = text.char_indices().map(|(i, _)| i).collect();
    let char_at = |byte: usize| bytes.partition_point(|b| *b <= byte).saturating_sub(1);
    let base_rtl = spec.paragraph.direction == TextDirection::Rtl;
    let base = if base_rtl { Level::rtl() } else { Level::ltr() };
    let info = BidiInfo::new(&text, Some(base));
    let levels: Vec<(std::ops::Range<usize>, bool)> = match info.paragraphs.first() {
        Some(paragraph) if base_rtl || info.has_rtl() => {
            let (levels, runs) = info.visual_runs(paragraph, paragraph.range.clone());
            runs.into_iter()
                .map(|run| {
                    let rtl = levels.get(run.start).copied().unwrap_or(base).is_rtl();
                    (run, rtl)
                })
                .collect()
        }
        _ => vec![(0..text.len(), false)],
    };
    let spacing = &spec.paragraph;
    let desired = |v: [f64; 3]| v[1].clamp(v[0], v[2]) as f32;
    let (word, letter, scale) = (
        desired(spacing.word_spacing),
        desired(spacing.letter_spacing),
        desired(spacing.glyph_spacing),
    );
    let mut out = Vec::new();
    for (range, rtl) in levels {
        if range.is_empty() {
            continue;
        }
        let mut pieces = Vec::new();
        let last = char_at(range.end - 1);
        let mut from = char_at(range.start);
        while from <= last {
            let style = line[from].1;
            let to = (from..=last)
                .find(|k| line[*k].1 != style)
                .unwrap_or(last + 1);
            pieces.push((from, to, style));
            from = to;
        }
        if rtl {
            pieces.reverse();
        }
        let direction = if rtl {
            rustybuzz::Direction::RightToLeft
        } else {
            rustybuzz::Direction::LeftToRight
        };
        for (from, to, index) in pieces {
            let style = &styles[index];
            let first = bytes[from];
            let piece = &text[first..bytes.get(to).copied().unwrap_or(text.len())];
            for mut glyph in shape_styled_faces(&style.faces, piece, &style.c, direction) {
                let at = char_at(first + glyph.cluster as usize);
                if line[at].0 == ' ' {
                    glyph.advance *= word;
                }
                glyph.advance = (glyph.advance + letter * style.c.size as f32) * scale;
                glyph.x_scale *= scale;
                out.push(Shaped {
                    glyph,
                    style: index,
                    at: start + at,
                    rtl,
                });
            }
        }
    }
    out
}

fn advance(shaped: &[Shaped], styles: &[Style]) -> f32 {
    shaped
        .iter()
        .map(|s| s.glyph.advance + styles[s.style].tracking)
        .sum()
}

/// Widen a line to `column` as `type_justify::spread_lines` does: word spaces,
/// then letter spacing, then glyph scaling, each up to its maximum. Whether
/// the line now fills the column.
fn spread(
    shaped: &mut [Shaped],
    styles: &[Style],
    chars: &[(char, usize)],
    spec: &TypeSpec,
    column: f32,
) -> bool {
    let is_space = |s: &Shaped| chars[s.at].0 == ' ';
    let mut left = column - advance(shaped, styles);
    if left <= 0.0 || !shaped.iter().any(is_space) {
        return false;
    }
    let p = &spec.paragraph;
    // How far a value may grow from its desired amount to its maximum.
    let room = |v: [f64; 3]| (v[2] - v[1].clamp(v[0], v[2])).max(0.0) as f32;
    let word = p.word_spacing[1].clamp(p.word_spacing[0], p.word_spacing[2]);
    let normal = |s: &Shaped| s.glyph.advance / (word as f32).max(1e-6);
    let grow = |shaped: &mut [Shaped], left: &mut f32, cap: &dyn Fn(&Shaped) -> f32| {
        let total: f32 = shaped.iter().map(cap).sum();
        if total > 0.0 && *left > 0.0 {
            let share = (*left / total).min(1.0);
            for s in shaped.iter_mut() {
                s.glyph.advance += cap(s) * share;
            }
            *left -= total * share;
        }
    };
    let (word_room, letter_room) = (room(p.word_spacing), room(p.letter_spacing));
    grow(shaped, &mut left, &|s| {
        if is_space(s) {
            normal(s) * word_room
        } else {
            0.0
        }
    });
    grow(shaped, &mut left, &|s| {
        letter_room * styles[s.style].c.size as f32
    });
    let glyphs: f32 = shaped.iter().map(|s| s.glyph.advance).sum();
    let desired = p.glyph_spacing[1].clamp(p.glyph_spacing[0], p.glyph_spacing[2]) as f32;
    if left > 0.0 && glyphs > 0.0 && desired > 0.0 {
        let most = p.glyph_spacing[2] as f32 / desired;
        let factor = ((glyphs + left) / glyphs).min(most).max(1.0);
        for s in shaped.iter_mut() {
            s.glyph.advance *= factor;
            s.glyph.x_scale *= factor;
        }
    }
    (column - advance(shaped, styles)).abs() <= 0.01
}

impl Line {
    /// Place `shaped` from `x`, adding its glyphs, decorations and caret stops.
    fn place(&mut self, shaped: &[Shaped], styles: &[Style], end: usize, mut x: f32) {
        // Each cluster's extent, to place the caret between its characters.
        let mut clusters: Vec<(usize, f32, f32, bool)> = Vec::new();
        let mut segment: Option<(usize, f32)> = None;
        for s in shaped {
            let style = &styles[s.style];
            let paint = &style.paint;
            let mut matrix = glyph_matrix(paint, s.glyph.scale);
            matrix[0] *= s.glyph.x_scale;
            matrix[2] *= s.glyph.x_scale;
            self.glyphs.push(Glyph {
                id: s.glyph.id,
                face: s.glyph.face as usize,
                style: s.style,
                x: x + s.glyph.x_offset,
                y: self.baseline - paint.rise - s.glyph.y_offset,
                matrix,
            });
            if segment.is_none_or(|(index, _)| index != s.style) {
                if let Some(done) = segment.replace((s.style, x)) {
                    self.decorate(done, x, styles);
                }
            }
            let next = x + s.glyph.advance + style.tracking;
            match clusters.last_mut() {
                Some(last) if last.0 == s.at => last.2 = next,
                _ => clusters.push((s.at, x, next, s.rtl)),
            }
            x = next;
        }
        if let Some(done) = segment {
            self.decorate(done, x, styles);
        }
        clusters.sort_by_key(|cluster| cluster.0);
        for (i, (at, x0, x1, rtl)) in clusters.iter().enumerate() {
            let until = clusters.get(i + 1).map_or(end, |next| next.0);
            let (lead, trail) = if *rtl { (x1, x0) } else { (x0, x1) };
            let count = (until - at).max(1);
            for k in 0..=count {
                let stop = lead + (trail - lead) * k as f32 / count as f32;
                if let Some(slot) = self.stops.get_mut(at + k - self.start) {
                    *slot = stop;
                }
            }
        }
    }

    fn decorate(&mut self, (index, x0): (usize, f32), x1: f32, styles: &[Style]) {
        let paint = &styles[index].paint;
        let baseline = self.baseline - paint.rise;
        let mut bar = |y: f32, thickness: f32| {
            let rect = [x0, y - thickness / 2.0, x1, y + thickness / 2.0];
            self.decorations.push((rect, index));
        };
        if let Some((offset, thickness)) = paint.underline {
            bar(baseline + offset, thickness);
        }
        if let Some((offset, thickness)) = paint.strike {
            bar(baseline - offset, thickness);
        }
    }
}

/// Lay out mixed type; `None` for one style, a missing face or a non-positive
/// size.
pub(crate) fn layout(spec: &TypeSpec) -> Option<Layout> {
    if !is_mixed(spec) {
        return None;
    }
    let p = &spec.paragraph;
    let styles: Vec<Style> = spec
        .runs
        .iter()
        .map(|run| Style::of(run, p.auto_leading))
        .collect::<Option<_>>()?;
    let mut chars = Vec::new();
    let (mut run, mut left) = (0, spec.runs[0].len);
    for ch in spec.text.chars() {
        while left == 0 && run + 1 < spec.runs.len() {
            run += 1;
            left = spec.runs[run].len;
        }
        chars.push((if ch == '\n' { '\r' } else { ch }, run));
        left = left.saturating_sub(ch.len_utf16());
    }
    let last_run = run;

    let mut hard = Vec::new();
    let mut from = 0;
    for (i, (ch, _)) in chars.iter().enumerate() {
        if *ch == '\r' {
            hard.push((from, i));
            from = i + 1;
        }
    }
    hard.push((from, chars.len()));

    let measure = |a: usize, b: usize| advance(&shape(&chars, &styles, spec, (a, b)), &styles);
    let (start_indent, end_indent) = (p.start_indent as f32, p.end_indent as f32);
    let first_indent = p.first_line_indent as f32;
    let (space_before, space_after) = (p.space_before as f32, p.space_after as f32);
    let overhang = styles
        .iter()
        .map(|s| s.ascent * s.paint.skew + s.paint.embolden)
        .fold(0.0f32, f32::max);
    let inline_size = match spec.box_bounds {
        Some(b) => (b[2] - b[0]) as f32,
        None => {
            hard.iter()
                .map(|(a, b)| measure(*a, *b))
                .fold(0.0, f32::max)
                + overhang
        }
    };
    let factor = align_factor(spec.justification());

    // The box in document pixels. Glyphs sit from its whole-pixel corner, as
    // type with one style does.
    let (ox, oy) = (spec.origin.0 as f32, spec.origin.1 as f32);
    let first_ascent = line_metrics(&chars, &styles, hard[0], last_run).0;
    let (box_left, box_top) = match spec.box_bounds {
        Some(b) => ((spec.origin.0 + b[0]) as f32, (spec.origin.1 + b[1]) as f32),
        None => (ox - inline_size * factor, oy - first_ascent - space_before),
    };
    let corner = flat_rect(box_left, box_top, 0.0, 0.0);
    let (dx, dy) = (
        (f64::from(corner.left) - spec.origin.0) as f32,
        (f64::from(corner.top) - spec.origin.1) as f32,
    );

    let mut lines: Vec<Line> = Vec::new();
    let (mut low, mut high) = (0.0f32, inline_size);
    // The baseline of the line before, from the box's top.
    let mut previous: Option<f32> = None;
    let mut gap = space_before;
    for (index, (a, b)) in hard.iter().copied().enumerate() {
        let pieces = if spec.box_bounds.is_some() {
            let width = inline_size - start_indent - end_indent;
            let whitespace: Vec<bool> = chars[a..b]
                .iter()
                .map(|(ch, _)| ch.is_whitespace())
                .collect();
            wrap_ranges(&whitespace, width - first_indent, width, &|x, y| {
                measure(a + x, a + y)
            })
            .into_iter()
            .map(|(x, y)| (a + x, a + y))
            .collect()
        } else {
            vec![(a, b)]
        };
        let count = pieces.len();
        for (k, (start, end)) in pieces.into_iter().enumerate() {
            let soft = k + 1 < count;
            let (ascent, descent, leading) = line_metrics(&chars, &styles, (start, end), last_run);
            let baseline = match previous {
                Some(before) => before + leading + gap,
                None => ascent + gap,
            };
            previous = Some(baseline);
            gap = 0.0;
            // A soft line's trailing spaces hang past its ink.
            let ink = if soft {
                let spaces = chars[start..end].iter().rev();
                end - spaces.take_while(|(ch, _)| ch.is_whitespace()).count()
            } else {
                end
            };
            let extra = if k == 0 { first_indent } else { 0.0 };
            let extent = inline_size - start_indent - end_indent - extra;
            let mut shaped = shape(&chars, &styles, spec, (start, ink));
            let justified = spreads(p.justify) && spec.box_bounds.is_some();
            let wants = justified && (soft || spreads_last(p.justify));
            let spread = wants && spread(&mut shaped, &styles, &chars, spec, extent);
            let width = advance(&shaped, &styles);
            let shift = if spread || (justified && soft) {
                start_indent + extra
            } else {
                start_indent + extra + (extent - width) * factor
            };
            low = low.min(shift);
            high = high.max(shift + width);
            let mut line = Line {
                start,
                end,
                soft,
                glyphs: Vec::new(),
                decorations: Vec::new(),
                stops: vec![dx + shift; end - start + 1],
                baseline: dy + baseline,
                ascent,
                descent,
            };
            line.place(&shaped, &styles, ink, dx + shift);
            if ink < end {
                let tail = shape(&chars, &styles, spec, (ink, end));
                let rtl = p.direction == TextDirection::Rtl;
                let x = if rtl {
                    shift - advance(&tail, &styles)
                } else {
                    shift + width
                };
                let decorated = line.decorations.len();
                line.place(&tail, &styles, end, dx + x);
                line.decorations.truncate(decorated);
            }
            lines.push(line);
        }
        gap = space_after;
        if index + 1 < hard.len() {
            gap += space_before;
        }
    }

    let bottom = lines.last().map_or(0.0, |line| line.baseline - dy);
    let last_descent = lines.last().map_or(0.0, |line| line.descent);
    let (visible, layout_box, grown) = match spec.box_bounds {
        Some(b) => {
            let height = (b[3] - b[1]) as f32;
            let fits = |line: &&Line| line.baseline - dy + line.descent <= height + FIT;
            let layout_box = (box_left, box_top, inline_size, height);
            (
                lines.iter().take_while(fits).count(),
                layout_box,
                layout_box,
            )
        }
        None => {
            // Ink can rise above the first line or hang below the last.
            let mut above = 0.0f32;
            let mut below = last_descent + space_after;
            for line in &lines {
                for (_, style) in &chars[line.start..line.end] {
                    let s = &styles[*style];
                    let size = s.paint.size;
                    let top = line.baseline - dy - s.paint.rise - s.face.ascent(size);
                    above = above.max(-top);
                    let mut hang = s.face.descent(size);
                    if let Some((offset, thickness)) = s.paint.underline {
                        hang = hang.max(offset + thickness / 2.0);
                    }
                    below = below.max(line.baseline - dy - s.paint.rise + hang - bottom);
                }
            }
            let height = bottom + last_descent + space_after;
            (
                lines.len(),
                (box_left, box_top, inline_size, height),
                (
                    box_left + low,
                    box_top - above,
                    high - low,
                    above + bottom + below,
                ),
            )
        }
    };
    Some(Layout {
        styles,
        chars,
        lines,
        visible,
        boxes: (layout_box, grown),
    })
}

/// A line's ascent, descent and leading: the largest of its runs', or those of
/// the style at its position when it is empty.
fn line_metrics(
    chars: &[(char, usize)],
    styles: &[Style],
    (start, end): (usize, usize),
    last_run: usize,
) -> (f32, f32, f32) {
    let empty = [(' ', chars.get(start).map_or(last_run, |(_, run)| *run))];
    let line = if start == end {
        &empty[..]
    } else {
        &chars[start..end]
    };
    line.iter()
        .map(|(_, run)| &styles[*run])
        .fold((0.0, 0.0, 0.0), |(a, d, l): (f32, f32, f32), s| {
            (a.max(s.ascent), d.max(s.descent), l.max(s.leading))
        })
}

impl Layout {
    /// The glyphs of the lines that fit.
    pub(crate) fn glyphs(&self) -> impl Iterator<Item = &Glyph> {
        self.lines[..self.visible].iter().flat_map(|l| &l.glyphs)
    }

    /// The underline and strikethrough rectangles of the lines that fit.
    pub(crate) fn decorations(&self) -> impl Iterator<Item = &([f32; 4], usize)> {
        self.lines[..self.visible]
            .iter()
            .flat_map(|l| &l.decorations)
    }

    pub(crate) fn overflows(&self) -> bool {
        self.visible < self.lines.len()
    }

    /// `type_caret::type_caret_stops` for mixed type. A caret spans its line,
    /// so a selection across sizes is one band.
    pub(crate) fn caret_stops(&self, spec: &TypeSpec) -> Vec<[f64; 4]> {
        let mut out = Vec::new();
        for line in &self.lines {
            let count = line.end - line.start + usize::from(!line.soft);
            for (k, x) in line.stops.iter().take(count).enumerate() {
                let at = |y: f32| map(spec, f64::from(*x), f64::from(y));
                let top = at(line.baseline - line.ascent);
                let bottom = at(line.baseline + line.descent);
                let ch = self
                    .chars
                    .get(line.start + k)
                    .filter(|_| k < line.end - line.start);
                for _ in 0..ch.map_or(1, |(ch, _)| ch.len_utf16()) {
                    out.push([top.0, top.1, bottom.0, bottom.1]);
                }
            }
        }
        out
    }

    /// `type_caret::type_baselines` for mixed type.
    pub(crate) fn baselines(&self, spec: &TypeSpec) -> Vec<[f64; 4]> {
        let inked = |line: &&Line| {
            let text = &self.chars[line.start..line.end];
            text.iter().any(|(ch, _)| !ch.is_whitespace())
        };
        self.lines[..self.visible]
            .iter()
            .filter(inked)
            .map(|line| {
                let at = |x: f32| map(spec, f64::from(x), f64::from(line.baseline));
                let (a, b) = (at(line.stops[0]), at(line.stops[line.end - line.start]));
                [a.0, a.1, b.0, b.1]
            })
            .collect()
    }
}

/// Paint mixed type over `rect`, its placement rect.
pub(crate) fn render(spec: &TypeSpec, rect: PsdRect) -> Option<PixelBuffer> {
    let layout = layout(spec)?;
    let mut out = PixelBuffer::zeroed(rect.width() as u32, rect.height() as u32, 4);
    let to_rect = |x: f32, y: f32| {
        let (dx, dy) = map(spec, f64::from(x), f64::from(y));
        (
            (dx - f64::from(rect.left)) as f32,
            (dy - f64::from(rect.top)) as f32,
        )
    };
    let m = spec.matrix.map(|v| v as f32);
    let mut painted = false;
    for glyph in layout.glyphs() {
        let style = &layout.styles[glyph.style];
        let (fx, fy) = to_rect(glyph.x, glyph.y);
        let (px, py) = (fx.floor(), fy.floor());
        let request = RasterRequest {
            glyph: glyph.id,
            px_size: style.paint.size,
            subpixel_x: fx - px,
            subpixel_y: py - fy,
        };
        let rasterizer = style.face(glyph).rasterizer();
        let matrix = compose(m, glyph.matrix);
        let mask = if matrix == [1.0, 0.0, 0.0, 1.0] && style.paint.embolden == 0.0 {
            rasterizer.rasterize(&request)
        } else {
            rasterizer.rasterize_styled(&request, matrix, style.paint.embolden)
        };
        let Some(mask) = mask else { continue };
        let left = px as i32 + mask.left;
        let top = py as i32 - (mask.height as i32 + mask.top);
        for (i, coverage) in mask.coverage.iter().enumerate() {
            let x = left + (i as u32 % mask.width) as i32;
            let y = top + (i as u32 / mask.width) as i32;
            painted |= cover(&mut out, (x, y), *coverage, style.color);
        }
    }
    for (bar, index) in layout.decorations() {
        let color = layout.styles[*index].color;
        painted |= crate::type_decor::fill_mapped(&mut out, *bar, to_rect, color);
    }
    painted.then_some(out)
}

/// Raise the pixel at `(x, y)` to `coverage`. The higher coverage keeps its
/// color, so one run's soft edge does not tint its neighbour.
fn cover(out: &mut PixelBuffer, (x, y): (i32, i32), coverage: u8, color: [f64; 4]) -> bool {
    if coverage == 0 || x < 0 || y < 0 || x >= out.width as i32 || y >= out.height as i32 {
        return false;
    }
    let n = out.pixel_count();
    let index = y as usize * out.width as usize + x as usize;
    if coverage >= out.data[3 * n + index] {
        for (channel, value) in color.iter().take(3).enumerate() {
            out.data[channel * n + index] = (f64::from(coverage) * value).round() as u8;
        }
        out.data[3 * n + index] = coverage;
    }
    true
}

/// `type_paragraph::type_to_point` for mixed type.
pub(crate) fn to_point(spec: &TypeSpec) -> Option<TypeSpec> {
    let b = spec.box_bounds?;
    let layout = layout(spec)?;
    let mut text = String::new();
    let mut runs: Vec<CharacterRun> = Vec::new();
    let mut push = |ch: char, run: usize| {
        text.push(ch);
        runs.push(CharacterRun {
            len: ch.len_utf16(),
            ..spec.runs[run].clone()
        });
    };
    let lines = &layout.lines[..layout.visible];
    for (i, line) in lines.iter().enumerate() {
        let mut chars = &layout.chars[line.start..line.end];
        while let Some(((ch, _), rest)) = chars.split_last().filter(|_| line.soft) {
            if !ch.is_whitespace() {
                break;
            }
            chars = rest;
        }
        for (ch, run) in chars {
            push(*ch, *run);
        }
        if i + 1 < lines.len() {
            push(
                '\r',
                layout.chars[line.end.saturating_sub(1).max(line.start)].1,
            );
        }
    }
    let first = lines.first().map_or(0.0, |line| f64::from(line.ascent));
    let factor = f64::from(align_factor(spec.justification()));
    let (u, v) = (
        b[0] + (b[2] - b[0]) * factor,
        b[1] + first + spec.paragraph.space_before,
    );
    Some(fit_type_runs(TypeSpec {
        text,
        runs,
        origin: map(spec, u, v),
        box_bounds: None,
        ..spec.clone()
    }))
}

#[cfg(test)]
mod tests;
