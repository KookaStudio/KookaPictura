#[path = "../tests/common/instances.rs"]
mod instances;

use pictura_core::{job, PixelBuffer};

use crate::{apply, Filter, FilterError, NoiseDistribution, Quality, RadialMethod};

fn cancel_at(filter: Filter, stage: &'static str) {
    let label = filter.kind().name();
    let channels = if matches!(stage, "pixmap-premultiply" | "pixmap-alpha-write") {
        4
    } else {
        3
    };
    let mut buffer = PixelBuffer::new(256, 256, channels);
    for (i, sample) in buffer.data.iter_mut().enumerate() {
        *sample = (i % 251) as u8;
    }
    if stage == "cutout-palette" {
        for plane in buffer.data.chunks_mut(256 * 256) {
            for (i, sample) in plane.iter_mut().enumerate() {
                let (x, y) = (i % 256, i / 256);
                *sample = if (x / 16 + y / 16) % 2 == 0 { 0 } else { 255 };
            }
        }
    }
    if stage == "brush-flood" {
        buffer.data.fill(255);
    }
    let original = buffer.clone();
    let token = job::JobProgress::new();
    let checkpoint = crate::cancel::test_support::pause_once(&token, stage);
    let worker_token = token.clone();
    let worker = std::thread::spawn(move || {
        let result = job::scope(&worker_token, || apply(&filter, &mut buffer));
        (result, buffer)
    });
    let reached = checkpoint.wait();
    token.cancel();
    checkpoint.release();
    let (result, actual) = worker.join().expect("filter worker did not panic");
    assert!(reached, "{label}: filter never reached checkpoint {stage}");
    assert!(
        !checkpoint.did_work(),
        "cancelled worker continued after {stage}"
    );
    if matches!(
        stage,
        "oil-aggregate-allocate" | "oil-height-allocate" | "radial-allocate" | "box-strip-allocate"
    ) || stage.starts_with("grain-")
        || stage.starts_with("crosshatch-")
        || stage.starts_with("paint-")
        || stage.starts_with("frame-")
        || stage.starts_with("extrude-")
        || stage.starts_with("glow-")
        || stage.starts_with("brush-")
        || stage.starts_with("sketch-")
        || stage.starts_with("hdr-")
        || stage.starts_with("texture-")
        || stage.starts_with("tilt-")
        || stage.starts_with("denoise-")
        || stage.starts_with("mezzotint-")
        || stage.starts_with("cutout-")
        || [
            "filter-work",
            "filter-copy",
            "gaussian-allocate",
            "field-allocate",
            "shape-allocate",
            "shape-runs",
            "shape-prefix",
            "shape-row",
            "field-output",
            "field-bracket",
            "field-bokeh",
            "field-noise",
            "film-grain",
            "vp-patch",
            "vp-allocate",
            "vp-coverage",
            "vp-darken",
            "emboss-source",
            "find-edges-source",
            "find-edges-row",
            "sharpen-edges-source",
            "sharpen-edges-luma",
            "sharpen-edges-row",
            "pixmap-copy",
            "pixmap-premultiply",
            "diffuse-row",
            "diffuse-anisotropic-row",
            "trace-contour-row",
            "wind-row",
            "pixmap-allocate",
            "lightness-row",
            "neon-output",
            "tiles-ground",
            "tiles-place",
            "pixmap-median-row",
            "dust-writeback",
            "plane-blur-allocate-horizontal",
            "plane-blur-allocate-vertical",
            "path-field",
            "motion-allocate",
            "path-gather",
            "spin-gather",
            "motion-writeback",
            "gallery-merge",
            "pixmap-motion",
            "smudge-detail",
            "smudge-darkest",
            "smudge-output",
        ]
        .contains(&stage)
    {
        assert!(checkpoint.completed_units() >= 1, "no prior work completed");
    }
    assert!(
        matches!(result, Err(FilterError::Cancelled)),
        "{label}: {result:?}"
    );
    assert_eq!(
        actual, original,
        "{label}: incomplete filter output was published"
    );
}

