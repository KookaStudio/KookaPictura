use super::*;

struct Fixture(PathBuf);

impl Fixture {
    fn new() -> Self {
        static NEXT: AtomicU32 = AtomicU32::new(0);
        let id = NEXT.fetch_add(1, Ordering::Relaxed);
        let path =
            std::env::temp_dir().join(format!("pictura-photomerge-{}-{id}", std::process::id()));
        fs::create_dir(&path).unwrap();
        let fixture = Self(path);
        let rgba: Vec<u8> = (0..160u32 * 128)
            .flat_map(|i| {
                let (x, y) = (i % 160, i / 160);
                let area = (x / 8) * (y / 7);
                let value = x * 17 + y * 31 + area * 11;
                let intensity = (value % 251) as u8;
                [intensity, intensity.wrapping_add(43), intensity, 255]
            })
            .collect();
        let bytes = pictura_codec::encode_png_rgba(&rgba, 160, 128).unwrap();
        for name in ["alpha.png", "beta.png"] {
            fs::write(fixture.0.join(name), &bytes).unwrap();
        }
        fixture
    }

    fn options(&self) -> JobOptions {
        JobOptions {
            files: ["alpha.png", "beta.png"]
                .map(|name| self.0.join(name).to_string_lossy().into_owned())
                .into(),
            folder: String::new(),
            blend: true,
            layout: Layout::Reposition,
            vignette: false,
            geometric: false,
        }
    }

    fn source_count(&self) -> usize {
        fs::read_dir(&self.0).unwrap().count()
    }
}

impl Drop for Fixture {
    fn drop(&mut self) {
        let _ = fs::remove_dir_all(&self.0);
    }
}

#[test]
fn photomerge_applies_independent_lens_corrections() {
    use pictura_filters::{LensCorrectionParams, LensModel};
    use pictura_render::document_ops::photomerge::source_layer;

    let rgba: Vec<u8> = (0..4096)
        .flat_map(|i| [(i % 251) as u8, 60, 110, 255])
        .collect();
    let raw = source_layer("profiled.png", 64, 64, &rgba);
    let mut vignette = raw.clone();
    let mut geometry = raw.clone();
    let mut unprofiled = raw.clone();
    let params = LensCorrectionParams {
        profile: Some(LensModel {
            distortion: [0.2, 0.0, 0.0, 0.0, 0.0, 0.0],
            vignette: [-0.5, 0.0, 0.0],
            ..LensModel::NONE
        }),
        ..LensCorrectionParams::default()
    };
    assert!(correct_source(&mut vignette, Some(params.clone()), true, false).is_none());
    assert!(correct_source(&mut geometry, Some(params), false, true).is_none());
    let notice = correct_source(&mut unprofiled, None, true, true).unwrap();
    assert!(notice.contains("profiled.png"));
    assert_ne!(raw.channels()[0].data, vignette.channels()[0].data);
    assert_ne!(raw.channels()[0].data, geometry.channels()[0].data);
    assert_ne!(vignette.channels()[0].data, geometry.channels()[0].data);
    assert_eq!(raw.channels()[0].data, unprofiled.channels()[0].data);
}

#[test]
fn photomerge_refuses_unadmitted_sources() {
    assert!(checked_source_pixels(0, (8193, 10)).is_err());
    assert!(checked_source_pixels(31_999_999, (1, 2)).is_err());
    assert_eq!(
        checked_source_pixels(16_000_000, (4000, 4000)).unwrap(),
        32_000_000
    );
    assert!(checked_source_pixels(u64::MAX, (1, 1)).is_err());
    assert!(checked_source_pixels(0, (1, 0)).is_err());
    let invalid = b"not a PNG";
    assert!(automate_raster::probe(invalid, "png").is_err());
    assert!(automate_raster::check_dimensions((1, 1), (2, 1)).is_err());
    assert!(check_source_count(1).is_err());
    assert!(check_source_count(13).is_err());
    assert!(check_folder_entry_count(4097).is_err());
    assert!(admit_phase(0, 10, |_| None::<()>).is_err());

    let input = Fixture::new();
    let progress = AtomicU32::new(0);
    let cancel = AtomicBool::new(false);
    let denied = run_with_admission(
        input.options(),
        &cancel,
        &progress,
        |held, bytes, phase| {
            if phase == Phase::Source {
                return Err("File predecode admission denied.".into());
            }
            hold(held, bytes, phase)
        },
        |_, _, _, _, _| panic!("denied source reached rendering"),
    );
    assert_eq!(
        denied.err().as_deref(),
        Some("alpha.png: File predecode admission denied.")
    );
    assert_eq!(progress.load(Ordering::Relaxed), 0);
    assert_eq!(input.source_count(), 2);

    fs::write(input.0.join("alpha.png"), b"broken JPEG or PNG").unwrap();
    let malformed = run(input.options(), &cancel, &progress);
    assert!(malformed.err().unwrap().starts_with("alpha.png: "));
    assert_eq!(input.source_count(), 2);
}

