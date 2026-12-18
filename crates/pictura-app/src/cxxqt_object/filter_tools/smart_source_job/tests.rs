use std::sync::mpsc::channel;
use std::time::{Duration, Instant};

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
    FilterProxy::cold_smart_source(&doc, "0", 128 * 1024)?.decode()
}

fn wait_for_worker(job: &SmartSourceJob) {
    let deadline = Instant::now() + Duration::from_secs(5);
    while !job.running.as_ref().unwrap().thread.is_finished() {
        assert!(
            Instant::now() < deadline,
            "the preview worker did not retire"
        );
        std::thread::sleep(Duration::from_millis(1));
    }
}

#[test]
fn cold_preview_drops_superseded_work() {
    let mut job = SmartSourceJob::default();
    let (release, blocked) = channel();
    job.start(target(1), move || {
        blocked.recv_timeout(Duration::from_secs(5)).unwrap();
        prepare()
    });
    let old = job.running.as_ref().unwrap().thread.thread().id();
    job.discard();
    assert!(job.running.as_ref().unwrap().receiver.is_none());
    job.start(target(2), || panic!("a second worker would overlap"));
    assert_eq!(job.running.as_ref().unwrap().thread.thread().id(), old);
    assert!(job.pending());

    release.send(()).unwrap();
    wait_for_worker(&job);
    assert!(job.source(&target(2)).is_none());
    job.start(target(2), prepare);
    wait_for_worker(&job);
    let source = job
        .source(&target(2))
        .expect("the current worker delivered");
    let retained = Arc::downgrade(&source);
    let again = job.source(&target(2)).unwrap();
    assert!(Arc::ptr_eq(&source, &again));
    drop(source);
    drop(again);
    assert!(!job.pending());
    assert!(
        job.source(&target(3)).is_none(),
        "revision change invalidates the source"
    );
    assert!(retained.upgrade().is_none());

    job.start(target(3), prepare);
    wait_for_worker(&job);
    let retained = Arc::downgrade(&job.source(&target(3)).unwrap());
    assert!(retained.upgrade().is_some());
    job.discard();
    assert!(
        retained.upgrade().is_none(),
        "dialog close releases the retained source"
    );
}
