//! The from-scratch EngineData of a new type layer, in the key layout of a
//! Photoshop CC 2015 type layer (#1781): only Photoshop's keys, with its
//! spellings, value kinds and nesting. Photoshop rasterizes a type layer whose
//! EngineData it cannot read, so nothing here may drift from that layout;
//! `tests/fixtures/photoshop_type_layout.txt` pins it. Data Pictura models
//! beyond it lives in the text descriptor's private `picturaTypeStyle`.

use pictura_core::{CharacterAttrs, Composer, KerningMode, Leading, TypeSpec};

use super::{engine_body, font_baseline, font_caps, written_runs, LANGUAGE_INDEX_DEFAULT};
use crate::encode_engine_data;

/// The first face's index in the written `/FontSet`, after `AdobeInvisFont`.
const FACE_INDEX: usize = 1;

/// Photoshop's two kinsoku (East Asian line-breaking) sets: name, NoStart,
/// NoEnd, Keep, Hanging.
const KINSOKU_SETS: [[&str; 5]; 2] = [
    [
        "PhotoshopKinsokuHard",
        "\u{3001}\u{3002}\u{ff0c}\u{ff0e}\u{30fb}\u{ff1a}\u{ff1b}\u{ff1f}\u{ff01}\u{30fc}\u{2015}\u{2019}\u{201d}\u{ff09}\u{3015}\u{ff3d}\u{ff5d}\u{3009}\u{300b}\u{300d}\u{300f}\u{3011}\u{30fd}\u{30fe}\u{309d}\u{309e}\u{3005}\u{3041}\u{3043}\u{3045}\u{3047}\u{3049}\u{3063}\u{3083}\u{3085}\u{3087}\u{308e}\u{30a1}\u{30a3}\u{30a5}\u{30a7}\u{30a9}\u{30c3}\u{30e3}\u{30e5}\u{30e7}\u{30ee}\u{30f5}\u{30f6}\u{309b}\u{309c}?!)]},.:;\u{2103}\u{2109}\u{a2}\u{ff05}\u{2030}",
        "\u{2018}\u{201c}\u{ff08}\u{3014}\u{ff3b}\u{ff5b}\u{3008}\u{300a}\u{300c}\u{300e}\u{3010}([{\u{ffe5}\u{ff04}\u{a3}\u{ff20}\u{a7}\u{3012}\u{ff03}",
        "\u{2015}\u{2025}",
        "\u{3001}\u{3002}.,",
    ],
    [
        "PhotoshopKinsokuSoft",
        "\u{3001}\u{3002}\u{ff0c}\u{ff0e}\u{30fb}\u{ff1a}\u{ff1b}\u{ff1f}\u{ff01}\u{2019}\u{201d}\u{ff09}\u{3015}\u{ff3d}\u{ff5d}\u{3009}\u{300b}\u{300d}\u{300f}\u{3011}\u{30fd}\u{30fe}\u{309d}\u{309e}\u{3005}",
        "\u{2018}\u{201c}\u{ff08}\u{3014}\u{ff3b}\u{ff5b}\u{3008}\u{300a}\u{300c}\u{300e}\u{3010}",
        "\u{2015}\u{2025}",
        "\u{3001}\u{3002}.,",
    ],
];

/// Assembles the dump as raw bytes: string values are binary UTF-16.
struct Dump {
    out: Vec<u8>,
}

impl Dump {
    fn line(&mut self, depth: usize, text: &str) {
        self.out.extend(std::iter::repeat_n(b'\t', depth));
        self.out.extend_from_slice(text.as_bytes());
        self.out.push(b'\n');
    }

    fn open(&mut self, depth: usize, name: &str) {
        self.line(depth, name);
        self.line(depth, "<<");
    }

    fn close(&mut self, depth: usize) {
        self.line(depth, ">>");
    }

    /// `key (…)` with the value as BOM-led UTF-16BE, `(`, `)` and `\` escaped.
    fn string(&mut self, depth: usize, key: &str, text: &str) {
        self.out.extend(std::iter::repeat_n(b'\t', depth));
        self.out.extend_from_slice(key.as_bytes());
        self.out.extend_from_slice(b" (\xFE\xFF");
        for unit in text.encode_utf16() {
            for byte in unit.to_be_bytes() {
                if matches!(byte, b'(' | b')' | b'\\') {
                    self.out.push(b'\\');
                }
                self.out.push(byte);
            }
        }
        self.out.extend_from_slice(b")\n");
    }
}

