use super::*;
use crate::cxxqt_object::filter_tools::smart_apply;

#[test]
fn quick_mask_worker_commits_once_and_cancel_preserves_coverage() {
    for selected in [false, true] {
        let mut rust = striped();
        rust.session.quick_mask.active = true;
        rust.session.quick_mask.selected = selected;
        rust.session.quick_mask.coverage = Some(Selection::rect(96, 80, 20, 20, 30, 30));
        let baseline = rust.session.quick_mask.coverage.clone();
        let history = rust.session.history.count();
        let token = JobProgress::new();
        let pause = super::test_support::pause_once(&token, "filter-applied");
        rust.filter_jobs.next_token_for_test = Some(token.clone());
        assert!(super::quick_mask::commit_start(
            &mut rust,
            vec![blur()],
            "Quick Mask Blur".into(),
            None
        ));
        let reached = pause.wait();
        token.cancel();
        pause.release();
        assert!(commit_finish(&mut rust).is_err());
        assert!(pause.wait_finished());
        assert!(reached && !pause.did_work());
        assert_eq!(rust.session.quick_mask.coverage, baseline);
        assert_eq!(rust.session.history.count(), history);
        assert!(super::quick_mask::commit_start(
            &mut rust,
            vec![blur()],
            "Quick Mask Blur".into(),
            None
        ));
        assert!(commit_finish(&mut rust).unwrap().is_some());
        assert_ne!(rust.session.quick_mask.coverage, baseline);
        assert_eq!(rust.session.history.count(), history + 1);
    }
}

#[test]
fn quick_mask_worker_rejects_stale_presentation_state() {
    let mut rust = striped();
    rust.session.quick_mask.active = true;
    rust.session.quick_mask.coverage = Some(Selection::rect(96, 80, 20, 20, 30, 30));
    let baseline = rust.session.quick_mask.coverage.clone();
    let history = rust.session.history.count();
    let token = JobProgress::new();
    let pause = super::test_support::pause_once(&token, "filter-applied");
    rust.filter_jobs.next_token_for_test = Some(token);
    assert!(super::quick_mask::commit_start(
        &mut rust,
        vec![blur()],
        "Quick Mask Blur".into(),
        None
    ));
    let reached = pause.wait();
    rust.session.quick_mask.opacity = 75;
    let result = commit_finish(&mut rust);
    pause.release();
    assert!(pause.wait_finished());
    assert!(reached && result.is_err());
    assert_eq!(rust.session.quick_mask.coverage, baseline);
    assert_eq!(rust.session.history.count(), history);
}

#[test]
fn smart_filter_worker_cancel_and_commit_preserve_chain_and_history() {
    for gallery in [false, true] {
        let mut rust = striped();
        assert!(pictura_render::convert_to_smart_object(
            rust.session.doc.as_mut().unwrap(),
            "0"
        ));
        let selection = Some(Selection::rect(96, 80, 10, 10, 30, 30));
        rust.session.set_selection(selection.clone());
        rust.session.history.capture_live(
            rust.session.doc.as_mut().unwrap(),
            &selection,
            &rust.layer_target,
            "Convert",
        );
        let baseline = rust.session.doc.as_ref().unwrap().layers[0].clone();
        let history = rust.session.history.count();
        let steps = vec![smart_apply::single_step("gaussian-blur", &[3.0]).unwrap()];
        let token = JobProgress::new();
        let pause = super::test_support::pause_once(&token, "smart-record");
        rust.filter_jobs.next_token_for_test = Some(token.clone());
        assert!(super::smart::commit_start(
            &mut rust,
            steps.clone(),
            gallery,
            "Smart Filter".into(),
            None
        ));
        let reached = pause.wait();
        token.cancel();
        pause.release();
        assert!(commit_finish(&mut rust).is_err());
        assert!(pause.wait_finished());
        assert!(reached && !pause.did_work());
        assert_eq!(
            rust.session.doc.as_ref().unwrap().layers[0]
                .smart_object()
                .unwrap()
                .smart_filters,
            baseline.smart_object().unwrap().smart_filters
        );
        assert_eq!(rust.session.history.count(), history);
        assert_eq!(rust.session.selection, selection);
        assert!(super::smart::commit_start(
            &mut rust,
            steps,
            gallery,
            "Smart Filter".into(),
            None
        ));
        assert!(commit_finish(&mut rust).unwrap().is_some());
        let filters = &rust.session.doc.as_ref().unwrap().layers[0]
            .smart_object()
            .unwrap()
            .smart_filters;
        assert_eq!(filters.len(), 1);
        assert_eq!(rust.session.history.count(), history + 1);
        assert!(rust.session.selection.is_none());
        assert_eq!(rust.session.deselected_selection, selection);
        if gallery {
            assert_eq!(filters[0].name, pictura_codec::FILTER_GALLERY_NAME);
        }
    }
}

