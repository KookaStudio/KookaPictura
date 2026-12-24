use pictura_core::{job, PixelBuffer};
use pictura_filters::{apply, Filter, FilterError};

#[test]
fn a_pre_cancelled_filter_leaves_its_input_untouched() {
    let mut buffer = PixelBuffer::new(64, 64, 3);
    for (i, sample) in buffer.data.iter_mut().enumerate() {
        *sample = (i % 251) as u8;
    }
    let original = buffer.clone();
    let token = job::JobProgress::new();
    token.cancel();
    let result = job::scope(&token, || {
        apply(&Filter::GaussianBlur { radius: 5.0 }, &mut buffer)
    });
    assert!(matches!(result, Err(FilterError::Cancelled)));
    assert_eq!(buffer, original);
}

#[test]
fn uncancelled_filter_parity() {
    use pictura_filters::{NoiseDistribution, Quality, RadialMethod};

    let filters = [
        Filter::GaussianBlur { radius: 3.0 },
        Filter::BoxBlur { radius: 3 },
        Filter::RadialBlur {
            method: RadialMethod::Spin,
            amount: 20.0,
            center: (0.5, 0.5),
            quality: Quality::Good,
        },
        Filter::SurfaceBlur {
            radius: 3,
            threshold: 20,
        },
        Filter::AddNoise {
            amount: 10.0,
            distribution: NoiseDistribution::Uniform,
            monochromatic: false,
            seed: 42,
        },
    ];
    let mut source = PixelBuffer::new(73, 61, 4);
    for (i, sample) in source.data.iter_mut().enumerate() {
        *sample = ((i * 17 + i / 73) % 251) as u8;
    }
    for filter in filters {
        let mut expected = source.clone();
        let mut actual = source.clone();
        apply(&filter, &mut expected).expect("ordinary filter succeeds");
        let token = job::JobProgress::new();
        job::scope(&token, || apply(&filter, &mut actual)).expect("job filter succeeds");
        assert_eq!(actual, expected, "{filter:?}");
    }
}

#[test]
#[ignore = "manual cancellation latency profile on a representative system; run with --ignored --nocapture"]
fn filter_cancellation_latency_profile() {
    use std::sync::mpsc;
    use std::time::{Duration, Instant};

    let grain = Filter::FilmGrain {
        grain: 12,
        highlight_area: 10,
        intensity: 7,
        seed: 42,
    };
    let lens = Filter::LensBlur {
        depth: None,
        focal: 0,
        invert: false,
        shape: pictura_filters::IrisShape::Hexagon,
        radius: 90,
        curvature: 20,
        rotation: 15.0,
        specular_brightness: 8,
        specular_threshold: 220,
        noise_amount: 0,
        noise_distribution: pictura_filters::NoiseDistribution::Uniform,
        monochromatic: false,
        faster: false,
        seed: 42,
    };
    let cases = [
        (
            "gaussian-radius-50",
            Filter::GaussianBlur { radius: 50.0 },
            "filter-copy",
        ),
        (
            "gaussian-radius-50",
            Filter::GaussianBlur { radius: 50.0 },
            "gaussian-horizontal",
        ),
        (
            "radial-spin-best",
            Filter::RadialBlur {
                method: pictura_filters::RadialMethod::Spin,
                amount: 100.0,
                center: (0.5, 0.5),
                quality: pictura_filters::Quality::Best,
            },
            "radial-tile",
        ),
        (
            "surface-radius-30",
            Filter::SurfaceBlur {
                radius: 30,
                threshold: 20,
            },
            "surface-row",
        ),
        ("lens-radius-90", lens, "lens-blur-row"),
        ("film-grain", grain.clone(), "pixmap-interleave"),
        ("film-grain", grain.clone(), "film-grain"),
        ("film-grain", grain, "pixmap-colour-write"),
    ];
    let mut input = PixelBuffer::new(6000, 4000, 3);
    for (i, sample) in input.data.iter_mut().enumerate() {
        *sample = (i % 251) as u8;
    }
    let parallelism = std::thread::available_parallelism().map_or(0, usize::from);
    eprintln!(
        "engine cancellation profile arch={} threads={parallelism} warmup=1 samples=3",
        std::env::consts::ARCH
    );
    for (name, filter, stage) in cases {
        let mut samples = Vec::new();
        for run in 0..4 {
            let token = job::JobProgress::new();
            // The probe tracks actual stage entry and exit without pausing work.
            let probe = pictura_filters::cancel::profiling::observe_stage(&token, stage);
            let worker_token = token.clone();
            let filter = filter.clone();
            let mut buffer = input.clone();
            let (send, receive) = mpsc::channel();
            let worker = std::thread::spawn(move || {
                let result = job::scope(&worker_token, || apply(&filter, &mut buffer));
                let _ = send.send(result);
            });
            let cancelled = probe.cancel_while_active(&token, Duration::from_secs(60));
            if cancelled.is_none() {
                token.cancel();
            }
            let result = receive.recv_timeout(Duration::from_secs(10));
            let deadline = Instant::now() + Duration::from_secs(10);
            while !worker.is_finished() && Instant::now() < deadline {
                std::thread::yield_now();
            }
            let finished = worker.is_finished();
            let completed = Instant::now();
            if finished {
                worker.join().expect("filter worker panicked");
            } else {
                drop(worker);
            }
            let cancelled = cancelled.expect("requested stage did not run");
            let latency = completed.duration_since(cancelled);
            let result = result.expect("cancelled worker did not report within 10 seconds");
            assert!(
                finished,
                "{name}: cancelled worker did not exit within 10 seconds"
            );

            assert!(
                matches!(result, Err(FilterError::Cancelled)),
                "{name}: {result:?}"
            );
            if run != 0 {
                samples.push(latency);
            }
        }
        samples.sort_unstable();
        let [min, median, max] = samples.as_slice() else {
            unreachable!("three samples")
        };
        eprintln!("{name} backend=cpu size=6000x4000 stage={stage} min={min:?} median={median:?} max={max:?}");
        assert!(
            *max <= Duration::from_millis(100),
            "{name} {stage}: {max:?}"
        );
    }
}
