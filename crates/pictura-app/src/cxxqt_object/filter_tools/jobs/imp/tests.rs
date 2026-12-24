use super::*;
use crate::cxxqt_object::helpers_composite::current_buffer;
use crate::cxxqt_object::impl_filters::{apply_filter_active, apply_op_active_region};
use crate::cxxqt_object::presentation::Presentation;
use crate::cxxqt_object::tests::pixel_layer;
use crate::layer_target::LayerTarget;
use pictura_core::{BitDepth, ColorMode, PsdRect};
use pictura_render::DocumentComposite;

/// A 96×80 layer of diagonal stripes, so every filter here changes it.
fn striped() -> PictureViewRust {
    let mut doc = Document::new(96, 80, ColorMode::Rgb, BitDepth::Eight);
    let mut layer = pixel_layer("px", 96, 80, (0, 0, 0));
    for (c, ch) in layer
        .channels_mut()
        .iter_mut()
        .filter(|c| c.id >= 0)
        .enumerate()
    {
        ch.data = (0..96 * 80)
            .map(|i| {
                if (i % 96 + i / 96 + c) % 7 < 3 {
                    30u8
                } else {
                    220
                }
            })
            .collect::<Vec<_>>()
            .into();
    }
    doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
    let rendered = current_buffer(&doc, false);
    DocumentComposite::new(&mut doc).store(&rendered);
    let mut rust = PictureViewRust {
        session: crate::cxxqt_object::document_session::DocumentSession::with_document(doc),
        layer_target: LayerTarget::only("0"),
        gpu_compute: false,
        ..Default::default()
    };
    let r = &mut rust;
    r.session.history.capture_live(
        r.session.doc.as_mut().expect("document"),
        &None,
        &r.layer_target,
        "Open",
    );
    rust
}

fn red(rust: &PictureViewRust) -> Vec<u8> {
    rust.session.doc.as_ref().unwrap().layers[0].channels()[0]
        .data
        .to_vec()
}

fn blur() -> Filter {
    Filter::GaussianBlur { radius: 3.0 }
}

fn whole() -> PsdRect {
    PsdRect {
        top: 0,
        left: 0,
        bottom: 80,
        right: 96,
    }
}

/// Land a started commit, as the bridge does once the worker is done.
fn finish(rust: &mut PictureViewRust) -> Option<Presentation> {
    commit_finish(rust).ok().flatten()
}

#[test]
fn a_background_commit_matches_the_synchronous_one_and_records_its_label() {
    let mut sync = striped();
    apply_filter_active(&mut sync, "gaussian-blur", &[3.0], true).expect("sync commit");

    let mut rust = striped();
    let before = red(&rust);
    assert!(commit_start(
        &mut rust,
        vec![blur()],
        "Filter: Gaussian Blur".into(),
        None
    ));
    assert_eq!(red(&rust), before, "the live document waits for finish");
    let refresh = finish(&mut rust).expect("committed");
    assert!(!refresh.regions.is_empty());
    assert_eq!(red(&rust), red(&sync));
    assert_eq!(rust.session.history.count(), 2);
    assert_eq!(rust.session.history.label(1), "Filter: Gaussian Blur");
    // The picture after the commit is the one a recomposite produces.
    let doc = rust.session.doc.as_ref().unwrap();
    let whole = PsdRect {
        top: 0,
        left: 0,
        bottom: doc.height as i32,
        right: doc.width as i32,
    };
    let served = crate::cxxqt_object::picture::picture_region(doc, &rust, whole);
    assert_eq!(served.data, current_buffer(doc, false).data);
}

#[test]
fn a_commit_reuses_a_finished_exact_preview() {
    let mut rust = striped();
    assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 0.5));
    while exact_preview_busy(&mut rust) {
        std::thread::yield_now();
    }
    let picture = exact_preview_poll(&mut rust).expect("exact picture");
    assert_eq!((picture.width, picture.height), (48, 40));
    assert!(exact_preview_poll(&mut rust).is_none(), "handed over once");
    // Swap the layer the preview filtered for a marker: a reused preview
    // commits the marker, a fresh filter would not.
    let marker = {
        let preview = rust.filter_jobs.preview.as_mut().unwrap();
        let (_, exact) = preview.done.as_mut().unwrap();
        exact.layer.channels_mut()[0].data.as_mut_slice().fill(7);
        exact.layer.clone()
    };
    assert!(commit_start(&mut rust, vec![blur()], "Filter".into(), None));
    finish(&mut rust).expect("committed");
    assert_eq!(red(&rust), marker.channels()[0].data.to_vec());
}