#[test]
fn smart_preview_worker_cancels_and_matches_full_composite() {
    let mut rust = striped();
    assert!(pictura_render::convert_to_smart_object(
        rust.session.doc.as_mut().unwrap(),
        "0"
    ));
    let baseline = rust.session.doc.as_ref().unwrap().layers[0].clone();
    let history = rust.session.history.count();
    let steps = vec![smart_apply::single_step("gaussian-blur", &[3.0]).unwrap()];
    let token = JobProgress::new();
    let pause = super::test_support::pause_once(&token, "preview-filtered");
    rust.filter_jobs.next_token_for_test = Some(token);
    assert!(exact_preview_start_target(
        &mut rust,
        vec![blur()],
        whole(),
        1.0,
        Some(steps.clone()),
        false
    ));
    let reached = pause.wait();
    rust.filter_jobs.cancel_preview();
    pause.release();
    assert!(pause.wait_finished());
    assert!(reached && !pause.did_work());
    assert_eq!(
        rust.session.doc.as_ref().unwrap().layers[0]
            .smart_object()
            .unwrap()
            .smart_filters,
        baseline.smart_object().unwrap().smart_filters
    );
    assert_eq!(rust.session.history.count(), history);

    let plan = smart_apply::prepare_preview(&mut rust, &steps, false).unwrap();
    let (mut expected_doc, _) = pre_preview_sources(&rust).unwrap();
    plan.apply(&mut expected_doc).unwrap();
    let expected = composite::display(
        &expected_doc,
        &composite::composite(&expected_doc, whole()).unwrap(),
    )
    .unwrap();
    assert!(exact_preview_start_target(
        &mut rust,
        vec![blur()],
        whole(),
        1.0,
        Some(steps),
        false
    ));
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    while exact_preview_busy(&mut rust) && std::time::Instant::now() < deadline {
        std::thread::yield_now();
    }
    let picture = exact_preview_poll(&mut rust).expect("smart preview picture");
    assert_eq!(picture, expected);
    assert_eq!(
        rust.session.doc.as_ref().unwrap().layers[0]
            .smart_object()
            .unwrap()
            .smart_filters,
        baseline.smart_object().unwrap().smart_filters
    );
    assert_eq!(rust.session.history.count(), history);
}

#[test]
fn cancelled_smart_handoff_stops_preview_before_commit_exits() {
    let mut rust = striped();
    assert!(pictura_render::convert_to_smart_object(
        rust.session.doc.as_mut().unwrap(),
        "0"
    ));
    let history = rust.session.history.count();
    let steps = vec![smart_apply::single_step("gaussian-blur", &[3.0]).unwrap()];
    let token = JobProgress::new();
    let preview = super::test_support::pause_once(&token, "preview-filtered");
    let before_join = super::test_support::pause_once(&token, "smart-before-preview-join");
    let joined = super::test_support::pause_once(&token, "smart-preview-joined");
    rust.filter_jobs.next_token_for_test = Some(token.clone());
    assert!(exact_preview_start_target(
        &mut rust,
        vec![blur()],
        whole(),
        1.0,
        Some(steps.clone()),
        false
    ));
    assert!(preview.wait());
    assert!(super::smart::commit_start(
        &mut rust,
        steps,
        false,
        "Smart Filter".into(),
        None
    ));
    assert!(before_join.wait());
    token.cancel();
    before_join.release();
    preview.release();
    let reached = joined.wait();
    joined.release();
    assert!(reached);
    assert!(joined.wait_finished());
    assert!(commit_finish(&mut rust).is_err());
    let layer = &rust.session.doc.as_ref().unwrap().layers[0];
    assert!(layer.smart_object().unwrap().smart_filters.is_empty());
    assert_eq!(rust.session.history.count(), history);
}