pub(super) fn skeleton_engine_data(spec: &TypeSpec, font_name: Option<&str>) -> Vec<u8> {
    let body = engine_body(&spec.text);
    let runs = written_runs(spec, font_name, &body);
    let mut fonts: Vec<&str> = Vec::new();
    for (_, font, _) in &runs {
        if !fonts.contains(&font.as_str()) {
            fonts.push(font);
        }
    }
    let mut d = Dump {
        out: b"\n\n".to_vec(),
    };
    d.line(0, "<<");
    d.open(1, "/EngineDict");
    d.open(2, "/Editor");
    d.string(3, "/Text", &body);
    d.close(2);
    paragraph_run(&mut d, spec, &body);
    style_run(&mut d, &runs, &fonts);
    grid_info(&mut d);
    d.line(
        2,
        &format!("/AntiAlias {}", spec.character.anti_alias.index()),
    );
    d.line(
        2,
        &format!(
            "/UseFractionalGlyphWidths {}",
            spec.character.fractional_widths
        ),
    );
    if let Ok(shape) = encode_engine_data(&crate::type_shape::rendered(
        spec.box_bounds,
        spec.paragraph.direction.index(),
    )) {
        d.line(2, &format!("/Rendered {}", String::from_utf8_lossy(&shape)));
    }
    d.close(1);
    // `ResourceDict` is what this layer uses, `DocumentResources` what the
    // document offers; identical is right for a lone text layer.
    for name in ["/ResourceDict", "/DocumentResources"] {
        d.open(1, name);
        resources(&mut d, spec, &fonts);
        d.close(1);
    }
    d.close(0);
    // An even length keeps the `TySh` block aligned without a padding byte.
    if d.out.len() % 2 == 1 {
        d.out.push(b'\n');
    }
    d.out
}

fn adjustments(d: &mut Dump, depth: usize) {
    d.open(depth, "/Adjustments");
    d.line(depth + 1, "/Axis [ 1.0 0.0 1.0 ]");
    d.line(depth + 1, "/XY [ 0.0 0.0 ]");
    d.close(depth);
}

fn paragraph_run(d: &mut Dump, spec: &TypeSpec, body: &str) {
    d.open(2, "/ParagraphRun");
    d.open(3, "/DefaultRunData");
    d.open(4, "/ParagraphSheet");
    d.line(5, "/DefaultStyleSheet 0");
    d.open(5, "/Properties");
    d.close(5);
    d.close(4);
    adjustments(d, 4);
    d.close(3);
    let lengths = super::paragraph_lengths(body);
    d.line(3, "/RunArray [");
    for _ in &lengths {
        d.line(4, "<<");
        d.open(5, "/ParagraphSheet");
        d.string(6, "/Name", "Basic Paragraph");
        d.line(6, "/DefaultStyleSheet 0");
        paragraph_properties(d, 6, spec);
        d.close(5);
        adjustments(d, 5);
        d.line(4, ">>");
    }
    d.line(3, "]");
    d.line(3, &format!("/RunLengthArray [ {} ]", join(&lengths)));
    d.line(3, "/IsJoinable 1");
    d.close(2);
}