#[test]
fn cancelled_filter_stops() {
    cancel_at(Filter::GaussianBlur { radius: 5.0 }, "filter-copy");
    cancel_at(Filter::GaussianBlur { radius: 5.0 }, "gaussian-horizontal");
}

#[test]
fn field_blur_pyramid_cancellation_preserves_input() {
    for stage in [
        "field-allocate",
        "box-horizontal",
        "box-vertical",
        "field-bracket",
        "field-output",
        "field-bokeh",
        "field-noise",
    ] {
        let mut filter = instances::all()
            .into_iter()
            .find(|filter| matches!(filter, Filter::FieldBlur { .. }))
            .expect("field blur fixture");
        if let Filter::FieldBlur { noise, .. } = &mut filter {
            noise.amount = 20.0;
        }
        cancel_at(filter, stage);
    }
}

#[test]
fn shape_blur_cancellation_preserves_input() {
    for stage in ["shape-runs", "shape-allocate", "shape-prefix", "shape-row"] {
        let filter = instances::all()
            .into_iter()
            .find(|filter| matches!(filter, Filter::ShapeBlur { .. }))
            .expect("shape blur fixture");
        cancel_at(filter, stage);
    }
}

#[test]
fn cancelled_adaptive_wide_angle_raster_preserves_input() {
    let filter = instances::all()
        .into_iter()
        .find(|filter| matches!(filter, Filter::AdaptiveWideAngle { .. }))
        .expect("Adaptive Wide Angle fixture");
    for stage in [
        "awa-fine",
        "awa-source",
        "awa-setup",
        "awa-raster",
        "awa-writeback",
    ] {
        cancel_at(active_fixture(filter.clone()), stage);
    }
    let params = crate::AwaParams {
        constraints: std::sync::Arc::new(vec![crate::AwaConstraint {
            points: vec![[0.1, 0.2], [0.9, 0.7]],
            polygon: false,
            orientation: crate::AwaOrientation::Horizontal,
        }]),
        ..Default::default()
    };
    for stage in ["awa-system-copy", "awa-multiply", "awa-solve"] {
        cancel_at(
            Filter::AdaptiveWideAngle {
                params: params.clone(),
            },
            stage,
        );
    }
}

#[test]
fn cancelled_adaptive_wide_angle_constraint_stages_preserve_input() {
    for stage in [
        "awa-trace-points",
        "awa-trace-edge",
        "awa-constraint-samples",
        "awa-polygon-boundary",
        "awa-polygon-inside",
    ] {
        let points = if stage == "awa-trace-points" {
            (0..512)
                .map(|i| {
                    let a = std::f64::consts::TAU * i as f64 / 512.0;
                    [0.5 + 0.4 * a.cos(), 0.5 + 0.4 * a.sin()]
                })
                .collect()
        } else {
            vec![[0.1, 0.1], [0.9, 0.1], [0.9, 0.9], [0.1, 0.9]]
        };
        let params = crate::AwaParams {
            constraints: std::sync::Arc::new(vec![crate::AwaConstraint {
                points,
                polygon: true,
                orientation: crate::AwaOrientation::Unfixed,
            }]),
            ..Default::default()
        };
        cancel_at(Filter::AdaptiveWideAngle { params }, stage);
    }
}

#[test]
fn source_mesh_matches_identity_solve() {
    for (width, height) in [(300, 200), (1024, 512), (127, 301)] {
        let warp = crate::AwaWarp::solve(&crate::AwaParams::default(), width, height);
        let identity = crate::AwaWarp::solve(
            &crate::AwaParams {
                correction: crate::AwaCorrection::FullSpherical,
                ..Default::default()
            },
            width,
            height,
        );
        let actual = warp.source_mesh_lines();
        let expected = identity.mesh_lines();
        assert_eq!(actual.len(), expected.len());
        for (row, reference) in actual.iter().zip(&expected) {
            assert_eq!(row.len(), reference.len());
            for (point, original) in row.iter().zip(reference) {
                assert!((point[0] - original[0]).abs() < 1e-8);
                assert!((point[1] - original[1]).abs() < 1e-8);
            }
        }
    }
}

