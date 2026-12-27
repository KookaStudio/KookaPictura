use super::*;
use crate::tests::{doc, solid};
use pictura_core::BlendMode;

const CANVAS: PsdRect = PsdRect {
    top: 0,
    left: 0,
    right: 1025,
    bottom: 63,
};

fn fixture() -> Document {
    let layer = solid("paint", CANVAS, (38, 80, 172), 217, BlendMode::Normal, 255);
    doc(1025, 63, vec![layer])
}

fn levels(frame: &mut ViewFrame, doc: &Document) -> Vec<PyramidLevel> {
    let count = frame.cache.get_mut().level_count();
    assert!(count >= 2);
    (0..count)
        .map(|level| frame.level(doc, level).unwrap())
        .collect()
}

#[test]
fn bounded_repair_matches_every_level() {
    let mut doc = fixture();
    let mut frame = ViewFrame::default();
    frame.rebuild(Some(&doc), LiveDisplay::default(), None);
    let before = levels(&mut frame, &doc);
    let changed = PsdRect {
        left: 251,
        top: 1,
        right: 263,
        bottom: 36,
    };
    let red = doc.layers[0]
        .channels_mut()
        .iter_mut()
        .find(|c| c.id == 0)
        .unwrap();
    for y in 1..36 {
        red.data.as_mut_slice()[y * 1025 + 251..y * 1025 + 263].fill(239);
    }
    let pixels = display_region(&doc, changed, false);
    frame.apply_refreshed_region(&doc, StrokeKind::Idle, changed, changed, pixels, None);
    assert_eq!(frame.take_damage(CANVAS), changed);
    let mut rebuilt = ViewFrame::default();
    rebuilt.rebuild(Some(&doc), LiveDisplay::default(), None);
    let expected = levels(&mut rebuilt, &doc);
    for (level, pixels) in expected.iter().enumerate() {
        let (w, h) = frame.cache.get_mut().level_size(level);
        let rect = PsdRect {
            right: w as i32,
            bottom: h as i32,
            ..Default::default()
        };
        let (actual, missing) = frame
            .cache
            .get_mut()
            .crop(TileSource::Composite, level, rect);
        assert!(missing.is_empty());
        for key in rebuilt
            .cache
            .get_mut()
            .keys_in(TileSource::Composite, level, rect)
        {
            let actual_tile = frame.cache.get_mut().current(key).unwrap();
            let rebuilt_tile = rebuilt.cache.get_mut().current(key).unwrap();
            assert_eq!(actual_tile, rebuilt_tile);
        }
        assert_ne!(before[level].data(), pixels.data());
        assert_eq!(actual.data(), pixels.data());
    }
}

#[test]
fn clipped_damage_is_consumed_once() {
    let doc = fixture();
    let mut frame = ViewFrame::default();
    frame.rebuild(Some(&doc), LiveDisplay::default(), None);
    let dirty = PsdRect {
        left: -3,
        top: 1,
        right: 17,
        bottom: 15,
    };
    let clipped = dirty.intersect(CANVAS).unwrap();
    let aligned = frame.cache.get_mut().repair_rect(clipped);
    assert_ne!(aligned, clipped);
    frame.apply_refreshed_region(
        &doc,
        StrokeKind::Idle,
        dirty,
        aligned,
        display_region(&doc, aligned, false),
        None,
    );
    assert_eq!(frame.take_damage(CANVAS), clipped);
    assert!(frame.take_damage(CANVAS).is_empty());
}

#[test]
fn solo_rebuild_folds_stored_coverage() {
    let mut doc = fixture();
    let mut frame = ViewFrame::default();
    for value in [71, 189] {
        doc.layers[0].mask = Some(LayerMask {
            rect: CANVAS,
            disabled: true,
            data: Some(vec![value; 1025 * 63].into()),
            ..Default::default()
        });
        let outcome = frame.rebuild(
            Some(&doc),
            LiveDisplay {
                stroke: StrokeKind::Mask,
                ..Default::default()
            },
            Some("0"),
        );
        assert!(outcome.solo);
        assert!(!outcome.missing_solo);
        for level in levels(&mut frame, &doc) {
            assert!(level
                .data()
                .as_chunks::<4>()
                .0
                .iter()
                .all(|p| *p == [value, value, value, 255]));
        }
    }
}

#[test]
fn rebuild_reports_live_state() {
    let doc = fixture();
    let mut frame = ViewFrame::default();
    frame.damage.mark(CANVAS);
    let live = LiveDisplay {
        stroke: StrokeKind::Layer,
        preview: true,
        gpu_stroke: true,
        pending_present: Some(CANVAS),
    };
    let outcome = frame.rebuild(Some(&doc), live, Some("0"));
    assert!(outcome.preview && outcome.gpu_stroke && outcome.solo && outcome.missing_solo);
    assert_eq!(outcome.pending_present, Some(CANVAS));
    assert!(frame.take_damage(CANVAS).is_empty());
    assert_eq!((frame.canvas_revision, frame.frame_revision), (1, 1));
    assert_eq!(
        frame.rebuild(Some(&doc), LiveDisplay::default(), None),
        RebuildOutcome::default()
    );
}

#[test]
fn first_dab_commit_and_restore() {
    use pictura_paint::{Stroke, StrokeConfig, StrokeSample};
    let prior = fixture();
    let mut doc = prior.clone();
    let mut frame = ViewFrame::default();
    frame.rebuild(Some(&doc), LiveDisplay::default(), None);
    let initial = levels(&mut frame, &doc);
    let mut stroke = Stroke::begin_at(&doc, "0", StrokeConfig::default()).unwrap();
    assert!(stroke.sample(
        &mut doc,
        StrokeSample {
            x: 128.0,
            y: 30.0,
            pressure: 1.0
        }
    ));
    let dirty = stroke.take_dirty().unwrap().intersect(CANVAS).unwrap();
    let pixels = display_region(&doc, dirty, true);
    frame.apply_refreshed_region(&doc, StrokeKind::Layer, dirty, dirty, pixels, None);
    let painted = levels(&mut frame, &doc);
    assert_ne!(painted[0], initial[0]);
    stroke.finish().unwrap();
    frame.rebuild(Some(&doc), LiveDisplay::default(), None);
    assert_eq!(levels(&mut frame, &doc), painted);
    frame.rebuild(Some(&prior), LiveDisplay::default(), None);
    assert_eq!(levels(&mut frame, &prior), initial);
}