#[test]
fn a_newer_exact_preview_supersedes_an_older_one() {
    let mut rust = striped();
    assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 0.5));
    let sharper = Filter::GaussianBlur { radius: 1.0 };
    assert!(exact_preview_start(
        &mut rust,
        vec![sharper.clone()],
        whole(),
        0.5
    ));
    while exact_preview_busy(&mut rust) {
        std::thread::yield_now();
    }
    exact_preview_poll(&mut rust).expect("the latest picture");
    let preview = rust.filter_jobs.preview.as_ref().unwrap();
    assert_eq!(preview.done.as_ref().unwrap().0.filters, vec![sharper]);
}

#[test]
fn a_refused_commit_keeps_the_document_and_history() {
    let mut rust = striped();
    rust.session.doc.as_mut().unwrap().layers[0].lock =
        pictura_core::LockFlags::default().with(pictura_core::LockFlags::PIXELS, true);
    let before = red(&rust);
    assert!(!commit_start(
        &mut rust,
        vec![blur()],
        "Filter".into(),
        None
    ));
    assert!(rust.filters.error().is_some());
    assert!(rust.filter_jobs.commit.is_none());
    assert_eq!(red(&rust), before);
    assert_eq!(rust.session.history.count(), 1);
}

#[test]
fn the_section_render_matches_a_section_preview_and_leaves_the_document() {
    let section = PsdRect {
        top: 20,
        left: 30,
        bottom: 50,
        right: 70,
    };
    let mut previewed = striped();
    apply_filter_active_region_section(&mut previewed, section);
    let expected = previewed.session.doc.as_ref().unwrap().layers[0].channels()[0]
        .data
        .to_vec();

    let mut rust = striped();
    let before = red(&rust);
    let shown = section_buffer(&mut rust, &blur(), section).expect("section");
    assert_eq!(red(&rust), before, "the document is untouched");
    assert_eq!((shown.width, shown.height), (40, 30));
    for row in 0..30usize {
        for col in 0..40usize {
            let doc_i = (20 + row) * 96 + 30 + col;
            assert_eq!(shown.data[row * 40 + col], expected[doc_i], "({col},{row})");
        }
    }
}

fn apply_filter_active_region_section(rust: &mut PictureViewRust, section: PsdRect) {
    crate::cxxqt_object::impl_filters::apply_filter_active_region(
        rust,
        "gaussian-blur",
        &[3.0],
        false,
        Some(section),
    )
    .expect("section preview");
}

#[test]
fn job_writers_keep_no_composite_for_a_layered_document() {
    let rust = striped();
    let doc = rust.session.doc.as_ref().expect("document");
    let filtered_layer = filter_layer(doc, "0", &[blur()], None, false).expect("filter the layer");
    let mut filtered = doc.clone();
    *pictura_render::resolve_path_mut(&mut filtered, "0").expect("layer") = filtered_layer;
    let full = pictura_render::composite_rgba(&filtered);

    // A pre-rendered job buffer is not kept: the display tiles hold what is
    // shown (#1216).
    let mut live = doc.clone();
    DocumentComposite::new(&mut live).store(&full);
    assert!(!DocumentComposite::is_stored(&live));

    // A job region is exact and is not kept either.
    let region = PsdRect {
        top: 0,
        left: 0,
        bottom: 40,
        right: 48,
    };
    let buffer = pictura_render::composite(pictura_render::CompositeRequest::region(
        &filtered, region, false,
    ))
    .0;
    let mut patched = doc.clone();
    DocumentComposite::new(&mut patched).patch(&buffer, 0, 0);
    assert!(!DocumentComposite::is_stored(&patched));
    let plane = 40 * 48;
    for y in 0..40 {
        for x in 0..48 {
            assert_eq!(buffer.data[y * 48 + x], full.data[y * 96 + x]);
            assert_eq!(
                buffer.data[plane + y * 48 + x],
                full.data[96 * 80 + y * 96 + x]
            );
        }
    }
}