#[test]
fn smart_filter_commit_skips_non_authoritative_composite() {
    let mut rust = striped();
    let doc = rust.session.doc.as_mut().unwrap();
    assert!(pictura_render::convert_to_smart_object(doc, "0"));
    assert!(!doc.composite_is_authoritative());
    let before = current_buffer(doc, false);
    let history = rust.session.history.count();
    let token = JobProgress::new();
    let full_allocation = super::test_support::pause_once(&token, "composite-allocate-start");
    let composited = super::test_support::pause_once(&token, "smart-composited");
    full_allocation.release();
    rust.filter_jobs.next_token_for_test = Some(token);
    assert!(super::smart::commit_start(
        &mut rust,
        vec![smart_apply::single_step("gaussian-blur", &[3.0]).unwrap()],
        false,
        "Smart Filter".into(),
        None
    ));
    assert!(composited.wait());
    composited.release();
    assert!(commit_finish(&mut rust).unwrap().is_some());
    assert!(!full_allocation.did_work());
    let doc = rust.session.doc.as_ref().unwrap();
    assert_ne!(current_buffer(doc, false), before);
    assert_eq!(rust.session.history.count(), history + 1);
}

#[test]
fn matching_smart_preview_transfers_worker_and_reuses_record_identity() {
    for pending in [false, true] {
        let mut rust = striped();
        assert!(pictura_render::convert_to_smart_object(
            rust.session.doc.as_mut().unwrap(),
            "0"
        ));
        let steps = vec![smart_apply::single_step("gaussian-blur", &[3.0]).unwrap()];
        let token = JobProgress::new();
        let preview_pause =
            pending.then(|| super::test_support::pause_once(&token, "preview-filtered"));
        let reuse_pause =
            pending.then(|| super::test_support::pause_once(&token, "smart-reused-preview"));
        rust.filter_jobs.next_token_for_test = Some(token.clone());
        assert!(exact_preview_start_target(
            &mut rust,
            vec![blur()],
            whole(),
            1.0,
            Some(steps.clone()),
            false
        ));
        let expected_ident = if let Some(pause) = &preview_pause {
            assert!(pause.wait());
            None
        } else {
            let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
            while exact_preview_busy(&mut rust) && std::time::Instant::now() < deadline {
                std::thread::yield_now();
            }
            let (_, exact) = rust
                .filter_jobs
                .preview
                .as_ref()
                .unwrap()
                .done
                .as_ref()
                .expect("preview");
            Some(
                exact
                    .layer
                    .smart_object()
                    .unwrap()
                    .smart_filters
                    .last()
                    .unwrap()
                    .options
                    .ident(),
            )
        };
        assert!(super::smart::commit_start(
            &mut rust,
            steps,
            false,
            "Smart Filter".into(),
            None
        ));
        if pending {
            assert!(Arc::ptr_eq(
                &rust.filter_jobs.commit.as_ref().unwrap().token,
                &token
            ));
            preview_pause.as_ref().unwrap().release();
            assert!(reuse_pause.as_ref().unwrap().wait());
            reuse_pause.as_ref().unwrap().release();
        }
        assert!(commit_finish(&mut rust).unwrap().is_some());
        if let Some(expected_ident) = expected_ident {
            let record = rust.session.doc.as_ref().unwrap().layers[0]
                .smart_object()
                .unwrap()
                .smart_filters
                .last()
                .unwrap();
            assert_eq!(record.options.ident(), expected_ident);
        }
    }
}

#[test]
fn smart_preview_reedit_preserves_later_filters_on_commit() {
    let mut rust = striped();
    assert!(pictura_render::convert_to_smart_object(
        rust.session.doc.as_mut().unwrap(),
        "0"
    ));
    for radius in [1.0, 2.0, 4.0] {
        let steps = [smart_apply::single_step("gaussian-blur", &[radius]).unwrap()];
        assert!(smart_apply::smart_commit(&mut rust, &steps, false));
    }
    let before = rust.session.doc.as_ref().unwrap().layers[0]
        .smart_object()
        .unwrap()
        .smart_filters
        .clone();
    assert!(smart_apply::edit_begin(&mut rust, "0", 1));
    let steps = vec![smart_apply::single_step("gaussian-blur", &[5.0]).unwrap()];
    assert!(exact_preview_start_target(
        &mut rust,
        vec![Filter::GaussianBlur { radius: 5.0 }],
        whole(),
        1.0,
        Some(steps.clone()),
        false
    ));
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    while exact_preview_busy(&mut rust) && std::time::Instant::now() < deadline {
        std::thread::yield_now();
    }
    let (_, exact) = rust
        .filter_jobs
        .preview
        .as_ref()
        .unwrap()
        .done
        .as_ref()
        .expect("preview");
    assert_eq!(exact.layer.smart_object().unwrap().smart_filters.len(), 2);
    let prefix_ident = exact.layer.smart_object().unwrap().smart_filters[0]
        .options
        .ident();
    assert!(super::smart::commit_start(
        &mut rust,
        steps,
        false,
        "Smart Filter".into(),
        None
    ));
    assert!(commit_finish(&mut rust).unwrap().is_some());
    let after = &rust.session.doc.as_ref().unwrap().layers[0]
        .smart_object()
        .unwrap()
        .smart_filters;
    assert_eq!(after.len(), 3);
    assert_eq!(after[0], before[0]);
    assert_eq!(after[0].options.ident(), prefix_ident);
    assert_eq!(after[2], before[2]);
    assert_ne!(after[1].options, before[1].options);
}