fn paragraph_properties(d: &mut Dump, depth: usize, spec: &TypeSpec) {
    let p = &spec.paragraph;
    let triplet = |v: [f64; 3]| format!("[ {} {} {} ]", number(v[0]), number(v[1]), number(v[2]));
    d.open(depth, "/Properties");
    for line in [
        format!("/Justification {}", p.justify.index()),
        format!("/FirstLineIndent {}", number(p.first_line_indent)),
        format!("/StartIndent {}", number(p.start_indent)),
        format!("/EndIndent {}", number(p.end_indent)),
        format!("/SpaceBefore {}", number(p.space_before)),
        format!("/SpaceAfter {}", number(p.space_after)),
        format!("/AutoHyphenate {}", p.hyphenate),
        format!("/HyphenatedWordSize {}", p.hyphenate_word_size),
        format!("/PreHyphen {}", p.hyphenate_pre),
        format!("/PostHyphen {}", p.hyphenate_post),
        format!("/ConsecutiveHyphens {}", p.hyphen_limit),
        format!("/Zone {}", number(p.hyphenation_zone)),
        format!("/WordSpacing {}", triplet(p.word_spacing)),
        format!("/LetterSpacing {}", triplet(p.letter_spacing)),
        format!("/GlyphSpacing {}", triplet(p.glyph_spacing)),
        format!("/AutoLeading {}", number(p.auto_leading / 100.0)),
        "/LeadingType 0".into(),
        format!("/Hanging {}", p.hanging),
        "/Burasagari false".into(),
        "/KinsokuOrder 0".into(),
        format!("/EveryLineComposer {}", p.composer == Composer::EveryLine),
    ] {
        d.line(depth + 1, &line);
    }
    d.close(depth);
}

fn style_run(d: &mut Dump, runs: &[(usize, String, &CharacterAttrs)], fonts: &[&str]) {
    d.open(2, "/StyleRun");
    d.open(3, "/DefaultRunData");
    d.open(4, "/StyleSheet");
    d.open(5, "/StyleSheetData");
    d.close(5);
    d.close(4);
    d.close(3);
    d.line(3, "/RunArray [");
    for (_, font, c) in runs {
        let face = fonts.iter().position(|name| name == font).unwrap_or(0);
        d.line(4, "<<");
        d.open(5, "/StyleSheet");
        style_sheet_data(d, 6, c, FACE_INDEX + face);
        d.close(5);
        d.line(4, ">>");
    }
    d.line(3, "]");
    let lengths: Vec<usize> = runs.iter().map(|(len, ..)| *len).collect();
    d.line(3, &format!("/RunLengthArray [ {} ]", join(&lengths)));
    d.line(3, "/IsJoinable 2");
    d.close(2);
}

/// One `/StyleSheetData`, with Photoshop's keys in its order.
fn style_sheet_data(d: &mut Dump, depth: usize, c: &CharacterAttrs, face: usize) {
    let (auto_kerning, kerning) = match c.kerning {
        KerningMode::Manual(value) => (false, value),
        // ponytail: EngineData has no groundable Optical key; it reopens as Metrics.
        KerningMode::Metrics | KerningMode::Optical => (true, 0),
    };
    let (auto_leading, leading) = match c.leading {
        Leading::Auto => (true, c.size * 1.2),
        Leading::Fixed(value) => (false, value),
    };
    d.open(depth, "/StyleSheetData");
    for line in [
        format!("/Font {face}"),
        format!("/FontSize {}", number(c.size)),
        format!("/FauxBold {}", c.faux_bold),
        format!("/FauxItalic {}", c.faux_italic),
        format!("/AutoLeading {auto_leading}"),
        format!("/Leading {}", number(leading)),
        format!("/HorizontalScale {}", number(c.horizontal_scale / 100.0)),
        format!("/VerticalScale {}", number(c.vertical_scale / 100.0)),
        format!("/Tracking {}", c.tracking.round() as i64),
        format!("/AutoKerning {auto_kerning}"),
        format!("/Kerning {kerning}"),
        format!("/BaselineShift {}", number(c.baseline_shift)),
        format!("/FontCaps {}", font_caps(c)),
        format!("/FontBaseline {}", font_baseline(c)),
        format!("/Underline {}", c.underline),
        format!("/Strikethrough {}", c.strikethrough),
        format!("/Ligatures {}", c.standard_ligatures),
        format!("/DLigatures {}", c.discretionary_ligatures),
        "/BaselineDirection 2".into(),
        format!("/Tsume {}", number(c.tsume)),
        "/StyleRunAlignment 2".into(),
        format!("/Language {LANGUAGE_INDEX_DEFAULT}"),
        "/NoBreak false".into(),
    ] {
        d.line(depth + 1, &line);
    }
    d.open(depth + 1, "/FillColor");
    // Type 1 is RGB; the values run alpha first, as fractions.
    d.line(depth + 2, "/Type 1");
    let [a, r, g, b] = c.fill_color.map(number);
    d.line(depth + 2, &format!("/Values [ {a} {r} {g} {b} ]"));
    d.close(depth + 1);
    d.open(depth + 1, "/StrokeColor");
    d.line(depth + 2, "/Type 1");
    d.line(depth + 2, "/Values [ 1.0 0.0 0.0 0.0 ]");
    d.close(depth + 1);
    for line in [
        "/FillFlag true",
        "/StrokeFlag false",
        "/FillFirst true",
        "/YUnderline 1",
        "/OutlineWidth 1.0",
        "/CharacterDirection 0",
        "/HindiNumbers false",
        "/Kashida 1",
        "/DiacriticPos 2",
    ] {
        d.line(depth + 1, line);
    }
    d.close(depth);
}