#[test]
fn delayed_commit_discards_a_new_live_edit() {
    let mut rust = striped();
    rust.filter_jobs.commit_delay_for_test = 100;
    assert!(commit_start(&mut rust, vec![blur()], "Blur".into(), None));
    rust.session.doc.as_mut().unwrap().layers[0].name = "Live edit".into();
    rust.preview_edit(&crate::cxxqt_object::edit::Edit::Meta);
    assert!(commit_finish(&mut rust).is_err());
    assert_eq!(
        rust.filter_jobs.commit_status,
        ErrorCode::Cancelled.status()
    );
    assert_eq!(
        rust.session.doc.as_ref().unwrap().layers[0].name,
        "Live edit"
    );
}

#[test]
fn delayed_commit_preserves_a_new_named_snapshot() {
    let mut rust = striped();
    rust.filter_jobs.commit_delay_for_test = 100;
    assert!(commit_start(&mut rust, vec![blur()], "Blur".into(), None));
    let snapshot = crate::history::Snapshot {
        doc: rust.session.doc.snapshot().unwrap(),
        selection: rust.session.selection.clone(),
        quick_mask: None,
    };
    rust.session
        .history
        .add_snapshot("New snapshot", snapshot, rust.layer_target.clone());
    assert!(commit_finish(&mut rust).is_err());
    assert_eq!(
        rust.filter_jobs.commit_status,
        ErrorCode::Cancelled.status()
    );
    assert_eq!(rust.session.history.snapshot_label(0), "New snapshot");
}

fn cancel_commit_at(stage: &'static str) {
    let mut rust = striped();
    if stage == "color-band" {
        rust.session
            .doc
            .as_mut()
            .unwrap()
            .source
            .set_working_profile(Some(pictura_codec::Profile::adobe_rgb().to_icc().into()));
    }
    rust.session.selection = Some(Selection::rect(96, 80, 8, 8, 60, 50));
    let before = rust.session.doc.as_ref().unwrap().layers[0]
        .channels()
        .to_vec();
    let composite = current_buffer(rust.session.doc.as_ref().unwrap(), false);
    let selection = rust.session.selection.clone();
    let dirty = rust.session.dirty;
    let history = rust.session.history.count();
    let token = pictura_core::job::JobProgress::new();
    let checkpoint = super::test_support::pause_once(&token, stage);
    rust.filter_jobs.next_token_for_test = Some(token.clone());
    assert!(commit_start(&mut rust, vec![blur()], "Filter".into(), None));
    let reached = checkpoint.wait();
    token.cancel();
    checkpoint.release();
    let result = commit_finish(&mut rust);
    assert!(reached, "commit never reached {stage}");
    assert!(
        !checkpoint.did_work(),
        "cancelled worker continued after {stage}"
    );
    assert!(result.is_err());
    assert_eq!(
        rust.filter_jobs.commit_status,
        ErrorCode::Cancelled.status()
    );
    assert_eq!(
        rust.session.doc.as_ref().unwrap().layers[0].channels(),
        &before
    );
    assert_eq!(
        current_buffer(rust.session.doc.as_ref().unwrap(), false),
        composite
    );
    assert_eq!(rust.session.selection, selection);
    assert_eq!(rust.session.dirty, dirty);
    assert_eq!(rust.session.history.count(), history);
}

#[test]
fn cancelled_filter_commit_preserves_state() {
    cancel_commit_at("filter-applied");
}

#[test]
fn cancel_filter_worker_stages() {
    for stage in [
        "composite",
        "composite-allocate",
        "composite-band",
        "color-band",
        "composite-patch",
        "history",
    ] {
        cancel_commit_at(stage);
    }
}

#[test]
fn flat_composite_retile_cancels_after_allocation_and_copy() {
    let width = (pictura_core::TILE * 400) as u32;
    let mut doc = Document::with_uniform_composite(width, 2, ColorMode::Rgb, BitDepth::Eight, 83);
    doc.composite
        .edit_data(|data| *data = data.to_vec().into())
        .unwrap();
    assert!(doc.composite_is_authoritative());
    assert!(!doc.composite.data.is_tiled());
    for stage in ["composite-retile-allocate", "composite-retile"] {
        let token = pictura_core::job::JobProgress::new();
        let hold = super::test_support::pause_once(&token, stage);
        let worker_token = token.clone();
        let mut staged = doc.clone();
        let worker = std::thread::spawn(move || {
            let buffer = PixelBuffer::new(8, 2, 4);
            let result = pictura_core::job::scope(&worker_token, || {
                super::composite::patch(&mut staged, &buffer, 0, 0)
            });
            (result, staged)
        });
        let reached = hold.wait();
        token.cancel();
        hold.release();
        let (result, staged) = worker.join().unwrap();
        assert!(reached, "retile never reached {stage}");
        assert!(!hold.did_work());
        assert_eq!(result.unwrap_err().code(), ErrorCode::Cancelled);
        assert!(!staged.composite.data.is_tiled());
        assert_eq!(staged.composite.data, doc.composite.data);
    }
}

