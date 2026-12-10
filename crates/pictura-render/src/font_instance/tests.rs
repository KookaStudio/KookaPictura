use pictura_core::{RasterRequest, Rasterizer};
use rustybuzz::ttf_parser::{GlyphId, OutlineBuilder};

use crate::fonts::{face_for, font_family, font_postscript_name, register_font};

/// A minimal variable TrueType font: one `wght` axis (100–400–900), a bar
/// glyph for "I" whose right edge moves 200 units out at the axis maximum,
/// and Regular (400) and Bold (700) named instances without PostScript name
/// IDs. Its family is `prefix`, and its default PostScript name
/// `<prefix>-Regular`.
fn generated_variable_font(prefix: &str) -> Vec<u8> {
    fn be16(out: &mut Vec<u8>, v: u16) {
        out.extend_from_slice(&v.to_be_bytes());
    }
    fn be32(out: &mut Vec<u8>, v: u32) {
        out.extend_from_slice(&v.to_be_bytes());
    }
    fn fixed(out: &mut Vec<u8>, v: f32) {
        be32(out, (v * 65536.0) as i32 as u32);
    }

    let mut head = Vec::new();
    be32(&mut head, 0x0001_0000);
    be32(&mut head, 0x0001_0000);
    be32(&mut head, 0);
    be32(&mut head, 0x5F0F_3CF5);
    be16(&mut head, 0);
    be16(&mut head, 1000);
    head.extend_from_slice(&[0; 16]);
    for v in [100u16, 0, 200, 700] {
        be16(&mut head, v);
    }
    be16(&mut head, 0);
    be16(&mut head, 8);
    be16(&mut head, 2);
    be16(&mut head, 1); // long loca
    be16(&mut head, 0);

    let mut hhea = Vec::new();
    be32(&mut hhea, 0x0001_0000);
    for v in [800i16, -200, 0] {
        be16(&mut hhea, v as u16);
    }
    be16(&mut hhea, 600);
    for v in [0u16, 0, 200, 1, 0, 0, 0, 0, 0, 0, 0] {
        be16(&mut hhea, v);
    }
    be16(&mut hhea, 2);

    let mut maxp = Vec::new();
    be32(&mut maxp, 0x0001_0000);
    for v in [2u16, 4, 1, 0, 0, 2, 0, 0, 0, 0, 0, 0, 0, 0] {
        be16(&mut maxp, v);
    }

    let mut hmtx = Vec::new();
    for v in [500u16, 0, 300, 100] {
        be16(&mut hmtx, v);
    }

    let mut cmap = Vec::new();
    be16(&mut cmap, 0);
    be16(&mut cmap, 1);
    be16(&mut cmap, 3);
    be16(&mut cmap, 1);
    be32(&mut cmap, 12);
    for v in [4u16, 32, 0, 4, 4, 1, 0, 0x49, 0xFFFF, 0, 0x49, 0xFFFF] {
        be16(&mut cmap, v);
    }
    be16(&mut cmap, 1u16.wrapping_sub(0x49));
    for v in [1u16, 0, 0] {
        be16(&mut cmap, v);
    }

    let mut glyf = Vec::new();
    for v in [1i16, 100, 0, 200, 700, 3, 0] {
        be16(&mut glyf, v as u16);
    }
    glyf.extend_from_slice(&[1, 1, 1, 1]);
    for v in [100i16, 100, 0, -100, 0, 0, 700, 0] {
        be16(&mut glyf, v as u16);
    }
    let mut loca = Vec::new();
    for v in [0u32, 0, glyf.len() as u32] {
        be32(&mut loca, v);
    }

    let full = format!("{prefix} Regular");
    let postscript = format!("{prefix}-Regular");
    let names: [(u16, &str); 6] = [
        (1, prefix),
        (2, "Regular"),
        (4, &full),
        (6, &postscript),
        (256, "Regular"),
        (257, "Bold"),
    ];
    let mut name = Vec::new();
    let mut strings = Vec::new();
    be16(&mut name, 0);
    be16(&mut name, names.len() as u16);
    be16(&mut name, 6 + 12 * names.len() as u16);
    for (id, text) in names {
        let utf16: Vec<u8> = text.encode_utf16().flat_map(u16::to_be_bytes).collect();
        for v in [3u16, 1, 0x409, id, utf16.len() as u16, strings.len() as u16] {
            be16(&mut name, v);
        }
        strings.extend(utf16);
    }
    name.extend(strings);

    let mut post = Vec::new();
    be32(&mut post, 0x0003_0000);
    post.extend_from_slice(&[0; 28]);

    let mut fvar = Vec::new();
    for v in [1u16, 0, 16, 2, 1, 20, 2, 8] {
        be16(&mut fvar, v);
    }
    fvar.extend_from_slice(b"wght");
    for v in [100.0, 400.0, 900.0] {
        fixed(&mut fvar, v);
    }
    be16(&mut fvar, 0);
    be16(&mut fvar, 2);
    for (subfamily, weight) in [(256u16, 400.0), (257, 700.0)] {
        be16(&mut fvar, subfamily);
        be16(&mut fvar, 0);
        fixed(&mut fvar, weight);
    }

    // One tuple at the axis maximum, private point numbers "all points"
    // (four outline + four phantom), x deltas as words, y deltas zero.
    let mut data = vec![0u8, 0x47];
    for v in [0i16, 200, 200, 0, 0, 200, 0, 0] {
        data.extend_from_slice(&v.to_be_bytes());
    }
    data.push(0x87);
    let mut variation = Vec::new();
    be16(&mut variation, 1);
    be16(&mut variation, 10);
    be16(&mut variation, data.len() as u16);
    be16(&mut variation, 0xA000);
    be16(&mut variation, 0x4000);
    variation.extend(data);
    if variation.len() % 2 == 1 {
        variation.push(0);
    }
    let mut gvar = Vec::new();
    be16(&mut gvar, 1);
    be16(&mut gvar, 0);
    be16(&mut gvar, 1);
    be16(&mut gvar, 0);
    be32(&mut gvar, 28);
    be16(&mut gvar, 2);
    be16(&mut gvar, 0);
    be32(&mut gvar, 28);
    for v in [0u16, 0, variation.len() as u16 / 2] {
        be16(&mut gvar, v);
    }
    be16(&mut gvar, 0);
    gvar.extend(variation);

    let tables: [(&[u8; 4], Vec<u8>); 11] = [
        (b"cmap", cmap),
        (b"fvar", fvar),
        (b"glyf", glyf),
        (b"gvar", gvar),
        (b"head", head),
        (b"hhea", hhea),
        (b"hmtx", hmtx),
        (b"loca", loca),
        (b"maxp", maxp),
        (b"name", name),
        (b"post", post),
    ];
    let mut out = Vec::new();
    be32(&mut out, 0x0001_0000);
    be16(&mut out, tables.len() as u16);
    for v in [128u16, 3, 48] {
        be16(&mut out, v);
    }
    let mut offset = 12 + 16 * tables.len();
    for (tag, data) in &tables {
        out.extend_from_slice(*tag);
        be32(&mut out, 0);
        be32(&mut out, offset as u32);
        be32(&mut out, data.len() as u32);
        offset += data.len().div_ceil(4) * 4;
    }
    for (_, data) in &tables {
        out.extend_from_slice(data);
        out.resize(out.len().div_ceil(4) * 4, 0);
    }
    out
}

