//! Fill and adjustment layer compositing cost (#1680): exactness of the
//! region-bounded fill paths and an ignored profile comparing layer kinds.

use super::*;
use crate::composite::composite_rgba_region;
use pictura_adjust::PatternFillParams;
use pictura_core::AdjustmentKind;

fn base_doc(w: u32, h: u32) -> Document {
    let mut rgba = vec![0u8; (w * h * 4) as usize];
    for (i, px) in rgba.chunks_mut(4).enumerate() {
        let (x, y) = (i as u32 % w, i as u32 / w);
        px.copy_from_slice(&[(x % 251) as u8, (y % 241) as u8, ((x + y) % 239) as u8, 255]);
    }
    Document::from_rgba("Background", w, h, &rgba)
}

fn doc_sized_fill(doc: &Document, name: &str, data: AdjustmentData) -> Layer {
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: name.into(),
        rect: rect(0, 0, doc.height as i32, doc.width as i32),
        blend: BlendMode::Multiply,
        opacity: 200,
        fill: 255,
        visible: true,
        adjustment: Some(data),
        ..Default::default()
    })
}

fn with_pattern_fill(mut doc: Document) -> Document {
    let mut tile = Vec::with_capacity(8 * 8 * 4);
    for i in 0..64u32 {
        tile.extend_from_slice(&[(i * 4) as u8, 255 - (i * 4) as u8, 128, 255]);
    }
    let record = pictura_codec::encode_rgb_pattern("bench", "pictura-bench", 8, 8, &tile)
        .expect("pattern encodes");
    assert!(pictura_codec::add_document_pattern(
        &mut doc,
        "pictura-bench",
        &record
    ));
    let data = crate::encode_pattern_fill(&PatternFillParams {
        pattern_id: "pictura-bench".into(),
        scale: 100.0,
        link_with_layer: true,
        origin: (0, 0),
    });
    let layer = doc_sized_fill(&doc, "Pattern Fill 1", data);
    doc.layers.push(layer).expect("layer fits");
    doc
}

fn with_gradient_fill(mut doc: Document) -> Document {
    let path = crate::add_gradient_fill(&mut doc, "");
    assert!(!path.is_empty());
    let layer = doc.layers.last_mut().expect("gradient layer");
    pictura_codec::edit_layer(layer, |parts| parts.blend = BlendMode::Multiply);
    doc
}

fn with_adjustment(mut doc: Document, kind: AdjustmentKind) -> Document {
    let data = crate::layer_default(kind, crate::Defaults::rgb()).expect("layer default");
    doc.layers
        .push(adjustment_layer(
            kind.name(),
            data.key,
            data.data.to_vec(),
            255,
            None,
        ))
        .expect("layer fits");
    doc
}

fn variants(base: &Document) -> Vec<(&'static str, Document)> {
    let mut solid = base.clone();
    crate::add_solid_fill(&mut solid, "", [200, 40, 90, 180]);
    vec![
        ("baseline", base.clone()),
        ("gradient fill", with_gradient_fill(base.clone())),
        ("pattern fill", with_pattern_fill(base.clone())),
        ("solid fill", solid),
        (
            "levels",
            with_adjustment(base.clone(), AdjustmentKind::Levels),
        ),
        (
            "curves",
            with_adjustment(base.clone(), AdjustmentKind::Curves),
        ),
    ]
}

/// The tile, a band below it, and a strip crossing the whole layer: each must
/// equal the same rows of the whole-document composite.
#[test]
fn fill_region_composites_match_the_whole_composite() {
    let base = base_doc(300, 260);
    for (label, doc) in variants(&base).into_iter().skip(1) {
        let whole = crate::composite::composite_whole(&doc);
        let banded = composite_rgba(&doc);
        assert_eq!(whole.data.as_ref(), banded.data.as_ref(), "{label} banded");
        for (x, y, w, h) in [(37, 41, 64, 64), (0, 130, 300, 70), (250, 0, 50, 260)] {
            let part = composite_rgba_region(&doc, x, y, w, h);
            for c in 0..4u32 {
                for j in 0..h {
                    for i in 0..w {
                        let got = part.data[(c * w * h + j * w + i) as usize];
                        let want = whole.data[(c * 300 * 260 + (y + j) * 300 + (x + i)) as usize];
                        assert_eq!(got, want, "{label} region ({x},{y}) c{c} ({i},{j})");
                    }
                }
            }
        }
    }
}