#[test]
fn smart_preview_matches_independent_soft_and_existing_masks_and_middle_edit() {
    for case in 0..3 {
        let mut rust = striped();
        assert!(pictura_render::convert_to_smart_object(
            rust.session.doc.as_mut().unwrap(),
            "0"
        ));
        let soft: Vec<u8> = (0..96 * 80).map(|i| ((i % 96) * 255 / 95) as u8).collect();
        rust.session.selection = Some(Selection {
            width: 96,
            height: 80,
            data: soft.clone().into(),
        });
        if case > 0 {
            let layer = &mut rust.session.doc.as_mut().unwrap().layers[0];
            pictura_codec::edit_layer(layer, |parts| {
                let so = parts.smart_object.as_mut().unwrap();
                so.filter_mask = Some(pictura_core::FilterMask {
                    rect: whole(),
                    data: vec![93u8; 96 * 80].into(),
                });
                so.filter_mask_enabled = true;
            });
        }
        if case == 2 {
            for radius in [1.0, 2.0, 4.0] {
                let steps = [smart_apply::single_step("gaussian-blur", &[radius]).unwrap()];
                assert!(smart_apply::smart_commit(&mut rust, &steps, false));
            }
            assert!(smart_apply::edit_begin(&mut rust, "0", 1));
        }
        let baseline = rust.session.doc.as_ref().unwrap().layers[0].clone();
        let steps = vec![smart_apply::single_step("gaussian-blur", &[5.0]).unwrap()];
        let record = pictura_render::smart_filter_record(&steps, false).unwrap();
        let mut expected_doc = rust.session.doc.as_ref().unwrap().clone();
        pictura_codec::edit_layer(&mut expected_doc.layers[0], |parts| {
            let so = parts.smart_object.as_mut().unwrap();
            if case == 2 {
                so.smart_filters.truncate(1);
            }
            so.smart_filters.push(record);
            if case == 0 {
                so.filter_mask = Some(pictura_core::FilterMask {
                    rect: whole(),
                    data: soft.into(),
                });
                so.filter_mask_enabled = true;
            }
        });
        let reference = pictura_render::composite(pictura_render::CompositeRequest::whole(
            &expected_doc,
            false,
        ))
        .0;
        let reference = pictura_codec::buffer_to_srgb(&expected_doc, &reference).into_owned();
        assert!(exact_preview_start_target(
            &mut rust,
            vec![Filter::GaussianBlur { radius: 5.0 }],
            whole(),
            1.0,
            Some(steps),
            false
        ));
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
        while exact_preview_busy(&mut rust) && std::time::Instant::now() < deadline {
            std::thread::yield_now();
        }
        assert_eq!(
            exact_preview_poll(&mut rust).expect("smart preview"),
            reference
        );
        rust.filter_jobs.cancel_preview();
        let actual = rust.session.doc.as_ref().unwrap().layers[0]
            .smart_object()
            .unwrap();
        let original = baseline.smart_object().unwrap();
        assert_eq!(actual.smart_filters, original.smart_filters);
        assert_eq!(actual.filter_mask, original.filter_mask);
        assert_eq!(actual.filter_mask_enabled, original.filter_mask_enabled);
    }
}