#[test]
fn photomerge_refuses_unadmitted_output() {
    let mut called = false;
    assert!(admit_phase(MAX_WORK_BYTES, 1, |_| {
        called = true;
        Some(())
    })
    .is_err());
    assert!(!called);
    assert!(admit_phase(u64::MAX, 1, |_| {
        called = true;
        Some(())
    })
    .is_err());
    assert!(!called);
    assert!(admit_phase(12, 8, |n| {
        assert_eq!(n, 8);
        None::<()>
    })
    .is_err());

    let input = Fixture::new();
    let progress = AtomicU32::new(0);
    let denied = run_with_admission(
        input.options(),
        &AtomicBool::new(false),
        &progress,
        |held, bytes, phase| {
            if phase == Phase::Output {
                return Err("Fixture output memory refused.".into());
            }
            hold(held, bytes, phase)
        },
        |_, _, _, _, _| panic!("output allocation followed reservation refusal"),
    );
    assert_eq!(
        denied.err().as_deref(),
        Some("Fixture output memory refused.")
    );
    assert_eq!(progress.load(Ordering::Relaxed), 550);
    assert_eq!(input.source_count(), 2);
}

#[test]
fn photomerge_cancels_mid_worker_and_releases_memory() {
    use pictura_core::memory::{Governor, HostPaths, HostReading};
    use std::sync::{mpsc, OnceLock};
    use std::time::Duration;

    static ACCOUNTING: OnceLock<Governor> = OnceLock::new();
    let accounting = ACCOUNTING.get_or_init(|| Governor::new(HostPaths::default()));
    let (checkpoint, at_checkpoint) = mpsc::sync_channel(0);
    let (resume, continue_worker) = mpsc::sync_channel(0);
    let fixture = Fixture::new();
    let cancel = AtomicBool::new(false);
    let progress = AtomicU32::new(0);
    thread::scope(|scope| {
        let fixture = &fixture;
        let cancel = &cancel;
        let progress = &progress;
        let worker = scope.spawn(move || {
            pictura_core::memory::set_host_for_test(Some(HostReading {
                total: Some(4_000 * MIB),
                available: Some(4_000 * MIB),
                rss: Some(0),
                ..HostReading::default()
            }));
            run_with_admission(
                fixture.options(),
                cancel,
                progress,
                |held, bytes, phase| {
                    let lease = admit_phase(held, bytes, |bytes| {
                        accounting.reserve(bytes, phase.purpose()).ok()
                    })?;
                    if phase == Phase::Matching {
                        checkpoint.send(()).map_err(|e| e.to_string())?;
                        continue_worker
                            .recv_timeout(Duration::from_secs(5))
                            .map_err(|e| e.to_string())?;
                    }
                    Ok(lease)
                },
                |_, _, _, _, _| panic!("cancelled job reached rendering"),
            )
        });
        at_checkpoint.recv_timeout(Duration::from_secs(5)).unwrap();
        assert_eq!(progress.load(Ordering::Relaxed), 200);
        assert!(accounting.reserved() > 0);
        cancel.store(true, Ordering::Relaxed);
        resume.send(()).unwrap();
        assert_eq!(worker.join().unwrap().err().as_deref(), Some(CANCELLED));
    });
    assert_eq!(accounting.reserved(), 0);
    assert_eq!(fixture.source_count(), 2);
}