#[test]
fn wide_display_profile_matches_and_cancels_after_one_chunk() {
    let width = 131_075;
    let mut doc = Document::new(width, 3, ColorMode::Rgb, BitDepth::Eight);
    doc.source
        .set_working_profile(Some(pictura_codec::Profile::adobe_rgb().to_icc().into()));
    let mut input = PixelBuffer::new(width, 3, 4);
    for (index, value) in input.data.iter_mut().enumerate() {
        *value = ((index + index / 97) % 251) as u8;
    }
    let expected = pictura_codec::buffer_to_srgb(&doc, &input).into_owned();
    assert_ne!(expected, input);
    let active = JobProgress::new();
    let actual = pictura_core::job::scope(&active, || composite::display(&doc, &input)).unwrap();
    assert_eq!(actual, expected);

    let cancelled = JobProgress::new();
    let pause = super::test_support::pause_once(&cancelled, "color-band");
    let worker_token = cancelled.clone();
    let worker = std::thread::spawn(move || {
        pictura_core::job::scope(&worker_token, || composite::display(&doc, &input))
    });
    let reached = pause.wait();
    cancelled.cancel();
    pause.release();
    let error = worker.join().unwrap().unwrap_err();
    assert_eq!(error.code(), ErrorCode::Cancelled);
    assert!(reached && !pause.did_work());
}

#[test]
fn cancelled_filter_before_publication() {
    let mut rust = striped();
    let before = red(&rust);
    let history = rust.session.history.count();
    let token = pictura_core::job::JobProgress::new();
    rust.filter_jobs.next_token_for_test = Some(token.clone());
    assert!(commit_start(&mut rust, vec![blur()], "Filter".into(), None));
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    while rust.filter_jobs.commit_running() && std::time::Instant::now() < deadline {
        std::thread::yield_now();
    }
    assert!(!rust.filter_jobs.commit_running(), "worker did not finish");
    token.cancel();
    assert!(commit_finish(&mut rust).is_err());
    assert_eq!(
        rust.filter_jobs.commit_status,
        ErrorCode::Cancelled.status()
    );
    assert_eq!(red(&rust), before);
    assert_eq!(rust.session.history.count(), history);
}

#[test]
fn superseded_filter_preview_stops() {
    let mut rust = striped();
    let before = red(&rust);
    let token = pictura_core::job::JobProgress::new();
    let checkpoint = super::test_support::pause_once(&token, "preview-filtered");
    rust.filter_jobs.next_token_for_test = Some(token.clone());
    assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 0.5));
    let reached = checkpoint.wait();
    let latest = Filter::GaussianBlur { radius: 1.0 };
    assert!(exact_preview_start(
        &mut rust,
        vec![latest.clone()],
        whole(),
        0.5
    ));
    let superseded = token.cancelled();
    checkpoint.release();
    let old_stopped = checkpoint.wait_finished();
    let continued = checkpoint.did_work();
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    while exact_preview_busy(&mut rust) && std::time::Instant::now() < deadline {
        std::thread::yield_now();
    }
    assert!(
        !exact_preview_busy(&mut rust),
        "latest preview did not finish"
    );
    assert!(reached, "preview never reached its checkpoint");
    assert!(superseded, "old worker was not cancelled");
    assert!(
        old_stopped && !continued,
        "old worker did not stop at the checkpoint"
    );
    assert!(exact_preview_poll(&mut rust).is_some());
    assert_eq!(
        rust.filter_jobs
            .preview
            .as_ref()
            .unwrap()
            .done
            .as_ref()
            .unwrap()
            .0
            .filters,
        vec![latest]
    );
    assert_eq!(red(&rust), before);
}