#[test]
fn smart_preview_cancels_during_composite_without_publication() {
    let mut rust = striped();
    assert!(pictura_render::convert_to_smart_object(
        rust.session.doc.as_mut().unwrap(),
        "0"
    ));
    let baseline = rust.session.doc.as_ref().unwrap().layers[0].clone();
    let history = rust.session.history.count();
    let steps = vec![smart_apply::single_step("gaussian-blur", &[3.0]).unwrap()];
    let token = JobProgress::new();
    let pause = super::test_support::pause_once(&token, "composite-band");
    rust.filter_jobs.next_token_for_test = Some(token);
    assert!(exact_preview_start_target(
        &mut rust,
        vec![blur()],
        whole(),
        1.0,
        Some(steps),
        false
    ));
    let reached = pause.wait();
    rust.filter_jobs.cancel_preview();
    pause.release();
    assert!(pause.wait_finished());
    assert!(reached && !pause.did_work());
    assert!(exact_preview_poll(&mut rust).is_none());
    assert_eq!(
        rust.session.doc.as_ref().unwrap().layers[0]
            .smart_object()
            .unwrap()
            .smart_filters,
        baseline.smart_object().unwrap().smart_filters
    );
    assert_eq!(rust.session.history.count(), history);
}

#[test]
fn quick_mask_preview_worker_matches_sync_and_restores_baseline() {
    for selected in [false, true] {
        let mut rust = striped();
        let mut expected = striped();
        for state in [&mut rust, &mut expected] {
            state.session.quick_mask.active = true;
            state.session.quick_mask.selected = selected;
            state.session.quick_mask.coverage = Some(Selection::rect(96, 80, 20, 20, 30, 30));
        }
        let baseline = rust.session.quick_mask.coverage.clone();
        let history = rust.session.history.count();
        assert!(expected
            .apply_quick_mask_op(&ActiveOp::Filters(vec![blur()]), false)
            .is_some());
        assert!(exact_preview_start_target(
            &mut rust,
            vec![blur()],
            whole(),
            1.0,
            None,
            true
        ));
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
        while exact_preview_busy(&mut rust) && std::time::Instant::now() < deadline {
            std::thread::yield_now();
        }
        assert!(exact_preview_poll(&mut rust).is_some());
        assert_eq!(
            rust.session.quick_mask.coverage,
            expected.session.quick_mask.coverage
        );
        assert_eq!(rust.session.history.count(), history);
        assert!(cancel_filter_preview(&mut rust).is_some());
        assert_eq!(rust.session.quick_mask.coverage, baseline);
        assert_eq!(rust.session.history.count(), history);
    }
}

#[test]
fn quick_mask_preview_worker_cancels_without_installing_coverage() {
    let mut rust = striped();
    rust.session.quick_mask.active = true;
    rust.session.quick_mask.coverage = Some(Selection::rect(96, 80, 20, 20, 30, 30));
    let baseline = rust.session.quick_mask.coverage.clone();
    let token = JobProgress::new();
    let pause = super::test_support::pause_once(&token, "preview-filtered");
    rust.filter_jobs.next_token_for_test = Some(token);
    assert!(exact_preview_start_target(
        &mut rust,
        vec![blur()],
        whole(),
        1.0,
        None,
        true
    ));
    let reached = pause.wait();
    rust.filter_jobs.cancel_preview();
    pause.release();
    assert!(pause.wait_finished());
    assert!(reached && !pause.did_work());
    assert!(exact_preview_poll(&mut rust).is_none());
    assert_eq!(rust.session.quick_mask.coverage, baseline);
}

