use super::*;
use crate::history::History;
use crate::layer_target::LayerTarget;
use pictura_core::{job, BitDepth, ColorMode};

#[test]
fn history_flat_comparison_checks_cancellation() {
    let data: Vec<u8> = (0..12000).map(|i| (i % 251) as u8).collect();
    let left: Plane<u8> = data.clone().into();
    let right: Plane<u8> = data.into();
    assert_eq!(equal_samples(&left, &right, || false), Some(true));
    let mut checks = 0;
    assert_eq!(
        equal_samples(&left, &right, || {
            checks += 1;
            checks >= 2
        }),
        None
    );
    assert!(checks >= 2);
}
#[test]
fn staged_history_pinned_redo_and_metadata_clone_stop_after_work() {
    let width = (pictura_core::TILE * 300) as u32;
    let mut history = History::default();
    history.set_byte_cap(usize::MAX);
    for seed in 0..5u8 {
        let mut doc = Document::new(width, 1, ColorMode::Rgb, BitDepth::Eight);
        let data: Vec<u8> = (0..width as usize * 3)
            .map(|i| ((i + seed as usize * 17) % 251) as u8)
            .collect();
        doc.composite
            .replace_data(data.into())
            .expect("valid composite");
        history.capture_live(&mut doc, &None, &LayerTarget::default(), "baseline");
    }
    let count = history.count();
    for stage in ["history-census", "history-truncate", "history-clone"] {
        let mut staged = history.clone();
        if stage != "history-clone" {
            staged.jump(0).expect("state");
        }
        if stage == "history-census" {
            assert!(staged.set_brush_source(crate::history::BrushSource::State(4)));
        }
        if stage == "history-truncate" {
            staged.set_state_limit_for_test(1);
        }
        let token = job::JobProgress::new();
        let pause = cancel_test_support::pause_once(&token, stage);
        let guard = cancel_test_support::worker(&token);
        let worker_token = token.clone();
        let worker = std::thread::spawn(move || {
            let _guard = guard;
            job::run(&worker_token, || {
                if stage == "history-truncate" {
                    staged.enforce_depth();
                } else {
                    let mut doc = staged.current_snapshot().expect("current").doc.clone();
                    staged.capture_live(&mut doc, &None, &LayerTarget::default(), "filter");
                }
            })
        });
        let reached = pause.wait();
        token.cancel();
        pause.release();
        let result = worker.join().expect("history worker panicked");
        assert!(reached && !pause.did_work(), "stage {stage}");
        assert!(result.is_err());
        assert_eq!(history.count(), count);
    }
}

#[test]
fn staged_history_census_stops_during_accounting() {
    let token = job::JobProgress::new();
    let pause = cancel_test_support::pause_once(&token, "history-census");
    let guard = cancel_test_support::worker(&token);
    let worker_token = token.clone();
    let worker = std::thread::spawn(move || {
        let _guard = guard;
        let mut census = TileCensus::default();
        let allocations = (1..=700).map(|i| (i, 1usize)).collect();
        job::run(&worker_token, || {
            super::super::nonlinear::census_adjust(&mut census, Side::Kept, allocations, true)
        })
    });
    let reached = pause.wait();
    token.cancel();
    pause.release();
    let result = worker.join().expect("census worker panicked");
    assert!(reached && !pause.did_work());
    assert!(result.is_err());
}

