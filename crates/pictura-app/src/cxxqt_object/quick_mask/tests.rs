use super::*;
use crate::cxxqt_object::{document_session::DocumentSession, tests::pixel_layer};
use crate::layer_target::LayerTarget;
use pictura_core::{BitDepth, ColorMode};

fn fixture() -> PictureViewRust {
    let mut doc = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
    doc.layers
        .push(pixel_layer("pixels", 8, 8, (20, 40, 60)))
        .unwrap();
    PictureViewRust {
        session: DocumentSession::with_document(doc),
        layer_target: LayerTarget::only("0"),
        ..Default::default()
    }
}

#[test]
fn quick_mask_none_is_implicit_all() {
    let mut rust = fixture();
    rust.session.quick_mask.active = true;
    assert_eq!(rust.quick_mask_coverage(3, 3), 255);
    assert!(rust.session.selection.is_none());
    rust.session.quick_mask.coverage = Some(Selection::none(8, 8));
    assert_eq!(rust.quick_mask_coverage(3, 3), 0);
}

#[test]
fn quick_mask_untouched_preserves_optional_selection() {
    for selection in [
        None,
        Some(Selection::none(8, 8)),
        Some(Selection::all(8, 8)),
        Some(Selection::rect(8, 8, 2, 2, 3, 3).feather(1.0)),
    ] {
        let mut rust = fixture();
        rust.session.selection = selection.clone();
        assert!(rust.set_quick_mask_mode(true));
        assert!(rust.set_quick_mask_mode(false));
        assert_eq!(rust.session.selection, selection);
        assert_eq!(rust.session.history.count(), 0);
    }
}

#[test]
fn quick_mask_paint_requires_layer_target() {
    let mut rust = fixture();
    rust.set_quick_mask_mode(true);
    rust.layer_target = LayerTarget::default();
    assert!(!rust.begin_quick_mask_paint(StrokeConfig::default(), "Brush"));
    assert!(rust.session.live.kind().is_none());
    assert!(rust.session.selection.is_none());
}

#[test]
fn quick_mask_blend_respects_polarity() {
    for selected in [false, true] {
        for mode in [
            pictura_paint::PaintMode::Normal,
            pictura_paint::PaintMode::Multiply,
        ] {
            let mut rust = fixture();
            rust.set_quick_mask_mode(true);
            rust.session.quick_mask.selected = selected;
            rust.session.quick_mask.coverage = Some(Selection {
                width: 8,
                height: 8,
                data: vec![128; 64].into(),
            });
            let before = rust.session.doc.snapshot();
            let cfg = StrokeConfig {
                diameter: 8,
                hardness: 100,
                mode,
                ..Default::default()
            };
            assert!(rust.begin_quick_mask_paint(cfg, "Brush"));
            assert!(rust.sample_quick_mask(4.0, 4.0, 1.0, false));
            assert_eq!(
                rust.quick_mask_coverage(4, 4),
                if selected { 255 } else { 0 }
            );
            assert!(rust.finish_quick_mask_paint());
            assert_eq!(
                rust.quick_mask_coverage(4, 4),
                if selected { 255 } else { 0 }
            );
            assert_eq!(rust.session.doc, before);
        }
    }
}

#[test]
fn quick_mask_history_preserves_none_and_coverage() {
    let mut rust = fixture();
    rust.set_quick_mask_mode(true);
    rust.session.record(&rust.layer_target, "Initial");
    assert!(rust.begin_quick_mask_paint(
        StrokeConfig {
            diameter: 8,
            hardness: 100,
            ..Default::default()
        },
        "Brush"
    ));
    assert!(rust.sample_quick_mask(4.0, 4.0, 1.0, false));
    assert!(rust.finish_quick_mask_paint());
    rust.apply_edit("Brush", Edit::Meta);
    let edited = rust.session.quick_mask.coverage.clone();
    let restored = rust.session.history.undo().unwrap();
    assert_eq!(restored.quick_mask, Some(None));
    let restored = rust.session.history.redo().unwrap();
    assert_eq!(restored.quick_mask, Some(edited));
}

#[test]
fn quick_mask_content_moves_refuse() {
    let mut rust = fixture();
    rust.set_quick_mask_mode(true);
    assert!(!rust.quick_mask_content_allowed());
    rust.set_quick_mask_mode(false);
    assert!(rust.quick_mask_content_allowed());
}