#[test]
fn quick_mask_preview_uses_existing_pyramid_overlay_at_multiple_levels() {
    fn fixture(selected: bool, gray: bool) -> PictureViewRust {
        let side = 520u32;
        let mut doc = Document::new(side, side, ColorMode::Rgb, BitDepth::Eight);
        let mut layer = pixel_layer("transparent", side, side, (60, 120, 200));
        let alpha = layer
            .channels_mut()
            .iter_mut()
            .find(|channel| channel.id == -1)
            .unwrap();
        alpha.data = (0..side as usize * side as usize)
            .map(|i| match (i % side as usize) / 174 {
                0 => 0u8,
                1 => 128u8,
                _ => 255u8,
            })
            .collect::<Vec<_>>()
            .into();
        doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
        let mut rust = PictureViewRust {
            session: crate::cxxqt_object::document_session::DocumentSession::with_document(doc),
            layer_target: LayerTarget::only("0"),
            gpu_compute: false,
            ..Default::default()
        };
        rust.session.quick_mask.active = true;
        rust.session.quick_mask.selected = selected;
        rust.session.quick_mask.gray = gray;
        rust.session.quick_mask.color = 0xff20a0f0;
        rust.session.quick_mask.opacity = 65;
        rust.session.quick_mask.coverage = Some(Selection {
            width: side,
            height: side,
            data: (0..side as usize * side as usize)
                .map(|i| ((i % side as usize) * 255 / 519) as u8)
                .collect::<Vec<_>>()
                .into(),
        });
        rust.reset_pyramid();
        rust
    }
    let region = PsdRect {
        top: 0,
        left: 0,
        bottom: 520,
        right: 520,
    };
    for selected in [false, true] {
        for gray in [false, true] {
            let mut rust = fixture(selected, gray);
            let mut expected = fixture(selected, gray);
            assert!(expected
                .apply_quick_mask_op(&ActiveOp::Filters(vec![blur()]), false)
                .is_some());
            assert!(exact_preview_start_target(
                &mut rust,
                vec![blur()],
                region,
                0.5,
                None,
                true
            ));
            let deadline = std::time::Instant::now() + std::time::Duration::from_secs(8);
            while exact_preview_busy(&mut rust) && std::time::Instant::now() < deadline {
                std::thread::yield_now();
            }
            assert!(exact_preview_poll(&mut rust).is_some());
            for level in [0, 1] {
                let size = 100 >> level;
                let crop = PsdRect {
                    top: 10,
                    left: 10,
                    bottom: 10 + size,
                    right: 10 + size,
                };
                let (actual, missing) = rust.quick_mask_crop(level, crop);
                let (reference, expected_missing) = expected.quick_mask_crop(level, crop);
                assert!(missing.is_empty() && expected_missing.is_empty());
                assert!(actual.width() > 0);
                assert_eq!(actual.width(), reference.width());
                assert_eq!(actual.height(), reference.height());
                for y in 0..actual.height() {
                    for x in 0..actual.width() {
                        assert_eq!(actual.pixel_color(x, y), reference.pixel_color(x, y));
                    }
                }
            }
        }
    }
}

#[test]
fn running_quick_mask_preview_transfers_to_commit() {
    for cancel in [false, true] {
        let mut rust = striped();
        rust.session.quick_mask.active = true;
        rust.session.quick_mask.coverage = Some(Selection::rect(96, 80, 20, 20, 30, 30));
        let baseline = rust.session.quick_mask.coverage.clone();
        let selection = rust.session.selection.clone();
        let history = rust.session.history.count();
        let token = JobProgress::new();
        let preview = super::test_support::pause_once(&token, "preview-filtered");
        let reused = super::test_support::pause_once(&token, "quick-mask-reused-preview");
        rust.filter_jobs.next_token_for_test = Some(token.clone());
        assert!(exact_preview_start_target(
            &mut rust,
            vec![blur()],
            whole(),
            1.0,
            None,
            true
        ));
        assert!(preview.wait());
        assert!(super::quick_mask::commit_start(
            &mut rust,
            vec![blur()],
            "Quick Mask Blur".into(),
            None
        ));
        assert!(Arc::ptr_eq(
            &rust.filter_jobs.commit.as_ref().unwrap().token,
            &token
        ));
        assert!(!token.cancelled());
        if cancel {
            token.cancel();
        }
        preview.release();
        if !cancel {
            assert!(reused.wait());
            reused.release();
        }
        assert!(preview.wait_finished());
        let result = commit_finish(&mut rust);
        assert_eq!(rust.session.selection, selection);
        if cancel {
            assert!(result.is_err());
            assert!(!preview.did_work());
            assert_eq!(rust.session.quick_mask.coverage, baseline);
            assert_eq!(rust.session.history.count(), history);
        } else {
            assert!(result.unwrap().is_some());
            assert_ne!(rust.session.quick_mask.coverage, baseline);
            assert_eq!(rust.session.history.count(), history + 1);
        }
    }
}