const BAR: u16 = 1;

fn coverage(family: &str, style: &str) -> u64 {
    let face = face_for(family, style).expect("face");
    let mask = face
        .rasterizer()
        .rasterize(&RasterRequest {
            glyph: BAR,
            px_size: 100.0,
            subpixel_x: 0.0,
            subpixel_y: 0.0,
        })
        .expect("bar renders");
    mask.coverage.iter().map(|&c| u64::from(c)).sum()
}

struct Ignore;

impl OutlineBuilder for Ignore {
    fn move_to(&mut self, _: f32, _: f32) {}
    fn line_to(&mut self, _: f32, _: f32) {}
    fn quad_to(&mut self, _: f32, _: f32, _: f32, _: f32) {}
    fn curve_to(&mut self, _: f32, _: f32, _: f32, _: f32, _: f32, _: f32) {}
    fn close(&mut self) {}
}

fn outline_right(family: &str, style: &str) -> i16 {
    let face = face_for(family, style).expect("face");
    face.ttf()
        .outline_glyph(GlyphId(BAR), &mut Ignore)
        .expect("outline")
        .x_max
}

#[test]
fn bold_instance_renders_heavier() {
    let font = generated_variable_font("GenRender");
    assert!(register_font("GenVar Render", "Regular", font.clone()));
    assert!(register_font("GenVar Render", "Bold", font));
    assert!(coverage("GenVar Render", "Bold") > coverage("GenVar Render", "Regular"));
    assert_eq!(outline_right("GenVar Render", "Regular"), 200);
    // wght 700 normalizes to 0.6, which F2Dot14 rounds just under: 200 * 0.6.
    assert!((319..=320).contains(&outline_right("GenVar Render", "Bold")));
}

#[test]
fn unknown_style_keeps_default_coordinates() {
    let font = generated_variable_font("GenUnknown");
    assert!(register_font("GenVar Unknown", "Regular", font.clone()));
    assert!(register_font("GenVar Unknown", "Condensed", font));
    assert_eq!(
        coverage("GenVar Unknown", "Condensed"),
        coverage("GenVar Unknown", "Regular")
    );
}

#[test]
fn instances_share_font_bytes() {
    let font = generated_variable_font("GenShared");
    assert!(register_font("GenVar Shared", "Regular", font.clone()));
    assert!(register_font("GenVar Shared", "Bold", font));
    let regular = face_for("GenVar Shared", "Regular").expect("regular");
    let bold = face_for("GenVar Shared", "Bold").expect("bold");
    assert!(!std::ptr::eq(regular, bold));
    assert_eq!(regular.bytes().as_ptr(), bold.bytes().as_ptr());
}

#[test]
fn instance_postscript_name_resolves() {
    assert!(register_font(
        "GenVar Names",
        "Bold",
        generated_variable_font("GenVar")
    ));
    assert_eq!(
        font_postscript_name("GenVar Names", "Bold").as_deref(),
        Some("GenVar-Bold")
    );
    assert_eq!(font_family("GenVar-Bold").as_deref(), Some("GenVar Names"));
}

#[test]
fn non_default_instance_is_not_embedded_in_pdf() {
    let font = generated_variable_font("GenPdf");
    assert!(register_font("GenVar Pdf", "Regular", font.clone()));
    assert!(register_font("GenVar Pdf", "Bold", font));
    let regular = face_for("GenVar Pdf", "Regular").expect("regular");
    let bold = face_for("GenVar Pdf", "Bold").expect("bold");
    assert!(crate::pdf_text::pdf_font(regular).is_some());
    assert!(crate::pdf_text::pdf_font(bold).is_none());
}
