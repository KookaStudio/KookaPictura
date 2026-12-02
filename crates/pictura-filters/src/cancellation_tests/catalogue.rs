use super::*;

#[test]
fn cancellation_execution_families() {
    let smudge = Filter::SmudgeStick {
        stroke_length: 5,
        highlight_area: 2,
        intensity: 5,
        seed: 33,
    };
    for stage in [
        "pixmap-motion",
        "smudge-detail",
        "smudge-darkest",
        "smudge-output",
    ] {
        cancel_at(smudge.clone(), stage);
    }
    let hdr = Filter::HdrToning(crate::HdrToningParams {
        radius: 300.0,
        ..Default::default()
    });
    for stage in [
        "hdr-luminance",
        "hdr-box-row",
        "hdr-box-column",
        "hdr-box-prime",
        "hdr-box-output",
        "hdr-pivot",
        "hdr-output",
    ] {
        cancel_at(hdr.clone(), stage);
    }
    let texturizer = Filter::Texturizer {
        texture: crate::TextureOptions {
            relief: 20,
            invert: true,
            ..Default::default()
        },
    };
    for stage in [
        "texture-allocate",
        "texture-height",
        "texture-invert",
        "field-blur-vertical",
        "texture-shade",
    ] {
        cancel_at(texturizer.clone(), stage);
    }
    let tilt = Filter::TiltShift {
        pins: vec![crate::TiltPin {
            distortion: 60.0,
            ..Default::default()
        }],
        bokeh: Default::default(),
        noise: Default::default(),
    };
    for stage in [
        "field-bracket",
        "tilt-allocate",
        "tilt-vectors",
        "tilt-smear",
    ] {
        cancel_at(tilt.clone(), stage);
    }
    let iris = instances::all()
        .into_iter()
        .find(|filter| matches!(filter, Filter::IrisBlur { .. }))
        .expect("iris blur fixture");
    cancel_at(iris, "field-bracket");
    for (kind, stages) in [
        (
            crate::FilterKind::PathBlur,
            &[
                "path-field",
                "motion-allocate",
                "path-gather",
                "motion-writeback",
            ][..],
        ),
        (
            crate::FilterKind::SpinBlur,
            &["motion-allocate", "spin-gather", "motion-writeback"][..],
        ),
        (crate::FilterKind::BlurGallery, &["gallery-merge"][..]),
    ] {
        let filter = instances::all()
            .into_iter()
            .find(|filter| filter.kind() == kind)
            .expect("motion blur fixture");
        for &stage in stages {
            cancel_at(filter.clone(), stage);
        }
    }
    for (kind, stages) in [
        (
            crate::MezzotintType::CoarseDots,
            &[
                "mezzotint-grain",
                "mezzotint-grain-spread",
                "mezzotint-output",
            ][..],
        ),
        (
            crate::MezzotintType::LongStrokes,
            &[
                "mezzotint-streak-allocate",
                "mezzotint-streak",
                "mezzotint-tail",
                "mezzotint-columns-copy",
                "mezzotint-columns",
                "mezzotint-streak-spread",
                "mezzotint-output",
            ][..],
        ),
    ] {
        for &stage in stages {
            cancel_at(Filter::Mezzotint { kind, seed: 33 }, stage);
        }
    }
    let cutout = Filter::Cutout {
        levels: 5,
        edge_simplicity: 1,
        edge_fidelity: 2,
    };
    for stage in [
        "pixmap-median-row",
        "cutout-bands",
        "cutout-tidy",
        "cutout-allocate",
        "cutout-flood",
        "cutout-colours",
        "cutout-paint",
    ] {
        cancel_at(cutout.clone(), stage);
    }
    let dry_brush = Filter::DryBrush {
        brush_size: 4,
        brush_detail: 5,
        texture: 2,
        seed: 19,
    };
    cancel_at(dry_brush, "roughness-row");
    let reduce = Filter::ReduceNoise(crate::ReduceNoiseParams {
        reduce_color_noise: 40.0,
        sharpen_details: 30.0,
        remove_jpeg_artifacts: true,
        channels: [crate::ChannelDetail {
            strength: 8.0,
            preserve_details: 20.0,
        }; 3],
    });
    for stage in [
        "denoise-allocate",
        "denoise-bilateral",
        "denoise-write",
        "denoise-chroma-luma",
        "denoise-blur-input",
        "plane-blur-allocate-horizontal",
        "plane-blur-allocate-vertical",
        "denoise-blur-output",
        "denoise-chroma-write",
        "denoise-sharpen-luma",
        "denoise-sharpen-write",
        "denoise-deblock",
    ] {
        cancel_at(reduce.clone(), stage);
    }
    let tiles = Filter::Tiles {
        count: 8,
        offset: 21,
        fill: crate::TileFill::InverseImage,
        foreground: [0; 3],
        background: [255; 3],
    };
    for stage in ["tiles-ground", "tiles-place"] {
        cancel_at(tiles.clone(), stage);
    }
    cancel_at(
        Filter::Diffuse {
            mode: crate::DiffuseMode::Anisotropic,
        },
        "diffuse-anisotropic-row",
    );
    let cases = [
        (Filter::GaussianBlur { radius: 5.0 }, "gaussian-vertical"),
        (Filter::GaussianBlur { radius: 5.0 }, "gaussian-allocate"),
        (Filter::BoxBlur { radius: 3 }, "box-vertical"),
        (Filter::BoxBlur { radius: 3 }, "box-allocate-tmp"),
        (Filter::BoxBlur { radius: 3 }, "box-allocate-out"),
        (
            Filter::RadialBlur {
                method: RadialMethod::Spin,
                amount: 20.0,
                center: (0.5, 0.5),
                quality: Quality::Good,
            },
            "radial-tile",
        ),
        (
            Filter::SurfaceBlur {
                radius: 3,
                threshold: 20,
            },
            "surface-row",
        ),
        (
            Filter::AddNoise {
                amount: 10.0,
                distribution: NoiseDistribution::Uniform,
                monochromatic: false,
                seed: 42,
            },
            "noise-row",
        ),
    ];
    for (filter, stage) in cases {
        cancel_at(filter, stage);
    }
    let families = [
        (crate::FilterKind::ColoredPencil, "artistic-work"),
        (crate::FilterKind::Crosshatch, "brush-strokes-work"),
        (crate::FilterKind::Charcoal, "sketch-work"),
        (crate::FilterKind::Grain, "texture-work"),
        (crate::FilterKind::Mosaic, "pixelate-work"),
        (crate::FilterKind::Fragment, "fragment-row"),
        (crate::FilterKind::Pointillize, "pointillize-row"),
        (crate::FilterKind::ColorHalftone, "halftone-row"),
        (crate::FilterKind::Emboss, "stylize-work"),
        (crate::FilterKind::Emboss, "emboss-source"),
        (crate::FilterKind::FindEdges, "find-edges-source"),
        (crate::FilterKind::FindEdges, "pixmap-copy"),
        (crate::FilterKind::FindEdges, "pixmap-premultiply"),
        (crate::FilterKind::FindEdges, "find-edges-row"),
        (crate::FilterKind::Diffuse, "diffuse-row"),
        (crate::FilterKind::TraceContour, "trace-contour-row"),
        (crate::FilterKind::Wind, "wind-row"),
        (crate::FilterKind::SharpenEdges, "sharpen-edges-source"),
        (crate::FilterKind::SharpenEdges, "sharpen-edges-luma"),
        (crate::FilterKind::SharpenEdges, "sharpen-edges-row"),
        (crate::FilterKind::Median, "median-work"),
        (crate::FilterKind::Despeckle, "despeckle-row"),
        (crate::FilterKind::DustAndScratches, "pixmap-median-row"),
        (crate::FilterKind::DustAndScratches, "dust-writeback"),
        (crate::FilterKind::NtscColors, "ntsc-block"),
        (crate::FilterKind::DeInterlace, "deinterlace-row"),
        (crate::FilterKind::Solarize, "solarize-block"),
        (crate::FilterKind::Clouds, "cloud-field"),
        (crate::FilterKind::Fibers, "fibers-work"),
        (crate::FilterKind::LensFlare, "lens-flare-row"),
        (crate::FilterKind::Lighting, "lighting-row"),
        (crate::FilterKind::Average, "average-work"),
        (crate::FilterKind::Blur, "gaussian-horizontal"),
        (crate::FilterKind::BlurMore, "gaussian-horizontal"),
        (crate::FilterKind::SmartBlur, "smart-blur-row"),
        (crate::FilterKind::SmartSharpen, "smart-sharpen-work"),
        (crate::FilterKind::LensBlur, "lens-blur-row"),
        (crate::FilterKind::LensBlur, "lens-radii"),
        (crate::FilterKind::LensBlur, "lens-aperture"),
        (crate::FilterKind::LensBlur, "lens-luminance"),
        (crate::FilterKind::OceanRipple, "ocean-ripple-row"),
        (crate::FilterKind::Glass, "glass-row"),
        (crate::FilterKind::DiffuseGlow, "diffuse-glow-row"),
        (crate::FilterKind::Glass, "plane-blur-vertical"),
        (crate::FilterKind::EmbedWatermark, "watermark-row"),
        (crate::FilterKind::UnsharpMask, "unsharp-combine"),
        (crate::FilterKind::Sharpen, "unsharp-combine"),
        (crate::FilterKind::SharpenMore, "unsharp-combine"),
        (crate::FilterKind::DifferenceClouds, "cloud-output"),
        (crate::FilterKind::Maximum, "morphology-work"),
        (crate::FilterKind::Minimum, "morphology-work"),
        (crate::FilterKind::OilPaint, "oil-paint-work"),
    ];
    for (kind, stage) in families {
        let filter = crate::catalogue::default_filter(kind).expect("default filter fixture");
        cancel_at(filter, stage);
    }
    for (kind, stage) in [
        (crate::FilterKind::Custom, "custom-row"),
        (crate::FilterKind::Offset, "offset-row"),
        (crate::FilterKind::HighPass, "high-pass-combine"),
        (crate::FilterKind::LensCorrection, "lens-correction-row"),
    ] {
        let filter = instances::all()
            .into_iter()
            .find(|filter| filter.kind() == kind)
            .expect("filter fixture");
        cancel_at(active_fixture(filter), stage);
    }
    for filter in [
        Filter::Maximum {
            radius: 3,
            preserve: crate::MorphologyPreserve::Roundness,
        },
        Filter::Minimum {
            radius: 3,
            preserve: crate::MorphologyPreserve::Roundness,
        },
    ] {
        cancel_at(filter, "morphology-work");
    }
    for stage in ["kuwahara-sum", "kuwahara-output", "palette-map"] {
        let filter = crate::catalogue::default_filter(crate::FilterKind::PaletteKnife)
            .expect("default Palette Knife fixture");
        cancel_at(filter, stage);
    }
    for stage in ["disc-summed-area", "disc-output"] {
        let filter = crate::catalogue::default_filter(crate::FilterKind::Fresco)
            .expect("default Fresco fixture");
        cancel_at(filter, stage);
    }
    for stage in ["photorust-blur-horizontal", "photorust-blur-vertical"] {
        let filter = crate::catalogue::default_filter(crate::FilterKind::Pointillize)
            .expect("default Pointillize fixture");
        cancel_at(filter, stage);
    }
    for kind in [
        crate::FilterKind::Pinch,
        crate::FilterKind::PolarCoordinates,
        crate::FilterKind::Shear,
        crate::FilterKind::Ripple,
        crate::FilterKind::Spherize,
        crate::FilterKind::Twirl,
        crate::FilterKind::Wave,
        crate::FilterKind::ZigZag,
    ] {
        let filter = instances::all()
            .into_iter()
            .find(|filter| filter.kind() == kind)
            .expect("distortion fixture");
        cancel_at(filter, "remap-row");
    }
    let mut displaced = instances::all()
        .into_iter()
        .find(|filter| filter.kind() == crate::FilterKind::Displace)
        .unwrap();
    if let Filter::Displace { map, .. } = &mut displaced {
        let mut horizontal = vec![128u8; 128 * 128];
        *horizontal.last_mut().unwrap() = 129;
        *map = std::sync::Arc::new(
            crate::DisplaceMap::new(128, 128, horizontal, vec![128; 128 * 128]).unwrap(),
        );
    }
    cancel_at(displaced.clone(), "remap-row");
    cancel_at(displaced, "displace-map-scan");
    let mut wave = instances::all()
        .into_iter()
        .find(|filter| filter.kind() == crate::FilterKind::Wave)
        .unwrap();
    if let Filter::Wave { generators, .. } = &mut wave {
        *generators = 999;
    }
    cancel_at(wave, "wave-generator");
    for stage in ["crystallize-owner", "crystallize-sum", "crystallize-write"] {
        let filter = crate::catalogue::default_filter(crate::FilterKind::Crystallize)
            .expect("default Crystallize fixture");
        cancel_at(filter, stage);
    }
    for stage in ["facet-medoid", "facet-grow", "facet-write"] {
        let filter = crate::catalogue::default_filter(crate::FilterKind::Facet)
            .expect("default Facet fixture");
        cancel_at(filter, stage);
    }
    for stage in ["oil-paint-height", "oil-paint-shade"] {
        let filter = crate::catalogue::default_filter(crate::FilterKind::OilPaint)
            .expect("default Oil Paint fixture");
        cancel_at(filter, stage);
    }
}