#[test]
fn quick_mask_commit_refuses_stale_preview_handoff() {
    for change in 0..3 {
        let mut rust = striped();
        rust.session.quick_mask.active = true;
        rust.session.quick_mask.coverage = Some(Selection::rect(96, 80, 20, 20, 30, 30));
        let token = JobProgress::new();
        let preview = super::test_support::pause_once(&token, "preview-filtered");
        rust.filter_jobs.next_token_for_test = Some(token.clone());
        assert!(exact_preview_start_target(
            &mut rust,
            vec![blur()],
            whole(),
            1.0,
            None,
            true
        ));
        assert!(preview.wait());
        match change {
            0 => rust.session.quick_mask.opacity = 75,
            1 => rust
                .session
                .set_selection(Some(Selection::rect(96, 80, 4, 4, 80, 60))),
            _ => rust.session.history.capture_live(
                rust.session.doc.as_mut().unwrap(),
                &rust.session.selection,
                &rust.layer_target,
                "Intervening history",
            ),
        }
        let history = rust.session.history.count();
        let selection = rust.session.selection.clone();
        assert!(super::quick_mask::commit_start(
            &mut rust,
            vec![blur()],
            "Quick Mask Blur".into(),
            None
        ));
        assert!(!Arc::ptr_eq(
            &rust.filter_jobs.commit.as_ref().unwrap().token,
            &token
        ));
        assert!(token.cancelled());
        preview.release();
        assert!(commit_finish(&mut rust).unwrap().is_some());
        assert!(preview.wait_finished());
        assert_eq!(rust.session.history.count(), history + 1);
        assert_eq!(rust.session.selection, selection);
    }
}

#[test]
fn quick_mask_preview_stays_visible_through_commit_and_cancel_restores() {
    for cancel in [false, true] {
        let mut rust = striped();
        rust.session.quick_mask.active = true;
        rust.session.quick_mask.coverage = Some(Selection::rect(96, 80, 20, 20, 30, 30));
        let baseline = rust.session.quick_mask.coverage.clone();
        assert!(exact_preview_start_target(
            &mut rust,
            vec![blur()],
            whole(),
            1.0,
            None,
            true
        ));
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
        while exact_preview_busy(&mut rust) && std::time::Instant::now() < deadline {
            std::thread::yield_now();
        }
        assert!(exact_preview_poll(&mut rust).is_some());
        let preview = rust.session.quick_mask.coverage.clone();
        assert_ne!(preview, baseline);
        let token = JobProgress::new();
        let pause = super::test_support::pause_once(&token, "quick-mask-reused-preview");
        rust.filter_jobs.next_token_for_test = Some(token.clone());
        assert!(super::quick_mask::commit_start(
            &mut rust,
            vec![blur()],
            "Quick Mask Blur".into(),
            None
        ));
        assert!(pause.wait());
        assert_eq!(
            rust.session.quick_mask.coverage, preview,
            "commit keeps its preview visible"
        );
        let history = rust.session.history.count();
        if cancel {
            token.cancel();
        }
        pause.release();
        let result = commit_finish(&mut rust);
        assert!(pause.wait_finished());
        if cancel {
            assert!(result.is_err());
            assert_eq!(rust.session.quick_mask.coverage, baseline);
            assert_eq!(rust.session.history.count(), history);
        } else {
            assert!(result.unwrap().is_some());
            assert_eq!(rust.session.quick_mask.coverage, preview);
            assert_eq!(rust.session.history.count(), history + 1);
        }
        assert!(rust.session.live.kind().is_none());
    }
}

#[test]
fn retirement_start_failure_refuses_work_before_close() {
    let mut rust = striped();
    let reaper = retirement::current();
    reaper.fail_next_start_for_test();
    assert!(!commit_start(
        &mut rust,
        vec![blur()],
        "Filter".into(),
        None
    ));
    assert_eq!(rust.filter_jobs.commit_status, ErrorCode::Host.status());
    assert!(rust.filter_jobs.commit.is_none());
    drop(rust);
    assert!(
        !reaper.pending(),
        "a refused job has nothing to reclaim after close"
    );
}

#[test]
fn reopened_commit_can_cancel_while_older_preview_is_still_retiring() {
    let mut old = striped();
    let old_token = JobProgress::new();
    let old_pause = super::test_support::pause_once(&old_token, "preview-filtered");
    old.filter_jobs.next_token_for_test = Some(old_token);
    assert!(exact_preview_start(&mut old, vec![blur()], whole(), 1.0));
    assert!(old_pause.wait());
    drop(old);
    assert!(retirement::current().pending());

    let mut reopened = striped();
    let baseline = red(&reopened);
    let history = reopened.session.history.count();
    let new_token = JobProgress::new();
    reopened.filter_jobs.next_token_for_test = Some(new_token.clone());
    assert!(commit_start(
        &mut reopened,
        vec![blur()],
        "Filter".into(),
        None
    ));
    new_token.cancel();
    let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
    while reopened.filter_jobs.commit_running() && std::time::Instant::now() < deadline {
        std::thread::yield_now();
    }
    assert!(!reopened.filter_jobs.commit_running());
    assert!(retirement::current().pending());
    assert!(commit_finish(&mut reopened).is_err());
    assert_eq!(red(&reopened), baseline);
    assert_eq!(reopened.session.history.count(), history);
    old_pause.release();
    assert!(old_pause.wait_finished());
}