fn grid_info(d: &mut Dump) {
    d.open(2, "/GridInfo");
    d.line(3, "/GridIsOn false");
    d.line(3, "/ShowGrid false");
    d.line(3, "/GridSize 18.0");
    d.line(3, "/GridLeading 22.0");
    for name in ["/GridColor", "/GridLeadingFillColor"] {
        d.open(3, name);
        d.line(4, "/Type 1");
        d.line(4, "/Values [ 0.0 0.0 0.0 1.0 ]");
        d.close(3);
    }
    d.line(3, "/AlignLineHeightToGridFlags false");
    d.close(2);
}

fn resources(d: &mut Dump, spec: &TypeSpec, fonts: &[&str]) {
    d.line(2, "/KinsokuSet [");
    for [name, no_start, no_end, keep, hanging] in KINSOKU_SETS {
        d.line(3, "<<");
        d.string(4, "/Name", name);
        d.string(4, "/NoStart", no_start);
        d.string(4, "/NoEnd", no_end);
        d.string(4, "/Keep", keep);
        d.string(4, "/Hanging", hanging);
        d.line(3, ">>");
    }
    d.line(2, "]");
    d.line(2, "/MojiKumiSet [");
    for n in 1..=4 {
        d.line(3, "<<");
        d.string(4, "/InternalName", &format!("Photoshop6MojiKumiSet{n}"));
        d.line(3, ">>");
    }
    d.line(2, "]");
    d.line(2, "/TheNormalStyleSheet 0");
    d.line(2, "/TheNormalParagraphSheet 0");
    d.line(2, "/ParagraphSheetSet [");
    d.line(3, "<<");
    d.string(4, "/Name", "Normal RGB");
    d.line(4, "/DefaultStyleSheet 0");
    paragraph_properties(d, 4, spec);
    d.line(3, ">>");
    d.line(2, "]");
    d.line(2, "/StyleSheetSet [");
    d.line(3, "<<");
    d.string(4, "/Name", "Normal RGB");
    style_sheet_data(d, 4, &spec.character, FACE_INDEX);
    d.line(3, ">>");
    d.line(2, "]");
    d.line(2, "/FontSet [");
    // ponytail: `/FontType 0` follows the reference for every face; whether it
    // distinguishes OpenType from TrueType is unconfirmed.
    for name in std::iter::once("AdobeInvisFont").chain(fonts.iter().copied()) {
        d.line(3, "<<");
        d.string(4, "/Name", name);
        d.line(4, "/Script 0");
        d.line(4, "/FontType 0");
        d.line(4, "/Synthetic 0");
        d.line(3, ">>");
    }
    d.line(2, "]");
    d.line(2, "/SuperscriptSize .583");
    d.line(2, "/SuperscriptPosition .333");
    d.line(2, "/SubscriptSize .583");
    d.line(2, "/SubscriptPosition .333");
    d.line(2, "/SmallCapSize .7");
}

fn join(values: &[usize]) -> String {
    values
        .iter()
        .map(usize::to_string)
        .collect::<Vec<_>>()
        .join(" ")
}

/// A real with its decimal point: an integer without one is another type to
/// the engine.
fn number(value: f64) -> String {
    // Four decimals: a colour channel is a multiple of 1/255, which two
    // decimals cannot carry back to the same byte.
    let text = format!("{value:.4}");
    let trimmed = text.trim_end_matches('0');
    if trimmed.ends_with('.') {
        format!("{trimmed}0")
    } else {
        trimmed.to_string()
    }
}