#[test]
fn cancel_while_waiting_for_seed_lock() {
    use std::sync::mpsc;
    use std::time::Duration;

    let noise = || Filter::AddNoise {
        amount: 10.0,
        distribution: NoiseDistribution::Uniform,
        monochromatic: false,
        seed: 42,
    };
    let expected_seed = crate::photorust::with_seed(42, crate::photorust::seed);
    let holder_token = job::JobProgress::new();
    let holder_gate = crate::cancel::test_support::pause_once(&holder_token, "seed-lock-held");
    let holder_job = holder_token.clone();
    let holder = std::thread::spawn(move || {
        let mut buffer = PixelBuffer::new(32, 32, 3);
        job::scope(&holder_job, || apply(&noise(), &mut buffer))
    });
    let holder_reached = holder_gate.wait();
    let holder_seed = crate::photorust::seed();

    let waiter_token = job::JobProgress::new();
    let waiter_gate = crate::cancel::test_support::pause_once(&waiter_token, "seed-lock-wait");
    let waiter_job = waiter_token.clone();
    let (send, receive) = mpsc::channel();
    let waiter = std::thread::spawn(move || {
        let mut buffer = PixelBuffer::new(32, 32, 3);
        let result = job::scope(&waiter_job, || apply(&noise(), &mut buffer));
        let _ = send.send(result);
    });
    let waiter_reached = waiter_gate.wait();
    waiter_token.cancel();
    waiter_gate.release();
    let result_while_locked = receive.recv_timeout(Duration::from_secs(2));
    let seed_while_locked = crate::photorust::seed();
    holder_gate.release();
    holder
        .join()
        .expect("holder panicked")
        .expect("holder succeeded");
    waiter.join().expect("waiter panicked");
    assert!(
        holder_reached && waiter_reached,
        "seed lock checkpoints were not reached"
    );
    assert_ne!(expected_seed, 0);
    assert_eq!(holder_seed, expected_seed, "holder seed was not installed");
    assert!(matches!(
        result_while_locked,
        Ok(Err(FilterError::Cancelled))
    ));
    assert_eq!(
        seed_while_locked, holder_seed,
        "waiter changed the holder's seed"
    );
}