#[test]
fn cancelled_adaptive_wide_angle_preview_returns_no_picture() {
    let warp = crate::AwaWarp::solve(&crate::AwaParams::default(), 256, 256);
    let n = 256 * 256;
    let source = crate::AwaSource::new(
        256,
        256,
        [vec![80; n].into(), vec![90; n].into(), vec![100; n].into()],
        None,
    );
    let token = job::JobProgress::new();
    let pause = crate::cancel::test_support::pause_once(&token, "awa-setup");
    let worker_token = token.clone();
    let worker = std::thread::spawn(move || {
        let mut bytes = vec![0u8; n * 4];
        job::scope(&worker_token, || {
            warp.render(&source, [0.0; 2], 1.0, (256, 256), &mut bytes)
        })
    });
    let reached = pause.wait();
    token.cancel();
    pause.release();
    let result = worker.join().expect("preview worker panicked");
    assert!(reached, "preview setup never started");
    assert!(result.is_none(), "cancelled preview returned a picture");
}

#[test]
fn cancelled_film_grain_preserves_input() {
    let filter = instances::all()
        .into_iter()
        .find(|filter| matches!(filter, Filter::FilmGrain { .. }))
        .expect("Film Grain fixture");
    cancel_at(filter, "film-grain");
}

#[test]
fn cancelled_vanishing_point_stages_preserve_input() {
    use std::sync::Arc;
    let patch = crate::VpPatch {
        x: 0,
        y: 0,
        width: 256,
        height: 256,
        rgba: Arc::new(vec![100; 256 * 256 * 4]),
    };
    let lines = vec![[(0.0, 0.0), (255.0, 255.0)], [(0.0, 255.0), (255.0, 0.0)]];
    for stage in ["vp-patch", "vp-allocate", "vp-coverage", "vp-darken"] {
        let edit = crate::VpEdit {
            patch: Some(patch.clone()),
            lines: lines.clone(),
        };
        cancel_at(
            Filter::VanishingPoint {
                edit: Arc::new(edit),
            },
            stage,
        );
    }
}

#[test]
fn cancelled_native_filter_scratch_allocation_preserves_input() {
    let filters = instances::all();
    let oil = filters
        .iter()
        .find(|f| matches!(f, Filter::OilPaint { .. }))
        .unwrap();
    let radial = filters
        .iter()
        .find(|f| matches!(f, Filter::RadialBlur { .. }))
        .unwrap();
    let box_blur = Filter::BoxBlur { radius: 8 };
    for (filter, stage) in [
        (oil, "oil-aggregate-allocate"),
        (oil, "oil-height-allocate"),
        (radial, "radial-allocate"),
        (&box_blur, "box-strip-allocate"),
    ] {
        cancel_at(filter.clone(), stage);
    }
}

#[test]
fn cancelled_liquify_resampling_preserves_input() {
    let filter = instances::all()
        .into_iter()
        .find(|filter| matches!(filter, Filter::Liquify { .. }))
        .expect("Liquify fixture");
    for stage in ["liquify-row", "liquify-writeback"] {
        cancel_at(active_fixture(filter.clone()), stage);
    }
    let identity = Filter::Liquify {
        mesh: std::sync::Arc::new(crate::LiquifyMesh::new(256, 256)),
    };
    cancel_at(identity, "liquify-mesh");
    for stage in [
        "liquify-scale-allocate",
        "liquify-scale",
        "liquify-scale-clip",
    ] {
        let mut mesh = crate::LiquifyMesh::new(128, 128);
        let brush = crate::LiquifyBrush::new(crate::LiquifyTool::ForwardWarp, 30.0);
        mesh.stroke_to(&brush, [50.0, 50.0, 1.0], [60.0, 50.0, 1.0])
            .unwrap();
        mesh.set_clip(Some(pictura_core::PsdRect {
            left: 10,
            top: 10,
            right: 100,
            bottom: 100,
        }));
        cancel_at(
            Filter::Liquify {
                mesh: std::sync::Arc::new(mesh),
            },
            stage,
        );
    }
}

