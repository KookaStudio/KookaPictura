//! Bands copied a tile column at a time over sparse layers (#1610).

use super::*;
use crate::composite_region::{banded, composite_rgba_region, BAND};
use pictura_core::{BlendMode, Channel, LayerStack, Plane};

/// Three document tile columns, five bands.
const W: u32 = 700;
const H: u32 = 320;

fn noise(x: usize, y: usize, c: usize) -> u8 {
    let mut h = (x as u32).wrapping_mul(0x9E37_79B9) ^ (y as u32).wrapping_mul(0x85EB_CA6B);
    h ^= (c as u32).wrapping_mul(0xC2B2_AE35);
    h ^= h >> 15;
    h = h.wrapping_mul(0x2545_F491);
    (h >> 13) as u8
}

fn rect(left: i32, top: i32, right: i32, bottom: i32) -> PsdRect {
    PsdRect {
        top,
        left,
        bottom,
        right,
    }
}

fn colour(lw: usize, lh: usize, salt: usize) -> Vec<Channel> {
    (0..3)
        .map(|id| Channel {
            id,
            data: (0..lw * lh)
                .map(|i| noise(i % lw, i / lw, salt + id as usize))
                .collect::<Vec<u8>>()
                .into(),
        })
        .collect()
}

fn layer(at: PsdRect, blend: BlendMode, opacity: u8, channels: Vec<Channel>) -> Layer {
    pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "layer".into(),
        rect: at,
        blend,
        opacity,
        fill: 255,
        visible: true,
        channels,
        ..Default::default()
    })
}

/// An opaque Background: no alpha channel.
fn base() -> Layer {
    let channels = colour(W as usize, H as usize, 0);
    layer(
        rect(0, 0, W as i32, H as i32),
        BlendMode::Normal,
        255,
        channels,
    )
}

/// A layer over `at` whose tiled alpha is 0 except over `patch` (document
/// pixels), where it is noise of at least 1.
fn sparse(at: PsdRect, patch: Option<PsdRect>, blend: BlendMode, opacity: u8) -> Layer {
    let (lw, lh) = (at.width() as usize, at.height() as usize);
    let mut alpha = Plane::filled(lw, lh, 1, 0u8);
    if let Some(patch) = patch {
        let xs = (patch.left - at.left) as usize..(patch.right - at.left) as usize;
        let ys = (patch.top - at.top) as usize..(patch.bottom - at.top) as usize;
        let pw = xs.len();
        let samples: Vec<u8> = (0..pw * ys.len())
            .map(|i| noise(i % pw, i / pw, 9) | 1)
            .collect();
        alpha.write_rect_from(xs, ys, pw, &samples);
        alpha.settle();
    }
    let mut channels = colour(lw, lh, 4);
    channels.push(Channel {
        id: -1,
        data: alpha,
    });
    layer(at, blend, opacity, channels)
}

/// Brush strokes on empty layers over a Background: a translucent Multiply
/// patch in tile column 1 over bands 0–3, an opaque Normal patch in column 0
/// over band 4, an offset Dissolve layer with nothing painted, and a
/// hidden dense layer.
fn strokes() -> Document {
    let whole = rect(0, 0, W as i32, H as i32);
    let mut hidden = layer(
        whole,
        BlendMode::Normal,
        255,
        colour(W as usize, H as usize, 7),
    );
    hidden.visible = false;
    let mut doc = Document::new(W, H, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![
        base(),
        sparse(
            whole,
            Some(rect(300, 100, 420, 200)),
            BlendMode::Multiply,
            128,
        ),
        sparse(whole, Some(rect(30, 260, 60, 300)), BlendMode::Normal, 255),
        sparse(rect(37, 11, 655, 301), None, BlendMode::Dissolve, 200),
        hidden,
    ]);
    doc
}

fn band(n: i32) -> PsdRect {
    rect(0, n * BAND as i32, W as i32, (n + 1) * BAND as i32)
}

