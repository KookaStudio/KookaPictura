//! A live stroke's region refresh through the stroke backdrop (#1944).

use super::super::*;
use crate::cxxqt_object::document_session::{DocumentSession, StrokeSession};
use crate::cxxqt_object::helpers_composite::planes_of;
use pictura_core::{BitDepth, BlendMode, Channel, ColorMode, Layer, LayerStack};
use pictura_render::ViewPyramid;

const W: u32 = 1300;
const H: u32 = 900;

fn rect(left: i32, top: i32, right: i32, bottom: i32) -> PsdRect {
    PsdRect {
        top,
        left,
        bottom,
        right,
    }
}

/// A position-varied pixel layer over `r`, with transparent stripes when
/// `holes` so layer effects have edges.
fn varied(name: &str, r: PsdRect, seed: u32, holes: bool) -> Layer {
    let (w, h) = (r.width() as u32, r.height() as u32);
    let mut layer = super::super::super::tests::pixel_layer(name, w, h, (0, 0, 0));
    layer.rect = r;
    for (c, channel) in layer.channels_mut().iter_mut().enumerate() {
        let data: Vec<u8> = (0..w * h)
            .map(|i| {
                let (x, y) = (i % w, i / w);
                if channel.id == -1 {
                    if holes && (x / 90 + y / 70) % 3 == 0 {
                        0
                    } else {
                        (150 + (x + y + seed) % 106) as u8
                    }
                } else {
                    ((x * 7 + y * 13 + seed + c as u32 * 61) % 251) as u8
                }
            })
            .collect();
        *channel = Channel {
            id: channel.id,
            data: data.into(),
        };
    }
    layer
}

fn styled_document() -> Document {
    let whole = rect(0, 0, W as i32, H as i32);
    let mut styled = varied("Background copy", whole, 5, true);
    for key in ["dropShadow.on", "stroke.on", "innerGlow.on", "bevel.on"] {
        pictura_render::set_layer_style_value(&mut styled, key, 1.0);
    }
    let mut top = varied("Layer 1", rect(200, 120, 1180, 820), 41, true);
    top.blend = BlendMode::Multiply;
    let mut doc = Document::new(W, H, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![varied("Background", whole, 3, false), styled, top]);
    doc
}

fn assert_level_matches(view: &PictureViewRust, level: usize) {
    let doc = view.session.doc.as_ref().expect("document");
    let source = display_region(doc, rect(0, 0, W as i32, H as i32), view.painting());
    let planes = planes_of(&source).expect("RGBA");
    let pyramid = ViewPyramid::rebuild(planes_of(&source).expect("RGBA"));
    let (w, h) = view.tiles.cache.borrow().level_size(level);
    let r = rect(0, 0, w as i32, h as i32);
    let (crop, missing) = view.tile_crop(TileSource::Composite, level as i32, r);
    assert!(missing.is_empty(), "a small document builds at once");
    assert_eq!(
        crop.data(),
        pyramid.crop(planes, level, r).data(),
        "level {level}"
    );
}

fn block_builds(view: &PictureViewRust) -> u64 {
    view.stroke_backdrop
        .lock()
        .expect("backdrop")
        .block_builds()
}

/// A view over the styled document with a live stroke on its top layer, every
/// tile built, and the backdrop armed for the stroke.
fn painting_view() -> PictureViewRust {
    let doc = styled_document();
    let stroke = pictura_paint::Stroke::begin_at(&doc, "2", pictura_paint::StrokeConfig::default())
        .expect("begin stroke");
    let mut view = PictureViewRust {
        session: DocumentSession::with_document(doc),
        gpu_compute: false,
        ..Default::default()
    };
    view.composite_into_doc();
    view.reset_pyramid();
    for level in 0..view.display_level_count() as usize {
        let (w, h) = view.tiles.cache.borrow().level_size(level);
        let _ = view.tile_crop(
            TileSource::Composite,
            level as i32,
            rect(0, 0, w as i32, h as i32),
        );
    }
    view.session.live.set_stroke_session(StrokeSession {
        stroke: Some(stroke),
        ..Default::default()
    });
    view.arm_stroke_backdrop(Some("2"));
    view
}