#[test]
fn cancelled_seed_lock_holder_restores_seed() {
    let filter = || Filter::AddNoise {
        amount: 10.0,
        distribution: NoiseDistribution::Uniform,
        monochromatic: false,
        seed: 42,
    };
    let mut expected = PixelBuffer::new(32, 32, 3);
    let next_filter = Filter::AddNoise {
        amount: 10.0,
        distribution: NoiseDistribution::Uniform,
        monochromatic: false,
        seed: 43,
    };
    apply(&next_filter, &mut expected).expect("baseline seeded filter succeeds");
    let token = job::JobProgress::new();
    let held = crate::cancel::test_support::pause_once(&token, "seed-lock-held");
    let reset = crate::cancel::test_support::pause_once(&token, "seed-reset-before-unlock");
    let worker_token = token.clone();
    let worker = std::thread::spawn(move || {
        let mut buffer = PixelBuffer::new(32, 32, 3);
        job::scope(&worker_token, || apply(&filter(), &mut buffer))
    });
    let reached = held.wait();
    token.cancel();
    held.release();
    let reset_reached = reset.wait();
    let restored_seed = crate::photorust::seed();
    reset.release();
    let cancelled = worker.join().expect("holder panicked");
    let mut actual = PixelBuffer::new(32, 32, 3);
    let next_result = apply(&next_filter, &mut actual);
    assert!(
        reached && reset_reached,
        "seed lock checkpoints were not reached"
    );
    assert!(matches!(cancelled, Err(FilterError::Cancelled)));
    assert_eq!(restored_seed, 0, "cancelled holder leaked its seed");
    next_result.expect("next seeded filter succeeds");
    assert_eq!(actual, expected, "subsequent seeded output changed");
}