#[test]
fn smart_sharpen_preparation_and_solve_cancellation_preserves_input() {
    for stage in [
        "smart-sharpen-allocate",
        "smart-sharpen-gaussian-prep",
        "smart-sharpen-gaussian-horizontal",
        "smart-sharpen-gaussian-vertical",
        "smart-sharpen-iteration",
        "smart-sharpen-core",
        "smart-sharpen-tonal",
    ] {
        let mut filter = instances::all()
            .into_iter()
            .find(|filter| matches!(filter, Filter::SmartSharpen { .. }))
            .expect("Smart Sharpen fixture");
        if stage == "smart-sharpen-tonal" {
            if let Filter::SmartSharpen { shadow, .. } = &mut filter {
                shadow.amount = 40;
                shadow.width = 40;
            }
        }
        cancel_at(filter, stage);
    }
}

#[test]
fn smart_sharpen_disc_preparation_cancellation_preserves_input() {
    for stage in ["smart-sharpen-disc-allocate", "smart-sharpen-disc-prefix"] {
        let mut filter = instances::all()
            .into_iter()
            .find(|filter| matches!(filter, Filter::SmartSharpen { .. }))
            .expect("Smart Sharpen fixture");
        if let Filter::SmartSharpen { remove, .. } = &mut filter {
            *remove = crate::SharpenRemove::LensBlur;
        }
        cancel_at(filter, stage);
    }
}

#[test]
fn smart_sharpen_halo_cancellation_preserves_input() {
    for remove in [
        crate::SharpenRemove::GaussianBlur,
        crate::SharpenRemove::LensBlur,
        crate::SharpenRemove::MotionBlur,
    ] {
        let mut filter = instances::all()
            .into_iter()
            .find(|filter| matches!(filter, Filter::SmartSharpen { .. }))
            .expect("Smart Sharpen fixture");
        if let Filter::SmartSharpen { remove: slot, .. } = &mut filter {
            *slot = remove;
        }
        cancel_at(filter, "smart-sharpen-halo");
    }
}

#[test]
fn cancellable_streaks_match_and_stop_in_each_stage() {
    let (width, height) = (64usize, 64usize);
    let noise: Vec<f32> = (0..width * height)
        .map(|i| crate::photorust::artistic::speck((i % width) as i32, (i / width) as i32, 3))
        .collect();
    let mut expected = Vec::with_capacity(width * height);
    for y in 0..height {
        for x in 0..width {
            let (mut total, mut count) = (0.0f32, 0.0f32);
            for step in -6..=6 {
                let sx = (x as f32 + step as f32).round() as i32;
                if sx >= 0 && sx < width as i32 {
                    total += noise[y * width + sx as usize];
                    count += 1.0;
                }
            }
            expected.push(total / count.max(1.0));
        }
    }
    let spread =
        (expected.iter().map(|value| value * value).sum::<f32>() / expected.len() as f32).sqrt();
    if spread > 0.0 {
        for value in &mut expected {
            *value /= spread;
        }
    }
    let token = job::JobProgress::new();
    let actual = job::scope(&token, || {
        crate::photorust::artistic::streaked_noise(width, height, 12.0, 3, (1.0, 0.0))
    })
    .unwrap();
    assert_eq!(actual, expected);
    for stage in [
        "streak-noise",
        "streak-allocate",
        "streak-row",
        "streak-sum",
    ] {
        let token = job::JobProgress::new();
        let pause = crate::cancel::test_support::pause_once(&token, stage);
        let worker_token = token.clone();
        let worker = std::thread::spawn(move || {
            job::scope(&worker_token, || {
                crate::photorust::artistic::streaked_noise(256, 256, 12.0, 3, (1.0, 0.0))
            })
        });
        let reached = pause.wait();
        token.cancel();
        pause.release();
        let result = worker.join().expect("streak worker panicked");
        assert!(reached, "streak work never reached {stage}");
        assert!(!pause.did_work(), "streak work continued at {stage}");
        assert!(pause.completed_units() > 0);
        assert!(result.is_none());
    }
}