/// The banded composite of `[x0, x0+rw) × [0, H)` equals each band
/// composited as a short, unbanded region.
fn assert_matches_short_bands(doc: &Document, x0: u32, rw: u32) {
    assert!(banded(doc, H));
    let whole = composite_rgba_region(doc, x0, 0, rw, H);
    let whole = whole.data.as_slice();
    let plane = (rw * H) as usize;
    for n in 0..H / BAND {
        let part = composite_rgba_region(doc, x0, n * BAND, rw, BAND);
        let part = part.data.as_slice();
        let run = (rw * BAND) as usize;
        let at = (n * rw * BAND) as usize;
        for c in 0..4 {
            assert_eq!(
                &whole[c * plane + at..c * plane + at + run],
                &part[c * run..(c + 1) * run],
                "band {n}, channel {c}, columns from {x0}"
            );
        }
    }
}

#[test]
fn a_sparse_stack_composites_as_its_short_bands_do() {
    let doc = strokes();
    assert_matches_short_bands(&doc, 0, W);
    assert_matches_short_bands(&doc, 101, 517);
}

#[test]
fn bare_columns_follow_the_transparent_tiles() {
    let doc = strokes();
    let plan = CompositePlan::build_banded(&doc, rect(0, 0, W as i32, H as i32));
    let above: Vec<&PlanNode<'_>> = plan.roots[1..]
        .iter()
        .filter(|node| !matches!(node.body, Body::Hidden))
        .collect();
    assert_eq!(
        bare_columns(&above, band(0)),
        [(0, 256, true), (256, 512, false), (512, 700, true)]
    );
    assert_eq!(
        bare_columns(&above, band(3)),
        [(0, 256, true), (256, 512, false), (512, 700, true)]
    );
    assert_eq!(
        bare_columns(&above, band(4)),
        [(0, 256, false), (256, 700, true)]
    );
}

#[test]
fn a_band_with_a_bare_column_skips_the_canvas_there() {
    let doc = strokes();
    let clip = rect(0, 0, W as i32, H as i32);
    let plan = CompositePlan::build_banded(&doc, clip);
    let n = (W * BAND) as usize;
    let mut out = vec![0u8; 4 * n];
    let (r, rest) = out.split_at_mut(n);
    let (g, rest) = rest.split_at_mut(n);
    let (b, a) = rest.split_at_mut(n);
    assert!(composite_bare_columns(
        &plan,
        &doc,
        band(1),
        clip,
        0,
        [r, g, b, a]
    ));
    let short = composite_rgba_region(&doc, 0, BAND, W, BAND);
    assert_eq!(out, short.data.as_slice());
}

#[test]
fn a_dense_or_open_stack_leaves_the_band_to_the_canvas() {
    let whole = rect(0, 0, W as i32, H as i32);
    let mut dense = strokes();
    let mut over = colour(W as usize, H as usize, 3);
    over.push(Channel {
        id: -1,
        data: vec![1u8; (W * H) as usize].into(),
    });
    dense
        .layers
        .push(layer(whole, BlendMode::Screen, 255, over))
        .unwrap();
    let mut open = strokes();
    open.layers[0] = sparse(whole, Some(rect(0, 0, 10, 10)), BlendMode::Normal, 255);
    for doc in [dense, open] {
        let plan = CompositePlan::build_banded(&doc, whole);
        let n = (W * BAND) as usize;
        let mut out = vec![0u8; 4 * n];
        let (r, rest) = out.split_at_mut(n);
        let (g, rest) = rest.split_at_mut(n);
        let (b, a) = rest.split_at_mut(n);
        assert!(!composite_bare_columns(
            &plan,
            &doc,
            band(1),
            whole,
            0,
            [r, g, b, a]
        ));
        assert!(out.iter().all(|&v| v == 0), "nothing is written");
        assert_matches_short_bands(&doc, 0, W);
    }
}