#[test]
fn quick_mask_presentation_avoids_materialization() {
    let mut rust = fixture();
    rust.set_quick_mask_mode(true);
    let mut selection = Selection::all(8, 8);
    selection.data.tile(8, 8);
    rust.session.quick_mask.coverage = Some(selection);
    pictura_core::assert_no_materialization(|| {
        assert_eq!(rust.quick_mask_coverage(4, 4), 255);
        rust.session.quick_mask.selected = true;
        assert!(rust.begin_quick_mask_paint(
            StrokeConfig {
                diameter: 8,
                hardness: 100,
                color: pictura_paint::Rgba {
                    r: 255,
                    g: 255,
                    b: 255,
                    a: 255
                },
                ..Default::default()
            },
            "Brush"
        ));
        assert!(rust.sample_quick_mask(4.0, 4.0, 1.0, false));
        assert_eq!(rust.quick_mask_coverage(4, 4), 0);
        assert!(rust.finish_quick_mask_paint());
    });
}

#[test]
fn quick_mask_save_keeps_document_data() {
    let mut rust = fixture();
    let before = rust.session.doc.snapshot();
    rust.set_quick_mask_mode(true);
    assert!(rust.begin_quick_mask_paint(
        StrokeConfig {
            diameter: 8,
            hardness: 100,
            ..Default::default()
        },
        "Brush"
    ));
    rust.sample_quick_mask(4.0, 4.0, 1.0, false);
    rust.finish_quick_mask_paint();
    assert_eq!(rust.session.doc, before);
    assert!(rust.session.doc.as_ref().unwrap().channels.is_empty());
}

#[test]
fn quick_mask_clipping_keeps_coverage_independent() {
    let mut rust = fixture();
    rust.set_quick_mask_mode(true);
    let clip = Selection::rect(8, 8, 0, 0, 4, 8);
    rust.session.set_selection(Some(clip.clone()));
    assert!(rust.begin_quick_mask_paint(
        StrokeConfig {
            diameter: 8,
            hardness: 100,
            ..Default::default()
        },
        "Brush"
    ));
    assert!(rust.sample_quick_mask(4.0, 4.0, 1.0, false));
    assert_eq!(rust.quick_mask_coverage(2, 4), 0);
    assert_eq!(rust.quick_mask_coverage(6, 4), 255);
    assert!(rust.finish_quick_mask_paint());
    assert_eq!(rust.quick_mask_coverage(2, 4), 0);
    assert_eq!(rust.quick_mask_coverage(6, 4), 255);
    assert_eq!(rust.session.selection, Some(clip));
    rust.set_quick_mask_mode(false);
    assert_eq!(
        rust.session
            .selection
            .as_ref()
            .unwrap()
            .data
            .sample(4 * 8 + 6),
        Some(255)
    );
}
#[test]
fn quick_mask_independent_history() {
    use crate::history::History;
    let mut rust = fixture();
    rust.session.record(&rust.layer_target, "Initial");
    rust.set_quick_mask_mode(true);
    let clip = Selection::rect(8, 8, 0, 0, 4, 8);
    rust.session.set_selection(Some(clip.clone()));
    rust.session.record(&rust.layer_target, "Clip");
    assert!(rust.begin_quick_mask_paint(
        StrokeConfig {
            diameter: 8,
            hardness: 100,
            ..Default::default()
        },
        "Brush"
    ));
    assert!(rust.sample_quick_mask(4.0, 4.0, 1.0, false));
    assert!(rust.finish_quick_mask_paint());
    rust.session.record(&rust.layer_target, "Paint");
    rust.session
        .restore(&mut rust.layer_target, History::undo_live, History::undo)
        .unwrap();
    assert!(rust.session.quick_mask.coverage.is_none());
    assert_eq!(rust.session.selection, Some(clip.clone()));
    rust.session
        .restore(&mut rust.layer_target, History::undo_live, History::undo)
        .unwrap();
    assert!(rust.session.selection.is_none());
    assert!(rust.session.quick_mask.coverage.is_none());
    rust.session
        .restore(&mut rust.layer_target, History::redo_live, History::redo)
        .unwrap();
    assert_eq!(rust.session.selection, Some(clip));
    rust.session
        .restore(&mut rust.layer_target, History::redo_live, History::redo)
        .unwrap();
    assert_eq!(rust.quick_mask_coverage(2, 4), 0);
    assert_eq!(rust.quick_mask_coverage(6, 4), 255);
    rust.set_quick_mask_mode(false);
    rust.session
        .restore(&mut rust.layer_target, History::undo_live, History::undo)
        .unwrap();
    assert!(rust.session.selection.is_none());
    rust.session
        .restore(&mut rust.layer_target, History::redo_live, History::redo)
        .unwrap();
    assert_eq!(
        rust.session
            .selection
            .as_ref()
            .unwrap()
            .data
            .sample(4 * 8 + 6),
        Some(255)
    );
}