#[test]
fn cancelled_glowing_edges_width_one_preserves_input() {
    for stage in ["glow-gradient", "glow-output"] {
        cancel_at(
            Filter::GlowingEdges {
                width: 1,
                brightness: 6,
                smoothness: 5,
            },
            stage,
        );
    }
}

#[test]
fn cancelled_pencil_detail_and_dilation_preserve_input() {
    for stage in ["detail-map", "dilate-horizontal", "dilate-vertical"] {
        let filter = crate::catalogue::default_filter(crate::FilterKind::ColoredPencil).unwrap();
        cancel_at(filter, stage);
    }
}

#[test]
fn cancelled_brush_stroke_drag_and_median_preserve_input() {
    for stage in ["stroke-drag", "stroke-median"] {
        let filter = crate::catalogue::default_filter(crate::FilterKind::Crosshatch).unwrap();
        cancel_at(filter, stage);
    }
}

#[test]
fn cancelled_sobel_and_widest_stop_in_preparation() {
    for stage in [
        "sobel-allocate",
        "sobel-row",
        "widest-copy",
        "widest-horizontal",
        "widest-vertical",
    ] {
        let token = job::JobProgress::new();
        let pause = crate::cancel::test_support::pause_once(&token, stage);
        let worker_token = token.clone();
        let worker = std::thread::spawn(move || {
            let mut field: Vec<f32> = (0..256 * 256).map(|i| (i % 251) as f32).collect();
            job::scope(&worker_token, || {
                if stage.starts_with("sobel") {
                    let _ = crate::photorust::brush_strokes::sobel(&field, 256, 256);
                } else {
                    crate::photorust::brush_strokes::widest_nearby(&mut field, 256, 256, 3);
                }
            });
        });
        let reached = pause.wait();
        token.cancel();
        pause.release();
        worker.join().expect("field worker panicked");
        assert!(reached, "helper never reached {stage}");
        assert!(!pause.did_work(), "helper continued at {stage}");
        assert!(
            pause.completed_units() > 0,
            "helper had not completed work at {stage}"
        );
    }
}

#[test]
fn cancelled_accented_edges_does_not_start_later_pass() {
    let filter = crate::catalogue::default_filter(crate::FilterKind::AccentedEdges).unwrap();
    let mut buffer = PixelBuffer::new(256, 256, 3);
    for (i, sample) in buffer.data.iter_mut().enumerate() {
        *sample = (i % 251) as u8;
    }
    let token = job::JobProgress::new();
    let widest = crate::cancel::test_support::pause_once(&token, "widest-horizontal");
    let next = crate::cancel::test_support::pause_once(&token, "accented-after-widest");
    next.release();
    let worker_token = token.clone();
    let worker =
        std::thread::spawn(move || job::scope(&worker_token, || apply(&filter, &mut buffer)));
    let reached = widest.wait();
    token.cancel();
    widest.release();
    let result = worker.join().expect("Accented Edges worker panicked");
    assert!(reached, "Accented Edges never reached morphology");
    assert!(
        !next.reached(),
        "Accented Edges started the next pass after cancellation"
    );
    assert!(matches!(result, Err(FilterError::Cancelled)));
}

