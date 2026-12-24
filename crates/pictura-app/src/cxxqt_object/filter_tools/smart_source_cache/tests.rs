use pictura_core::job::{self, JobProgress};
use pictura_core::{BitDepth, ColorMode, Document, LayerParts, LayerStack, PsdRect, SmartObject};
use pictura_render::FilterProxy;

use super::*;

fn target(revision: u64) -> Target {
    Target {
        generation: 1,
        revision,
        path: "0".into(),
        payload: 0,
    }
}

fn prepare() -> Option<Prepared> {
    let source = Document::new(8, 8, ColorMode::Rgb, BitDepth::Eight);
    let mut object = SmartObject::default();
    object.kind = pictura_core::SmartObjectKind::Embedded;
    object.set_payload(pictura_codec::write_psd(&source).unwrap());
    let mut doc = source;
    doc.layers = LayerStack::from_layers(vec![pictura_codec::layer_from_parts(LayerParts {
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 8,
            right: 8,
        },
        smart_object: Some(object),
        ..Default::default()
    })]);
    FilterProxy::cold_smart_source(&doc, "0", 128 * 1024)?.decode(&doc)
}

#[test]
fn cold_preview_reuses_and_releases_its_source() {
    let view = SmartSourceCache::default();
    let worker = view.clone();
    let source = worker.get_or_decode(&target(1), prepare).expect("decoded");
    let again = view
        .get_or_decode(&target(1), || panic!("a control change decoded again"))
        .unwrap();
    assert!(Arc::ptr_eq(&source, &again));

    let retained = Arc::downgrade(&source);
    drop((source, again));
    assert!(retained.upgrade().is_some(), "kept between requests");
    let next = view.get_or_decode(&target(2), || {
        assert!(
            retained.upgrade().is_none(),
            "the old reservation is released before the next decode"
        );
        prepare()
    });
    let retained = Arc::downgrade(&next.expect("decoded"));
    drop((view, worker));
    assert!(retained.upgrade().is_none(), "dialog close releases it");
}

#[test]
fn cold_preview_drops_superseded_work() {
    let mut view = SmartSourceCache::default();
    let late = view.clone();
    view = SmartSourceCache::default();
    assert!(late.get_or_decode(&target(1), prepare).is_some());
    let mut decoded = false;
    let current = view.get_or_decode(&target(1), || {
        decoded = true;
        prepare()
    });
    assert!(
        current.is_some() && decoded,
        "a late result reached the view"
    );
}

#[test]
fn cold_preview_remembers_refusals_but_not_cancellation() {
    let cache = SmartSourceCache::default();
    let token = JobProgress::new();
    let stopped = job::scope(&token, || {
        cache.get_or_decode(&target(1), || {
            token.cancel();
            prepare()
        })
    });
    assert!(stopped.is_none(), "the decoder ignored cancellation");
    assert!(cache.get_or_decode(&target(1), prepare).is_some());

    assert!(cache.get_or_decode(&target(2), || None).is_none());
    assert!(cache
        .get_or_decode(&target(2), || panic!("a refusal was retried"))
        .is_none());
}