#[test]
fn matching_filter_preview_transfers_cancellation() {
    let mut rust = striped();
    let token = pictura_core::job::JobProgress::new();
    let checkpoint = super::test_support::pause_once(&token, "preview-filtered");
    rust.filter_jobs.next_token_for_test = Some(token.clone());
    assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 0.5));
    let reached = checkpoint.wait();
    assert!(commit_start(&mut rust, vec![blur()], "Filter".into(), None));
    let kept = !token.cancelled();
    rust.filter_jobs.cancel_all();
    let cancelled = token.cancelled();
    checkpoint.release();
    let stopped = super::test_support::wait_jobs_stopped(&token);
    assert!(reached, "preview never reached its checkpoint");
    assert!(stopped, "transferred workers did not stop");
    assert!(kept, "matching preview was cancelled during handoff");
    assert!(cancelled, "commit did not cancel its transferred preview");
    let retirement = super::retirement::current();
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    while retirement.pending() && std::time::Instant::now() < deadline {
        std::thread::yield_now();
    }
    assert!(!retirement.pending(), "the cancelled commit was not reaped");

    let mut rust = striped();
    let token = pictura_core::job::JobProgress::new();
    let checkpoint = super::test_support::pause_once(&token, "preview-filtered");
    let reused = super::test_support::pause_once(&token, "commit-reused-preview");
    rust.filter_jobs.next_token_for_test = Some(token);
    assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 0.5));
    let reached = checkpoint.wait();
    assert!(commit_start(&mut rust, vec![blur()], "Filter".into(), None));
    checkpoint.release();
    let reused_result = reused.wait();
    reused.release();
    let result = commit_finish(&mut rust);
    assert!(reached, "matching preview did not start");
    assert!(reused_result, "commit did not reuse the preview result");
    assert!(result.ok().flatten().is_some());
}

#[test]
fn stale_filter_preview_handoff() {
    let mut rust = striped();
    let token = pictura_core::job::JobProgress::new();
    let checkpoint = super::test_support::pause_once(&token, "preview-filtered");
    rust.filter_jobs.next_token_for_test = Some(token.clone());
    assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 0.5));
    let reached = checkpoint.wait();
    assert!(commit_start(&mut rust, vec![blur()], "Filter".into(), None));
    rust.session.doc.as_mut().unwrap().layers[0].name = "Live edit".into();
    rust.preview_edit(&crate::cxxqt_object::edit::Edit::Meta);
    let pixels = red(&rust);
    let history = rust.session.history.current_id();
    let dirty = rust.session.dirty;
    checkpoint.release();
    let result = commit_finish(&mut rust);
    let stopped = super::test_support::wait_jobs_stopped(&token);
    assert!(reached, "preview never reached its checkpoint");
    assert!(result.is_err());
    assert!(token.cancelled() && stopped, "stale workers did not stop");
    assert_eq!(
        rust.session.doc.as_ref().unwrap().layers[0].name,
        "Live edit"
    );
    assert_eq!(red(&rust), pixels);
    assert_eq!(rust.session.history.current_id(), history);
    assert_eq!(rust.session.dirty, dirty);
    assert_eq!(
        rust.filter_jobs.commit_status,
        ErrorCode::Cancelled.status()
    );
}

#[test]
fn a_cancelled_preview_is_not_reused() {
    let mut rust = striped();
    let token = pictura_core::job::JobProgress::new();
    let checkpoint = super::test_support::pause_once(&token, "preview-filtered");
    rust.filter_jobs.next_token_for_test = Some(token.clone());
    assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 0.5));
    let reached = checkpoint.wait();
    assert!(exact_preview_start(
        &mut rust,
        vec![Filter::GaussianBlur { radius: 1.0 }],
        whole(),
        0.5,
    ));
    assert!(commit_start(&mut rust, vec![blur()], "Filter".into(), None));
    checkpoint.release();
    let result = commit_finish(&mut rust);
    let stopped = super::test_support::wait_jobs_stopped(&token);
    assert!(reached && token.cancelled() && stopped);
    assert!(
        result.ok().flatten().is_some(),
        "cancelled preview was reused"
    );
    let mut synchronous = striped();
    apply_filter_active(&mut synchronous, "gaussian-blur", &[3.0], true).unwrap();
    assert_eq!(red(&rust), red(&synchronous));
}