#[test]
fn cancelled_crosshatch_does_not_start_sharpening() {
    let filter = crate::catalogue::default_filter(crate::FilterKind::Crosshatch).unwrap();
    let mut buffer = PixelBuffer::new(256, 256, 3);
    for (i, sample) in buffer.data.iter_mut().enumerate() {
        *sample = (i % 251) as u8;
    }
    let token = job::JobProgress::new();
    let rows = crate::cancel::test_support::pause_once(&token, "brush-strokes-work");
    let sharpen = crate::cancel::test_support::pause_once(&token, "crosshatch-before-sharpen");
    sharpen.release();
    let worker_token = token.clone();
    let worker =
        std::thread::spawn(move || job::scope(&worker_token, || apply(&filter, &mut buffer)));
    let reached = rows.wait();
    token.cancel();
    rows.release();
    let result = worker.join().expect("Crosshatch worker panicked");
    assert!(reached, "Crosshatch never completed an output row");
    assert!(
        !sharpen.reached(),
        "Crosshatch started sharpening after cancellation"
    );
    assert!(matches!(result, Err(FilterError::Cancelled)));
}

#[test]
fn cancelled_neon_glow_lightness_preserves_input() {
    let filter = Filter::NeonGlow {
        glow_size: 5,
        glow_brightness: 20,
        glow_color: [245, 50, 180],
    };
    for stage in [
        "pixmap-allocate",
        "lightness-row",
        "photorust-blur-vertical",
        "neon-output",
    ] {
        cancel_at(filter.clone(), stage);
    }
}

#[test]
fn sketch_preparation_and_output_cancellation_preserves_input() {
    use crate::FilterKind;

    let fixture = |kind| {
        instances::all()
            .into_iter()
            .find(|filter| filter.kind() == kind)
            .expect("Sketch fixture")
    };
    for kind in [
        FilterKind::BasRelief,
        FilterKind::ChalkCharcoal,
        FilterKind::Chrome,
        FilterKind::ConteCrayon,
        FilterKind::NotePaper,
        FilterKind::Photocopy,
        FilterKind::Plaster,
        FilterKind::Reticulation,
        FilterKind::Stamp,
        FilterKind::TornEdges,
        FilterKind::WaterPaper,
    ] {
        cancel_at(fixture(kind), "sketch-field");
        cancel_at(fixture(kind), "sketch-work");
    }
    cancel_at(fixture(FilterKind::GraphicPen), "sketch-work");
    cancel_at(fixture(FilterKind::HalftonePattern), "sketch-work");
    cancel_at(fixture(FilterKind::Chrome), "sketch-percentile");
    cancel_at(fixture(FilterKind::NotePaper), "sketch-update");
    cancel_at(fixture(FilterKind::Reticulation), "sketch-update");
    cancel_at(fixture(FilterKind::Stamp), "sketch-update");
    cancel_at(fixture(FilterKind::TornEdges), "sketch-update");
}

#[test]
fn cancellable_chrome_matches_the_sort_based_filter() {
    let filter = instances::all()
        .into_iter()
        .find(|f| f.kind() == crate::FilterKind::Chrome)
        .expect("Chrome fixture");
    let mut scoped = PixelBuffer::new(73, 71, 4);
    for (i, value) in scoped.data.iter_mut().enumerate() {
        *value = ((i / 11 + i * 7) % 251) as u8;
    }
    let mut direct = scoped.clone();
    apply(&filter, &mut direct).unwrap();
    let token = job::JobProgress::new();
    job::scope(&token, || apply(&filter, &mut scoped)).unwrap();
    assert_eq!(scoped, direct);
}

#[test]
fn brush_preparation_and_output_cancellation_preserves_input() {
    use crate::FilterKind;

    let fixture = |kind| {
        instances::all()
            .into_iter()
            .find(|f| f.kind() == kind)
            .expect("Brush Strokes fixture")
    };
    for kind in [
        FilterKind::AccentedEdges,
        FilterKind::AngledStrokes,
        FilterKind::DarkStrokes,
        FilterKind::InkOutlines,
        FilterKind::Spatter,
        FilterKind::SumiE,
    ] {
        cancel_at(fixture(kind), "brush-field");
        cancel_at(fixture(kind), "brush-output");
    }
    cancel_at(fixture(FilterKind::InkOutlines), "brush-flood");
    cancel_at(fixture(FilterKind::AngledStrokes), "brush-sharpen");
    cancel_at(fixture(FilterKind::Spatter), "brush-pixel-median");
    cancel_at(fixture(FilterKind::SprayedStrokes), "brush-output");
    cancel_at(fixture(FilterKind::SprayedStrokes), "brush-copyback");
}