#[test]
fn staged_history_retention_stops_after_work_begins() {
    let side = 64u32;
    let mut history = History::default();
    history.set_byte_cap(usize::MAX);
    for seed in 0..6u8 {
        let mut doc = Document::new(side, side, ColorMode::Rgb, BitDepth::Eight);
        let data: Vec<u8> = (0..side as usize * side as usize * 3)
            .map(|i| ((i + seed as usize * 17) % 251) as u8)
            .collect();
        doc.composite
            .replace_data(data.into())
            .expect("valid composite");
        history.capture_live(&mut doc, &None, &LayerTarget::default(), "baseline");
    }
    let count = history.count();
    for stage in [
        "history-truncate",
        "history-depth",
        "history-budget",
        "history-apply",
        "history-swap",
    ] {
        let mut staged = history.clone();
        if stage == "history-truncate" {
            staged.jump(0).expect("state");
        }
        if stage == "history-depth" {
            staged.set_state_limit_for_test(1);
        }
        if stage == "history-budget" {
            staged.set_byte_cap(0);
        }
        let token = job::JobProgress::new();
        let pause = cancel_test_support::pause_once(&token, stage);
        let guard = cancel_test_support::worker(&token);
        let worker_token = token.clone();
        let worker = std::thread::spawn(move || {
            let _guard = guard;
            job::run(&worker_token, || match stage {
                "history-truncate" => {
                    let mut doc = staged.current_snapshot().expect("current").doc.clone();
                    staged.capture_live(&mut doc, &None, &LayerTarget::default(), "filter");
                }
                "history-depth" => staged.enforce_depth(),
                "history-budget" => staged.enforce_byte_cap(),
                "history-apply" => {
                    let _ = staged.materialize(2);
                }
                _ => {
                    let current = staged.current.take().expect("current");
                    staged.fill_anchor(current);
                }
            })
        });
        let reached = pause.wait();
        token.cancel();
        pause.release();
        let result = worker.join().expect("history worker panicked");
        assert!(reached && !pause.did_work(), "stage {stage}");
        assert!(result.is_err());
        assert_eq!(history.count(), count);
    }
}

#[test]
fn staged_history_flat_diff_stops_mid_comparison() {
    let make_doc = || {
        let mut doc = Document::new(100, 1, ColorMode::Rgb, BitDepth::Eight);
        let layer = pictura_codec::layer_from_parts(pictura_core::LayerParts {
            rect: PsdRect {
                top: 0,
                left: 0,
                bottom: 121,
                right: 100,
            },
            channels: vec![pictura_core::Channel {
                id: 0,
                data: vec![7u8; 12001].into(),
            }],
            ..Default::default()
        });
        doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
        doc
    };
    let mut current = make_doc();
    let mut next = make_doc();
    let token = job::JobProgress::new();
    let pause = cancel_test_support::pause_once(&token, "history-flat-diff");
    let guard = cancel_test_support::worker(&token);
    let worker_token = token.clone();
    let worker = std::thread::spawn(move || {
        let _guard = guard;
        let mut census = TileCensus::default();
        job::run(&worker_token, || {
            diff_into(&mut current, &mut next, None, &mut census)
        })
    });
    let reached = pause.wait();
    token.cancel();
    pause.release();
    let result = worker.join().expect("history worker panicked");
    assert!(reached && !pause.did_work());
    assert!(result.is_err());
}

#[test]
fn staged_history_capture_stops_during_tiling_and_diff() {
    let side = (pictura_core::TILE * 2 + 5) as u32;
    let mut baseline_doc = Document::new(side, side, ColorMode::Rgb, BitDepth::Eight);
    let mut history = History::default();
    history.capture_live(
        &mut baseline_doc,
        &None,
        &LayerTarget::default(),
        "baseline",
    );
    let baseline_count = history.count();
    for stage in ["history-tile", "history-unshared", "history-diff"] {
        let mut candidate = baseline_doc.clone();
        let pixels = vec![91u8; (side as usize) * (side as usize) * 3];
        candidate
            .composite
            .replace_data(pixels.into())
            .expect("valid composite");
        let mut staged = history.clone();
        let token = job::JobProgress::new();
        let pause = cancel_test_support::pause_once(&token, stage);
        let worker_guard = cancel_test_support::worker(&token);
        let worker_token = token.clone();
        let worker = std::thread::spawn(move || {
            let _guard = worker_guard;
            job::run(&worker_token, || {
                staged.capture_live(&mut candidate, &None, &LayerTarget::default(), "filter")
            })
        });
        let reached = pause.wait();
        token.cancel();
        pause.release();
        let result = worker.join().expect("history worker panicked");
        assert!(reached && !pause.did_work());
        assert!(result.is_err());
        assert_eq!(history.count(), baseline_count);
    }
}