/// A region composite generates only the region's gradient samples, not the
/// layer's whole rect, so a small region over a large gradient stays cheap.
#[test]
fn gradient_fill_generates_only_the_region_samples() {
    let doc = with_gradient_fill(base_doc(300, 260));
    let before = crate::fill::GRADIENT_SAMPLES.with(|n| n.get());
    let _ = composite_rgba_region(&doc, 37, 41, 64, 64);
    let generated = crate::fill::GRADIENT_SAMPLES.with(|n| n.get()) - before;
    assert_eq!(generated, 64 * 64);
}

/// A gradient fill on a shape whose mask box is smaller than its rect blends
/// only inside that box, as a solid fill does, and the box keeps the full
/// rect's gradient geometry.
#[test]
fn gradient_fill_blends_only_its_content_box() {
    let mut doc = with_gradient_fill(base_doc(200, 150));
    let full = composite_rgba(&doc);
    let mask = LayerMask {
        rect: rect(30, 40, 90, 120),
        default_color: 0,
        data: Some(vec![255; 60 * 80].into()),
        ..Default::default()
    };
    let layer = doc.layers.last_mut().expect("gradient layer");
    pictura_codec::edit_layer(layer, |parts| parts.mask = Some(mask));
    let boxed = composite_rgba(&doc);
    let backdrop = composite_rgba(&base_doc(200, 150));
    for y in 0..150u32 {
        for x in 0..200u32 {
            let inside = (40..120).contains(&x) && (30..90).contains(&y);
            let want = if inside {
                px(&full, x, y)
            } else {
                px(&backdrop, x, y)
            };
            assert_eq!(px(&boxed, x, y), want, "({x},{y})");
        }
    }
}

/// Prints the whole, tile, and small-region composite cost of each fill and
/// adjustment kind over the same document. `PICTURA_PROFILE_SIZE` sets the
/// large side (default 4000; the small document is 1000 × 750), and
/// `PICTURA_PROFILE_PSD_DIR` also saves each large document there as a PSD for
/// timing in the app.
#[test]
#[ignore = "profiling: prints fill and adjustment layer composite costs (#1680)"]
fn fill_layer_composite_profile() {
    let n: u32 = std::env::var("PICTURA_PROFILE_SIZE")
        .ok()
        .and_then(|v| v.parse().ok())
        .unwrap_or(4000);
    let psd_dir = std::env::var_os("PICTURA_PROFILE_PSD_DIR").map(std::path::PathBuf::from);
    for (w, h) in [(1000u32, 750u32), (n, n * 3 / 4)] {
        eprintln!("== {w}x{h} RGB 8-bit, CPU compositor ==");
        let base = base_doc(w, h);
        for (label, doc) in variants(&base) {
            if let Some(dir) = psd_dir.as_ref().filter(|_| w == n) {
                let bytes = pictura_codec::write_psd(&doc).expect("profile document saves");
                std::fs::write(dir.join(format!("{}.psd", label.replace(' ', "-"))), bytes)
                    .expect("profile PSD writes");
            }
            let t = std::time::Instant::now();
            let _ = composite_rgba(&doc);
            let first = t.elapsed();
            let t = std::time::Instant::now();
            for _ in 0..3 {
                let _ = composite_rgba(&doc);
            }
            let repeat = t.elapsed() / 3;
            let t = std::time::Instant::now();
            for i in 0..16 {
                let _ = composite_rgba_region(&doc, (i * 256) % (w - 256), h / 3, 256, 256);
            }
            let tile = t.elapsed() / 16;
            let t = std::time::Instant::now();
            for i in 0..16 {
                let _ = composite_rgba_region(&doc, 100 + i * 10, 100, 64, 64);
            }
            let dab = t.elapsed() / 16;
            eprintln!(
                "{label:>14}: first {first:>10.2?}  repeat {repeat:>10.2?}  256² tile {tile:>10.2?}  64² region {dab:>10.2?}"
            );
        }
    }
}