#[test]
fn texture_cells_and_reductions_cancel_without_publishing() {
    use crate::FilterKind;

    let fixture = |kind| {
        instances::all()
            .into_iter()
            .find(|f| f.kind() == kind)
            .expect("Texture fixture")
    };
    for kind in [FilterKind::Craquelure, FilterKind::MosaicTiles] {
        cancel_at(fixture(kind), "texture-field");
        cancel_at(fixture(kind), "texture-cell-output");
    }
    let patchwork = Filter::Patchwork {
        square_size: 2,
        relief: 8,
        seed: 7,
    };
    cancel_at(patchwork.clone(), "texture-field");
    cancel_at(patchwork, "texture-cell-output");
    cancel_at(fixture(FilterKind::Craquelure), "texture-cracks");
    let stained_glass = Filter::StainedGlass {
        cell_size: 2,
        border_thickness: 2,
        light_intensity: 3,
        foreground: [20, 30, 40],
        seed: 7,
    };
    for stage in [
        "texture-glass-cell",
        "texture-glass-tallies",
        "texture-glass-reduce",
        "texture-glass-colors",
        "texture-cell-output",
    ] {
        cancel_at(stained_glass.clone(), stage);
    }
}

#[test]
fn frame_and_extrude_cancel_during_geometry_and_output() {
    use crate::FilterKind;
    let fixture = |kind| {
        instances::all()
            .into_iter()
            .find(|f| f.kind() == kind)
            .expect("fixture")
    };

    for stage in [
        "extrude-plan",
        "extrude-sort",
        "extrude-merge",
        "extrude-output",
    ] {
        cancel_at(fixture(FilterKind::Extrude), stage);
    }
    for stage in ["frame-raster", "frame-output"] {
        cancel_at(fixture(FilterKind::PictureFrame), stage);
    }
    let mut moulding = fixture(FilterKind::PictureFrame);
    if let Filter::PictureFrame { options } = &mut moulding {
        options.frame = 36;
    }
    cancel_at(moulding, "frame-moulding");
}

#[test]
fn cancellable_sort_keeps_equal_elements_in_input_order() {
    let source: Vec<_> = (0..4351).map(|i| (i % 23, i)).collect();
    let mut reference = source.clone();
    reference.sort_by_key(|item| item.0);
    let job = job::JobProgress::new();
    let result = crate::cancel::stable_sort(source, &job, "test-sort", "test-merge", |a, b| {
        a.0.cmp(&b.0)
    })
    .unwrap();
    assert_eq!(result, reference);
}