#[test]
fn reopened_preview_waits_for_retiring_worker() {
    let mut rust = striped();
    let token = JobProgress::new();
    let old = super::test_support::pause_once(&token, "preview-filtered");
    rust.filter_jobs.next_token_for_test = Some(token.clone());
    assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 0.5));
    let reached = old.wait();
    rust.filter_jobs.cancel_preview();
    assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 0.5));
    assert!(rust.filter_jobs.preview.as_ref().unwrap().running.is_none());
    assert!(rust.filter_jobs.retiring_preview.is_some());
    old.release();
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    while exact_preview_busy(&mut rust) && std::time::Instant::now() < deadline {
        std::thread::yield_now();
    }
    assert!(reached && token.cancelled());
    assert!(rust.filter_jobs.retiring_preview.is_none());
    assert!(exact_preview_poll(&mut rust).is_some());
}

#[test]
fn returning_to_cancelled_preview_starts_fresh_work() {
    let mut rust = striped();
    let token = pictura_core::job::JobProgress::new();
    let checkpoint = super::test_support::pause_once(&token, "preview-filtered");
    rust.filter_jobs.next_token_for_test = Some(token.clone());
    assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 0.5));
    let reached = checkpoint.wait();
    assert!(exact_preview_start(
        &mut rust,
        vec![Filter::GaussianBlur { radius: 1.0 }],
        whole(),
        0.5,
    ));
    assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 0.5));
    checkpoint.release();
    let stopped = super::test_support::wait_jobs_stopped(&token);
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    while exact_preview_busy(&mut rust) && std::time::Instant::now() < deadline {
        std::thread::yield_now();
    }
    assert!(reached && stopped && token.cancelled());
    assert!(
        exact_preview_poll(&mut rust).is_some(),
        "cancelled request was not restarted"
    );
}

fn masked() -> PictureViewRust {
    let mut rust = striped();
    let mask = pictura_core::LayerMask {
        rect: whole(),
        data: Some((0..96 * 80).map(|i| (i % 251) as u8).collect()),
        ..Default::default()
    };
    rust.session.doc.as_mut().unwrap().layers[0].mask = Some(mask);
    rust.layers.set_edit_target(Some("0".into()));
    rust
}

#[test]
fn mask_filter_worker_matches_synchronous_result() {
    let mut synchronous = masked();
    let op = ActiveOp::Filters(vec![blur()]);
    apply_op_active_region(&mut synchronous, &op, true, None, false).unwrap();
    let expected = synchronous.session.doc.as_ref().unwrap().layers[0]
        .mask
        .clone();

    let mut rust = masked();
    assert!(commit_start(&mut rust, vec![blur()], "Filter".into(), None));
    assert!(finish(&mut rust).is_some());
    assert_eq!(rust.session.doc.as_ref().unwrap().layers[0].mask, expected);
}

#[test]
fn smart_filter_mask_worker_previews_reverts_and_commits() {
    fn coverage(rust: &PictureViewRust) -> Vec<u8> {
        pictura_render::mask_coverage_layer(rust.session.doc.as_ref().unwrap(), "0/@sf")
            .unwrap()
            .data
            .unwrap()
            .to_vec()
    }

    let mut rust = striped();
    let doc = rust.session.doc.as_mut().unwrap();
    assert!(pictura_render::convert_to_smart_object(doc, "0"));
    let step = super::super::super::smart_apply::single_step("gaussian-blur", &[2.0]).unwrap();
    let record = pictura_render::smart_filter_record(&[step], false).unwrap();
    let mask = pictura_core::FilterMask {
        rect: whole(),
        data: (0..96 * 80).map(|i| (i % 251) as u8).collect(),
    };
    assert!(pictura_render::apply_smart_filter(
        doc,
        "0",
        record,
        Some(mask)
    ));
    rust.layers.set_edit_target(Some("0/@sf".into()));

    let before = coverage(&rust);
    let history = rust.session.history.count();
    assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 0.5));
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    while exact_preview_busy(&mut rust) && std::time::Instant::now() < deadline {
        std::thread::yield_now();
    }
    let picture = exact_preview_poll(&mut rust).expect("filtered Smart Filter mask preview");
    let doc = rust.session.doc.as_ref().unwrap();
    let expected = smart::preview_picture(doc, whole(), 0.5).expect("reduced document composite");
    assert_eq!(picture, expected);
    let previewed = coverage(&rust);
    assert_ne!(before, previewed);
    assert!(cancel_filter_preview(&mut rust).is_some());
    assert_eq!(coverage(&rust), before);
    assert_eq!(rust.session.history.count(), history);

    assert!(commit_start(
        &mut rust,
        vec![blur()],
        "Filter Mask Blur".into(),
        None
    ));
    assert!(finish(&mut rust).is_some());
    assert_eq!(coverage(&rust), previewed);
    assert_eq!(rust.session.history.count(), history + 1);
    let layer = &rust.session.doc.as_ref().unwrap().layers[0];
    assert!(layer.mask.is_none());
    assert_eq!(layer.smart_object().unwrap().smart_filters.len(), 1);
}