#[test]
fn reopened_filter_waits_for_closed_document_workers_to_retire() {
    for committing in [false, true] {
        let mut old = striped();
        let token = JobProgress::new();
        let stage = if committing {
            "filter-applied"
        } else {
            "preview-filtered"
        };
        let pause = super::test_support::pause_once(&token, stage);
        old.filter_jobs.next_token_for_test = Some(token.clone());
        if committing {
            assert!(commit_start(&mut old, vec![blur()], "Filter".into(), None));
        } else {
            assert!(exact_preview_start(&mut old, vec![blur()], whole(), 1.0));
        }
        assert!(pause.wait());
        drop(old);
        assert!(token.cancelled());
        assert!(retirement::current().pending());

        let mut reopened = striped();
        assert!(exact_preview_start(
            &mut reopened,
            vec![blur()],
            whole(),
            1.0
        ));
        assert!(reopened
            .filter_jobs
            .preview
            .as_ref()
            .unwrap()
            .running
            .is_none());
        pause.release();
        assert!(pause.wait_finished());
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
        while exact_preview_busy(&mut reopened) && std::time::Instant::now() < deadline {
            std::thread::yield_now();
        }
        assert!(exact_preview_poll(&mut reopened).is_some());
        assert!(!retirement::current().pending());
    }
}

#[test]
fn failed_commit_spawn_cancels_transferred_pixel_and_smart_previews() {
    for smart in [false, true] {
        let mut rust = striped();
        if smart {
            assert!(pictura_render::convert_to_smart_object(
                rust.session.doc.as_mut().unwrap(),
                "0"
            ));
        }
        let steps = vec![smart_apply::single_step("gaussian-blur", &[3.0]).unwrap()];
        let token = JobProgress::new();
        let pause = super::test_support::pause_once(&token, "preview-filtered");
        rust.filter_jobs.next_token_for_test = Some(token.clone());
        if smart {
            assert!(exact_preview_start_target(
                &mut rust,
                vec![blur()],
                whole(),
                1.0,
                Some(steps.clone()),
                false
            ));
        } else {
            assert!(exact_preview_start(&mut rust, vec![blur()], whole(), 1.0));
        }
        // The previous case's preview may still be retiring. As in the dialog,
        // poll to start the queued worker before waiting on its pause point.
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
        while rust.filter_jobs.preview.as_ref().unwrap().running.is_none() {
            assert!(
                std::time::Instant::now() < deadline,
                "preview did not start"
            );
            assert!(exact_preview_busy(&mut rust));
            std::thread::yield_now();
        }
        let reached = pause.wait();
        rust.filter_jobs.panic_for_test = 3;
        let started = if smart {
            super::smart::commit_start(&mut rust, steps.clone(), false, "Filter".into(), None)
        } else {
            commit_start(&mut rust, vec![blur()], "Filter".into(), None)
        };
        assert!(reached && !started && token.cancelled());
        assert!(rust.filter_jobs.commit.is_none());
        let retired = rust
            .filter_jobs
            .retiring_preview
            .as_ref()
            .expect("owned by the retire queue");
        assert!(!retired.is_finished(), "the original worker is still held");
        assert!(exact_preview_start_target(
            &mut rust,
            vec![blur()],
            whole(),
            1.0,
            smart.then_some(steps),
            false,
        ));
        assert!(rust.filter_jobs.preview.as_ref().unwrap().running.is_none());
        assert!(rust.filter_jobs.retiring_preview.is_some());

        pause.release();
        assert!(pause.wait_finished());
        let deadline = std::time::Instant::now() + std::time::Duration::from_secs(5);
        while exact_preview_busy(&mut rust) && std::time::Instant::now() < deadline {
            std::thread::yield_now();
        }
        assert!(exact_preview_poll(&mut rust).is_some());
        assert!(rust.filter_jobs.retiring_preview.is_none());
    }
}