/// [`strokes`] over a Background of one colour, held in uniform tiles.
fn solid_strokes() -> Document {
    let mut doc = strokes();
    let channels = [200u8, 120, 40]
        .into_iter()
        .zip(0i16..)
        .map(|(v, id)| Channel {
            id,
            data: Plane::filled(W as usize, H as usize, 1, v),
        })
        .collect();
    doc.layers[0] = layer(
        rect(0, 0, W as i32, H as i32),
        BlendMode::Normal,
        255,
        channels,
    );
    doc
}

#[test]
fn a_solid_block_is_the_base_colour_under_transparent_layers() {
    let doc = solid_strokes();
    let probe = CompositeSolid::new(&doc).expect("an 8-bit RGB stack");
    let bare = rect(512, 0, 700, 128);
    assert_eq!(probe.solid(bare), Some([200, 120, 40, 255]));
    let short = composite_rgba_region(&doc, 512, 0, 188, 128);
    let n = 188 * 128;
    for (c, v) in [200u8, 120, 40, 255].into_iter().enumerate() {
        assert!(short.data.as_slice()[c * n..(c + 1) * n]
            .iter()
            .all(|&s| s == v));
    }
    assert_eq!(probe.solid(rect(256, 0, 512, 128)), None, "a stroke tile");
    let dense = strokes();
    let probe = CompositeSolid::new(&dense).expect("an 8-bit RGB stack");
    assert_eq!(probe.solid(bare), None, "a dense Background");
    let mut grey = solid_strokes();
    grey.mode = ColorMode::Grayscale;
    assert!(CompositeSolid::new(&grey).is_none());
}

#[test]
fn a_styled_document_declines_the_solid_probe() {
    let mut doc = solid_strokes();
    crate::set_layer_style_value(&mut doc.layers[1], "dropShadow.on", 1.0);
    assert!(CompositeSolid::new(&doc).is_none());
}

#[test]
fn a_level_with_solid_blocks_equals_the_reduced_composite() {
    use crate::region_level::{region_level, region_level_solid};
    use std::sync::atomic::{AtomicUsize, Ordering};
    for doc in [solid_strokes(), strokes()] {
        let probe = CompositeSolid::new(&doc).expect("an 8-bit RGB stack");
        let answered = AtomicUsize::new(0);
        let solid = |r: PsdRect| {
            let px = probe.solid(r);
            if px.is_some() {
                answered.fetch_add(1, Ordering::Relaxed);
            }
            px
        };
        let source = |r: PsdRect| crate::region_level::composite_region(&doc, r);
        for level in 1..=4 {
            let (lw, lh) = crate::level_size(W, H, level);
            for at in [
                rect(0, 0, lw as i32, lh as i32),
                rect(3, 1, lw as i32 - 2, lh as i32 - 1),
                rect(-4, -2, lw as i32 + 5, lh as i32 + 3),
            ] {
                assert_eq!(
                    region_level_solid(&source, Some(&solid), (W, H), at, level),
                    region_level(&source, (W, H), at, level),
                    "level {level}, {at:?}"
                );
            }
        }
        let solid_base = doc.layers[0].channels()[0]
            .data
            .uniform_over(0..1, 0..1)
            .is_some();
        assert_eq!(answered.load(Ordering::Relaxed) > 0, solid_base);
    }
}

#[test]
fn a_document_without_layers_leaves_the_band_to_the_canvas() {
    let whole = rect(0, 0, W as i32, H as i32);
    let mut doc = strokes();
    doc.layers = LayerStack::default();
    let plan = CompositePlan::build_banded(&doc, whole);
    let n = (W * BAND) as usize;
    let mut out = vec![0u8; 4 * n];
    let (r, rest) = out.split_at_mut(n);
    let (g, rest) = rest.split_at_mut(n);
    let (b, a) = rest.split_at_mut(n);
    assert!(!composite_bare_columns(
        &plan,
        &doc,
        band(1),
        whole,
        0,
        [r, g, b, a]
    ));
}