#[test]
fn cancelled_mask_filter_preserves_coverage() {
    let mut rust = masked();
    let before = rust.session.doc.as_ref().unwrap().layers[0].mask.clone();
    let history = rust.session.history.count();
    let token = pictura_core::job::JobProgress::new();
    let checkpoint = super::test_support::pause_once(&token, "mask-writeback");
    rust.filter_jobs.next_token_for_test = Some(token.clone());
    assert!(commit_start(&mut rust, vec![blur()], "Filter".into(), None));
    let reached = checkpoint.wait();
    token.cancel();
    checkpoint.release();
    let result = commit_finish(&mut rust);
    assert!(reached && result.is_err());
    assert_eq!(rust.session.doc.as_ref().unwrap().layers[0].mask, before);
    assert_eq!(rust.session.history.count(), history);
}

#[test]
fn a_preview_from_an_old_selection_is_not_reused() {
    let mut rust = striped();
    let token = pictura_core::job::JobProgress::new();
    let checkpoint = super::test_support::pause_once(&token, "preview-filtered");
    rust.filter_jobs.next_token_for_test = Some(token);
    assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 0.5));
    let reached = checkpoint.wait();
    let selection = Selection::rect(96, 80, 10, 10, 30, 30);
    rust.session.set_selection(Some(selection.clone()));
    assert!(commit_start(&mut rust, vec![blur()], "Filter".into(), None));
    checkpoint.release();
    let result = commit_finish(&mut rust);
    assert!(reached && result.ok().flatten().is_some());

    let mut synchronous = striped();
    synchronous.session.set_selection(Some(selection));
    apply_filter_active(&mut synchronous, "gaussian-blur", &[3.0], true).unwrap();
    assert_eq!(red(&rust), red(&synchronous));
}

#[test]
fn streamed_commit_composite_matches_full_and_clipped() {
    let rust = striped();
    let doc = rust.session.doc.as_ref().unwrap();
    for rect in [
        whole(),
        PsdRect {
            top: 7,
            left: 9,
            bottom: 69,
            right: 77,
        },
    ] {
        let streamed = super::composite::composite(doc, rect).unwrap();
        let direct =
            pictura_render::composite(pictura_render::CompositeRequest::region(doc, rect, false)).0;
        assert_eq!(streamed, direct);
    }
    let token = JobProgress::new();
    token.cancel();
    let cancelled = pictura_core::job::scope(&token, || super::composite::composite(doc, whole()));
    assert!(cancelled.is_err());
}

#[test]
fn streamed_commit_composite_preserves_effects_and_blending() {
    let mut rust = striped();
    let doc = rust.session.doc.as_mut().unwrap();
    doc.global_light.angle = 117;
    doc.global_light.altitude = 48;
    let mut styled = pixel_layer("styled", 96, 80, (90, 160, 220));
    let alpha = styled
        .channels_mut()
        .iter_mut()
        .find(|channel| channel.id == -1)
        .unwrap();
    alpha.data = (0..96 * 80)
        .map(|i| {
            let (x, y) = (i % 96, i / 96);
            if (22..70).contains(&x) && (14..57).contains(&y) {
                255u8
            } else {
                0u8
            }
        })
        .collect::<Vec<_>>()
        .into();
    styled.blend = pictura_core::BlendMode::Multiply;
    styled.opacity = 180;
    pictura_render::set_layer_style_value(&mut styled, "dropShadow.on", 1.0);
    pictura_render::set_layer_style_value(&mut styled, "dropShadow.useGlobalLight", 1.0);
    pictura_render::set_layer_style_value(&mut styled, "dropShadow.distance", 11.0);
    pictura_render::set_layer_style_value(&mut styled, "dropShadow.size", 8.0);
    let base = doc.layers[0].clone();
    doc.layers = pictura_core::LayerStack::from_layers(vec![base, styled]);
    for rect in [
        whole(),
        PsdRect {
            top: 9,
            left: 7,
            bottom: 73,
            right: 83,
        },
    ] {
        let streamed = super::composite::composite(doc, rect).unwrap();
        let direct =
            pictura_render::composite(pictura_render::CompositeRequest::region(doc, rect, false)).0;
        assert_eq!(
            streamed, direct,
            "effect or blend differed across composite bands"
        );
    }
}