/// Flip the red of the top layer over document rect `r`.
fn paint_top(view: &mut PictureViewRust, r: PsdRect) {
    let doc = view.session.doc.as_mut().expect("document");
    let layer = &mut doc.layers[2];
    let (ox, oy, w) = (layer.rect.left, layer.rect.top, layer.rect.width());
    let red = layer.channels_mut()[0].data.as_mut_slice();
    for y in r.top - oy..r.bottom - oy {
        for x in r.left - ox..r.right - ox {
            red[(y * w + x) as usize] ^= 0x5a;
        }
    }
}

// [sb_app_refresh]
#[test]
fn a_live_stroke_refresh_uses_the_backdrop() {
    let mut view = painting_view();
    let dirty = rect(470, 480, 560, 540);
    paint_top(&mut view, dirty);
    assert_eq!(view.refresh_display_rect(dirty), Some(dirty));
    assert!(
        block_builds(&view) > 0,
        "the refresh came from the backdrop"
    );
    assert_level_matches(&view, 0);

    view.arm_stroke_backdrop(None);
    let builds = block_builds(&view);
    paint_top(&mut view, dirty);
    assert_eq!(view.refresh_display_rect(dirty), Some(dirty));
    assert_eq!(
        block_builds(&view),
        builds,
        "a disarmed backdrop serves nothing"
    );
    assert_level_matches(&view, 0);
}

// [sb_app_refresh]
#[test]
fn a_painting_tile_job_uses_the_backdrop() {
    let mut view = painting_view();
    let dirty = rect(300, 260, 700, 600);
    paint_top(&mut view, dirty);
    view.tiles
        .cache
        .borrow_mut()
        .damage(TileSource::Composite, dirty);
    let half = rect(
        dirty.left / 2,
        dirty.top / 2,
        dirty.right / 2,
        dirty.bottom / 2,
    );
    let keys = view
        .tiles
        .cache
        .borrow()
        .keys_in(TileSource::Composite, 1, half);
    assert!(
        view.run_tile_job(&keys) > 0,
        "the job builds the stale tiles"
    );
    assert!(block_builds(&view) > 0, "the job read the backdrop");
    assert_level_matches(&view, 1);
}

#[test]
fn only_a_root_layer_path_arms() {
    let mut view = PictureViewRust::default();
    view.arm_stroke_backdrop(Some("3"));
    assert_eq!(view.backdrop_resume, Some(3));
    assert!(view.job_backdrop().is_some_and(|(_, k, _)| k == 3));
    view.arm_stroke_backdrop(Some("1/0"));
    assert_eq!(view.backdrop_resume, None);
    view.arm_stroke_backdrop(Some("2"));
    view.arm_stroke_backdrop(None);
    assert!(view.job_backdrop().is_none());
}

#[test]
fn a_backdrop_refresh_drops_a_composite_the_document_does_not_keep() {
    let mut view = painting_view();
    let doc = view.session.doc.as_mut().expect("document");
    assert!(!doc.composite_is_authoritative());
    doc.composite
        .replace(PixelBuffer::new(W, H, 4))
        .expect("valid composite");
    assert!(doc.has_stored_composite());
    let dirty = rect(470, 480, 560, 540);
    paint_top(&mut view, dirty);
    assert_eq!(view.refresh_display_rect(dirty), Some(dirty));
    assert!(
        block_builds(&view) > 0,
        "the refresh came from the backdrop"
    );
    let doc = view.session.doc.as_ref().expect("document");
    assert!(
        !doc.has_stored_composite(),
        "the backdrop path drops it as the plain refresh does"
    );
}

#[test]
fn the_armed_budget_reaches_the_backdrop_on_its_next_lock() {
    let mut view = painting_view();
    // A worker job holding the lock while the stroke arms leaves the
    // backdrop at an older budget.
    view.stroke_backdrop.lock().expect("backdrop").set_budget(1);
    let wanted = view.backdrop_budget;
    assert_ne!(wanted, 1);
    let dirty = rect(470, 480, 560, 540);
    paint_top(&mut view, dirty);
    assert_eq!(view.refresh_display_rect(dirty), Some(dirty));
    assert_eq!(
        view.stroke_backdrop.lock().expect("backdrop").budget(),
        wanted,
        "the refresh applies the budget armed for the stroke"
    );
    assert!(
        block_builds(&view) > 0,
        "the refresh came from the backdrop"
    );
}