#[test]
fn cancellation_catalogue_fixtures() {
    let fixtures = instances::all();
    let mut kinds: Vec<_> = fixtures.iter().map(|filter| filter.kind().name()).collect();
    let mut expected: Vec<_> = crate::FilterKind::ALL
        .iter()
        .map(|kind| kind.name())
        .collect();
    kinds.sort_unstable();
    expected.sort_unstable();
    assert_eq!(
        kinds, expected,
        "every filter kind needs an explicit fixture"
    );
    for filter in fixtures {
        cancel_at(active_fixture(filter), "filter-work");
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

#[test]
fn cancellable_field_spread_matches_and_stops() {
    let input: Vec<f32> = (0..4096).map(|i| (i % 251) as f32 - 125.0).collect();
    let mut expected = input.clone();
    crate::photorust::brush_strokes::unit_spread(&mut expected);
    let job = job::JobProgress::new();
    let mut actual = input.clone();
    job::scope(&job, || {
        crate::photorust::brush_strokes::unit_spread(&mut actual)
    });
    assert_eq!(actual, expected);
    for stage in ["field-spread-sum", "field-spread-write"] {
        let token = job::JobProgress::new();
        let pause = crate::cancel::test_support::pause_once(&token, stage);
        let worker_token = token.clone();
        let mut field = input.clone();
        let worker = std::thread::spawn(move || {
            job::scope(&worker_token, || {
                crate::photorust::brush_strokes::unit_spread(&mut field)
            });
        });
        let reached = pause.wait();
        token.cancel();
        pause.release();
        worker.join().expect("field worker panicked");
        assert!(reached && !pause.did_work());
    }
}

#[test]
fn cancellable_field_blur_matches_and_stops() {
    let input: Vec<f32> = (0..128 * 128).map(|i| (i % 251) as f32).collect();
    let mut expected = input.clone();
    crate::photorust::artistic::blur_field(&mut expected, 128, 128, 3.0);
    let job = job::JobProgress::new();
    let mut actual = input.clone();
    job::scope(&job, || {
        crate::photorust::artistic::blur_field(&mut actual, 128, 128, 3.0)
    });
    assert_eq!(actual, expected);
    for stage in ["field-blur-horizontal", "field-blur-vertical"] {
        let token = job::JobProgress::new();
        let pause = crate::cancel::test_support::pause_once(&token, stage);
        let worker_token = token.clone();
        let mut field = input.clone();
        let worker = std::thread::spawn(move || {
            job::scope(&worker_token, || {
                crate::photorust::artistic::blur_field(&mut field, 128, 128, 3.0)
            });
        });
        let reached = pause.wait();
        token.cancel();
        pause.release();
        worker.join().expect("field blur worker panicked");
        assert!(reached && !pause.did_work());
    }
}