#[test]
fn streamed_display_conversion_matches_full_profiled_conversion() {
    let mut rust = striped();
    let doc = rust.session.doc.as_mut().unwrap();
    doc.source
        .set_working_profile(Some(pictura_codec::Profile::adobe_rgb().to_icc().into()));
    let buffer = current_buffer(doc, false);
    let expected = pictura_codec::buffer_to_srgb(doc, &buffer).into_owned();
    let actual = super::composite::display(doc, &buffer).unwrap();
    assert_eq!(actual, expected);
}

#[test]
fn streamed_composite_patch_matches_full_patch() {
    let rust = striped();
    let mut streamed = rust.session.doc.as_ref().unwrap().clone();
    streamed
        .composite
        .edit_data(|data| *data = data.to_vec().into())
        .unwrap();
    assert!(!streamed.composite.data.is_tiled());
    let mut direct = streamed.clone();
    let rect = PsdRect {
        top: 7,
        left: 9,
        bottom: 69,
        right: 77,
    };
    let buffer = pictura_render::composite(pictura_render::CompositeRequest::region(
        &direct, rect, false,
    ))
    .0;
    pictura_render::DocumentComposite::new(&mut direct).patch(&buffer, rect.left, rect.top);
    super::composite::patch(&mut streamed, &buffer, rect.left, rect.top).unwrap();
    assert_eq!(streamed.composite, direct.composite);
}

#[test]
fn streamed_composite_store_matches_non_rgb_store() {
    let rust = striped();
    let mut streamed = rust.session.doc.as_ref().unwrap().clone();
    streamed.mode = ColorMode::Grayscale;
    streamed
        .composite
        .replace(PixelBuffer::new(96, 80, 2))
        .unwrap();
    let mut direct = streamed.clone();
    let buffer = current_buffer(&direct, false);
    pictura_render::DocumentComposite::new(&mut direct).store(&buffer);
    super::composite::store(&mut streamed, &buffer).unwrap();
    assert_eq!(streamed.composite, direct.composite);
}

#[test]
fn streamed_composite_matches_banded_plan_with_effects_and_blends() {
    let (width, height) = (192, 200);
    let mut doc = Document::new(width, height, ColorMode::Rgb, BitDepth::Eight);
    doc.global_light.angle = 117;
    doc.global_light.altitude = 48;
    let base = pixel_layer("base", width, height, (200, 150, 100));
    let mut styled = pixel_layer("styled", width, height, (90, 160, 220));
    let alpha = styled
        .channels_mut()
        .iter_mut()
        .find(|channel| channel.id == -1)
        .unwrap();
    alpha.data = (0..width * height)
        .map(|i| {
            let (x, y) = (i % width, i / width);
            if (31..160).contains(&x) && (14..179).contains(&y) {
                255u8
            } else {
                0u8
            }
        })
        .collect::<Vec<_>>()
        .into();
    styled.blend = pictura_core::BlendMode::Multiply;
    styled.opacity = 180;
    pictura_render::set_layer_style_value(&mut styled, "dropShadow.on", 1.0);
    pictura_render::set_layer_style_value(&mut styled, "dropShadow.useGlobalLight", 1.0);
    pictura_render::set_layer_style_value(&mut styled, "dropShadow.distance", 11.0);
    pictura_render::set_layer_style_value(&mut styled, "dropShadow.size", 8.0);
    doc.layers = pictura_core::LayerStack::from_layers(vec![base, styled]);
    let rect = PsdRect {
        top: 0,
        left: 0,
        right: width as i32,
        bottom: height as i32,
    };
    let actual = super::composite::composite(&doc, rect).unwrap();
    let expected =
        pictura_render::composite(pictura_render::CompositeRequest::whole(&doc, false)).0;
    assert_eq!(actual, expected);
}

mod target_workers;