#[test]
fn quick_mask_soft_clip_is_applied_once() {
    let mut rust = fixture();
    rust.set_quick_mask_mode(true);
    rust.session.selection = Some(Selection {
        width: 8,
        height: 8,
        data: vec![64; 64].into(),
    });
    assert!(rust.begin_quick_mask_paint(
        StrokeConfig {
            diameter: 8,
            hardness: 100,
            ..Default::default()
        },
        "Brush"
    ));
    assert!(rust.sample_quick_mask(4.0, 4.0, 1.0, false));
    assert_eq!(rust.quick_mask_coverage(4, 4), 191);
    rust.sample_quick_mask(5.0, 4.0, 1.0, false);
    assert_eq!(rust.quick_mask_coverage(4, 4), 191);
    assert!(rust.finish_quick_mask_paint());
    assert_eq!(rust.quick_mask_coverage(4, 4), 191);
}

/// [tsm_quick_mask] A marquee enters and leaves Quick Mask as a tiled mask
/// whose interior stays `Uniform(255)` (#1214).
#[test]
fn a_quick_mask_round_trip_keeps_the_tiles() {
    use pictura_core::TileState;
    let (w, h) = (900u32, 700u32);
    let mut doc = Document::new(w, h, ColorMode::Rgb, BitDepth::Eight);
    doc.layers
        .push(pixel_layer("pixels", w, h, (20, 40, 60)))
        .unwrap();
    let mut rust = PictureViewRust {
        session: DocumentSession::with_document(doc),
        layer_target: LayerTarget::only("0"),
        ..Default::default()
    };
    let marquee = Selection::rect(w, h, 100, 60, 700, 600);
    rust.session.selection = Some(marquee.clone());
    assert!(rust.set_quick_mask_mode(true));
    assert!(rust.set_quick_mask_mode(false));
    let selection = rust.session.selection.clone().expect("a selection");
    assert_eq!(selection, marquee);
    assert!(selection.data.is_tiled());
    // Tile (1, 1) lies inside the marquee whole.
    let inner = (w as usize).div_ceil(256) + 1;
    assert_eq!(
        selection.data.tile_state(inner),
        Some(TileState::Uniform(255))
    );
}

#[path = "tests/coverage.rs"]
mod coverage;

#[test]
fn cancelled_quick_mask_document_preserves_coverage() {
    let coverage = Some(Selection::none(8, 8));
    let before = coverage.clone();
    let job = pictura_core::job::JobProgress::new();
    job.cancel();
    let document = pictura_core::job::scope(&job, || {
        quick_mask_working_document(8, 8, &coverage, true, true)
    });
    assert!(document.is_none());
    assert_eq!(coverage, before);
}

#[test]
fn quick_mask_flat_conversion_cancels_and_preserves_samples() {
    let (width, height) = (pictura_core::TILE * 2 + 3, pictura_core::TILE + 7);
    let bytes: Vec<u8> = (0..width * height).map(|i| (i % 251) as u8).collect();
    let source: pictura_core::Plane = bytes.clone().into();
    let tiled = tile_quick_mask(&source, width, height, || false).unwrap();
    assert_eq!(tiled.as_slice(), bytes.as_slice());
    let mut checks = 0;
    let stopped = tile_quick_mask(&source, width, height, || {
        checks += 1;
        checks >= 3
    });
    assert!(stopped.is_none());
    assert!(checks >= 3);
    assert_eq!(source.as_slice(), bytes.as_slice());
}