#[test]
fn artistic_paint_stages_cancel_without_publishing() {
    use crate::FilterKind;
    let fixture = |kind| {
        let mut filter = instances::all()
            .into_iter()
            .find(|f| f.kind() == kind)
            .expect("Artistic fixture");
        match &mut filter {
            Filter::DryBrush { texture, .. } | Filter::Fresco { texture, .. } => *texture = 3,
            Filter::Underpainting { texture, .. } => texture.invert = true,
            _ => {}
        }
        filter
    };
    for (kind, stages) in [
        (
            FilterKind::DryBrush,
            &["paint-dabs", "paint-raise", "paint-finish"][..],
        ),
        (FilterKind::Fresco, &["paint-plaster", "paint-raise"][..]),
        (
            FilterKind::PaintDaubs,
            &[
                "paint-alpha",
                "paint-sparkle-band",
                "paint-sparkle-lines",
                "paint-sparkle-output",
                "paint-sharpen",
                "paint-brilliance",
            ][..],
        ),
        (
            FilterKind::PlasticWrap,
            &["paint-field", "paint-relief", "paint-wrap-output"][..],
        ),
        (
            FilterKind::PosterEdges,
            &["paint-field", "paint-poster-output"][..],
        ),
        (
            FilterKind::RoughPastels,
            &["paint-pastel-drag", "paint-pastel-output"][..],
        ),
        (FilterKind::Sponge, &["paint-specks", "paint-sponge"][..]),
        (
            FilterKind::Underpainting,
            &["paint-alpha", "paint-under-invert", "paint-under-output"][..],
        ),
        (
            FilterKind::Watercolor,
            &[
                "paint-water-grain",
                "paint-water-pools",
                "paint-water-output",
            ][..],
        ),
    ] {
        for &stage in stages {
            cancel_at(fixture(kind), stage);
        }
    }
}

#[test]
fn shared_preparation_and_ported_conversion_cancel_without_publishing() {
    use crate::{FilterKind, GrainType};
    let fixture = |kind| {
        instances::all()
            .into_iter()
            .find(|f| f.kind() == kind)
            .expect("catalogue fixture")
    };
    for stage in ["crosshatch-lines", "crosshatch-detail"] {
        cancel_at(fixture(FilterKind::Crosshatch), stage);
    }
    for (grain, stage) in [
        (GrainType::Regular, "grain-colour"),
        (GrainType::Vertical, "grain-streaks"),
        (GrainType::Speckle, "grain-neighbourhood"),
    ] {
        let mut filter = fixture(FilterKind::Grain);
        if let Filter::Grain { grain_type, .. } = &mut filter {
            *grain_type = grain;
        }
        cancel_at(filter, stage);
    }
    cancel_at(fixture(FilterKind::ColoredPencil), "detail-map");
    for stage in [
        "pixmap-interleave",
        "pixmap-colour-write",
        "pixmap-alpha-write",
    ] {
        cancel_at(fixture(FilterKind::Twirl), stage);
    }
}

fn active_fixture(filter: Filter) -> Filter {
    use std::sync::Arc;
    match filter {
        Filter::Liquify { .. } => {
            let mut mesh = crate::LiquifyMesh::new(256, 256);
            let brush = crate::LiquifyBrush::new(crate::LiquifyTool::ForwardWarp, 50.0);
            mesh.stroke_to(&brush, [100.0, 100.0, 1.0], [120.0, 100.0, 1.0])
                .expect("non-identity liquify mesh");
            Filter::Liquify {
                mesh: Arc::new(mesh),
            }
        }
        Filter::AdaptiveWideAngle { .. } => Filter::AdaptiveWideAngle {
            params: crate::AwaParams {
                scale: 1.2,
                ..Default::default()
            },
        },
        Filter::VanishingPoint { .. } => Filter::VanishingPoint {
            edit: Arc::new(crate::VpEdit {
                patch: Some(crate::VpPatch {
                    x: 0,
                    y: 0,
                    width: 256,
                    height: 256,
                    rgba: Arc::new(vec![100; 256 * 256 * 4]),
                }),
                ..Default::default()
            }),
        },
        Filter::Custom { .. } => {
            let mut kernel = [[0.0; 5]; 5];
            kernel[2][2] = 0.5;
            kernel[2][3] = 0.5;
            Filter::Custom {
                kernel,
                scale: 1.0,
                offset: 0.0,
            }
        }
        Filter::Displace { .. } => Filter::Displace {
            map: Arc::new(
                crate::DisplaceMap::new(256, 256, vec![192; 256 * 256], vec![64; 256 * 256])
                    .unwrap(),
            ),
            horizontal_scale: 10.0,
            vertical_scale: 10.0,
            fit: crate::DisplaceFit::StretchToFit,
            wrap: false,
        },
        other => other,
    }
}

mod catalogue;
