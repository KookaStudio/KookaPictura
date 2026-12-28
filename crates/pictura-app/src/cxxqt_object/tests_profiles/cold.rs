//! Application cold profile: production open, a real full edit, repeated
//! fixed-direction edits, and a warm region.
//!
//! Run with
//! `cargo test -p pictura_app --lib first_full_edit_profile -- --ignored --nocapture`.
//! Set `PICTURA_PROFILE_PSD` to use a local document; otherwise a generated
//! fixture is used. Set `PICTURA_PROFILE_CPU_REFERENCE` to an independent
//! raw planar RGBA8 file for exact post-edit verification in every sample.

use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::{Duration, Instant};

use super::{pixel_layer, PictureViewRust};
use crate::cxxqt_object::edit::Edit;
use crate::cxxqt_object::impl_core::{
    last_backend, refresh_calls, reset_last_backend, reset_refresh_calls,
};
use crate::cxxqt_object::open_jobs::{apply_opened, decode_psd};
use crate::cxxqt_object::{metrics, picture};
use pictura_core::{BitDepth, ColorMode, Document, LayerMask, LayerStack, PsdRect};
use pictura_render::cold_profile::{Cohort, Report, PRIMARY, REGION, REPEATED_FULL};
use pictura_render::Backend;

const CHILD: &str = "cxxqt_object::tests_profiles::cold::first_full_edit_child";
const SAMPLES: usize = 3;

fn full(w: u32, h: u32) -> PsdRect {
    PsdRect {
        top: 0,
        left: 0,
        bottom: h as i32,
        right: w as i32,
    }
}

fn scene(w: u32, h: u32) -> Document {
    let background = pixel_layer("Background", w, h, (240, 240, 240));
    let group = pictura_codec::layer_from_parts(pictura_core::LayerParts {
        name: "group".into(),
        rect: full(w, h),
        is_group: true,
        children: LayerStack::from_layers(vec![
            pixel_layer("group-a", w, h, (30, 90, 160)),
            pixel_layer("group-b", w, h, (200, 120, 40)),
        ]),
        ..Default::default()
    });
    let mut base = pixel_layer("base", w, h, (255, 255, 255));
    base.name = "base".to_string();
    let mut clipped = pixel_layer("clipped", w, h, (10, 200, 80));
    clipped.clipping = true;
    let mut masked = pixel_layer("masked", w, h, (90, 40, 180));
    masked.mask = Some(LayerMask {
        rect: full(w, h),
        default_color: 0,
        data: Some(vec![128; (w * h) as usize].into()),
        ..Default::default()
    });
    let mut styled = pixel_layer("styled", w, h, (210, 70, 70));
    styled.opacity = 200;
    pictura_render::set_layer_style_value(&mut styled, "dropShadow.on", 1.0);
    let mut hidden = pixel_layer("hidden", w, h, (255, 0, 255));
    hidden.visible = false;
    let mut doc = Document::new(w, h, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = LayerStack::from_layers(vec![
        background, group, base, clipped, masked, styled, hidden,
    ]);
    doc
}

fn write_input(path: &Path, w: u32, h: u32) {
    let bytes = pictura_codec::write_psd(&scene(w, h)).expect("generated PSD writes");
    std::fs::write(path, bytes).expect("generated PSD");
}

fn temp_dir(label: &str) -> PathBuf {
    let path =
        std::env::temp_dir().join(format!("pictura-cold-app-{label}-{}", std::process::id()));
    std::fs::create_dir_all(&path).expect("create temp dir");
    path
}

/// Preserve the generated direction even when a higher opaque root exists.
fn compatible_target(doc: &Document, local: bool) -> Result<usize, String> {
    doc.layers
        .iter()
        .enumerate()
        .rev()
        .filter(|(_, layer)| {
            layer.visible
                && layer.kind() == pictura_core::LayerKind::Pixel
                && !layer.background
                && !layer.clipping
                && layer.lock.bits() == 0
                && (local || layer.opacity < 255)
                && layer.rect.width() > 0
                && layer.rect.height() > 0
        })
        .min_by_key(|(_, layer)| layer.opacity == 255)
        .map(|(index, _)| index)
        .ok_or_else(|| "requested profile input has no compatible edit target".to_string())
}

/// Resolve the optional local input without recording it in an error.
fn resolve_input(explicit: Option<&Path>, generated: &Path) -> Result<PathBuf, String> {
    match explicit {
        None => Ok(generated.to_path_buf()),
        Some(path) if path.is_file() => Ok(path.to_path_buf()),
        Some(_) => Err("requested profile input is missing".to_string()),
    }
}

fn open(path: &Path, gpu: bool, metrics_on: bool) -> PictureViewRust {
    metrics::set_for_this_thread(metrics_on);
    let opened = decode_psd(
        path.to_str().expect("invalid profile input path"),
        pictura_codec::Policy::Preserve,
        gpu,
        &|_, _| {},
    )
    .expect("production decode failed");
    let mut view = PictureViewRust {
        gpu_compute: gpu,
        ..Default::default()
    };
    apply_opened(&mut view, opened);
    assert!(!view.session.read_only(), "read-only profile input");
    view
}

struct Frame {
    pixels: pictura_core::PixelBuffer,
    elapsed: u64,
    composite: Option<u64>,
    backend: Backend,
}

fn edit(view: &mut PictureViewRust, index: usize, opacity: u8, metrics_on: bool) -> Frame {
    reset_refresh_calls();
    reset_last_backend();
    metrics::set_for_this_thread(metrics_on);
    let previous = picture::composites_so_far();
    let started = Instant::now();
    let doc = view.session.doc.as_mut().unwrap();
    assert_eq!(
        pictura_render::set_opacity_paths(doc, &[&index.to_string()], opacity),
        1
    );
    let _ = view.apply_edit("Opacity", Edit::Full);
    view.reset_pyramid();
    // Layered RGB8 documents defer rendering until a consumer asks for pixels.
    let read = metrics_on.then(Instant::now);
    let pixels = picture::picture(view.session.doc.as_ref().unwrap(), view).into_owned();
    let finished = Instant::now();
    let elapsed = finished.duration_since(started).as_nanos() as u64;
    let read_ns = read.map(|time| finished.duration_since(time).as_nanos() as u64);
    assert_eq!(refresh_calls(), 1);
    let (backend, composite) = match (last_backend(), picture::composites_so_far() - previous) {
        (Some(backend), 0) => (backend, metrics::phase_ns("recomposite_full_composite")),
        // picture_region's uncached read uses the CPU region compositor.
        (None, 1) => (Backend::Cpu, read_ns),
        _ => panic!("expected exactly one observed full render"),
    };
    Frame {
        pixels,
        elapsed,
        composite,
        backend,
    }
}

fn warm_region(view: &mut PictureViewRust, index: usize) -> u64 {
    let doc = view.session.doc.as_ref().unwrap();
    let region = doc
        .layers
        .get(index)
        .unwrap()
        .rect
        .intersect(full(doc.width, doc.height))
        .expect("profile region outside canvas");
    let started = Instant::now();
    view.refresh_regions(&[region]);
    // An invalid tile only records damage until a consumer asks for pixels.
    let pixels = picture::picture_region(view.session.doc.as_ref().unwrap(), view, region);
    let elapsed = started.elapsed().as_nanos() as u64;
    assert!(!pixels.data.is_empty());
    elapsed
}

fn undo(view: &mut PictureViewRust, index: usize, original: u8) {
    let PictureViewRust {
        session,
        layer_target,
        ..
    } = view;
    let doc = session.doc.as_mut().unwrap();
    session
        .history
        .undo_live(doc, &mut session.selection, layer_target)
        .expect("undo opacity");
    assert_eq!(doc.layers.get(index).unwrap().opacity, original);
    view.reset_pyramid();
}

fn open_and_edit(path: &Path, metrics_on: bool) -> (PictureViewRust, usize) {
    let mut view = open(path, false, metrics_on);
    let doc = view.session.doc.as_ref().unwrap();
    let index = compatible_target(doc, true).expect("target");
    let original = doc.layers.get(index).unwrap().opacity;
    let alternate = if original == 255 { 128 } else { 255 };
    let frame = edit(&mut view, index, alternate, metrics_on);
    assert!(frame.elapsed > 0);
    assert!(
        frame.pixels.data
            == pictura_render::composite_rgba(view.session.doc.as_ref().unwrap()).data
    );
    (view, index)
}

fn median(values: &[u64]) -> u64 {
    let mut sorted = values.to_vec();
    sorted.sort_unstable();
    sorted[sorted.len() / 2]
}

fn wait_for(mut child: std::process::Child) -> std::process::ExitStatus {
    let started = Instant::now();
    loop {
        if let Some(status) = child.try_wait().expect("poll child") {
            return status;
        }
        if started.elapsed() > Duration::from_secs(300) {
            child.kill().ok();
            panic!("profile child timed out");
        }
        std::thread::sleep(Duration::from_millis(50));
    }
}

fn run_child(
    input: &Path,
    report: &Path,
    local: bool,
    metrics_on: bool,
    reference: Option<&Path>,
) -> std::process::ExitStatus {
    let mut command = Command::new(std::env::current_exe().expect("test binary"));
    command.env_remove("PICTURA_PROFILE_CPU_REFERENCE");
    if let Some(path) = reference {
        command.env("PICTURA_PROFILE_CPU_REFERENCE", path);
    }
    let child = command
        .arg("--exact")
        .arg(CHILD)
        .arg("--ignored")
        .arg("--nocapture")
        .env("PICTURA_COLD_CHILD", "1")
        .env("PICTURA_COLD_INPUT", input)
        .env("PICTURA_PROFILE_REPORT", report)
        .env("PICTURA_COLD_GENERATED", if local { "0" } else { "1" })
        .env("PICTURA_COLD_GPU", "0")
        .stdout(std::process::Stdio::null())
        .stderr(std::process::Stdio::null())
        .env("PICTURA_METRICS", if metrics_on { "1" } else { "0" })
        .env(
            "RAYON_NUM_THREADS",
            std::env::var("RAYON_NUM_THREADS").unwrap_or_else(|_| "4".into()),
        )
        .spawn()
        .expect("spawn profile child");
    wait_for(child)
}

fn run_save_child(input: &Path, output: &Path, metrics_on: bool) -> std::process::ExitStatus {
    std::fs::create_dir_all(output).expect("create save output dir");
    let child = Command::new(std::env::current_exe().expect("test binary"))
        .arg("--exact")
        .arg("cxxqt_object::tests_profiles::cold::profile_save_child")
        .arg("--ignored")
        .arg("--nocapture")
        .env("PICTURA_COLD_CHILD", "1")
        .env("PICTURA_COLD_INPUT", input)
        .env("PICTURA_COLD_OUTPUT_DIR", output)
        .env("PICTURA_METRICS", if metrics_on { "1" } else { "0" })
        .spawn()
        .expect("spawn save child");
    wait_for(child)
}

#[test]
fn first_full_edit_follows_production_open() {
    let dir = temp_dir("sequence");
    let input = dir.join("input.psd");
    write_input(&input, 96, 64);
    let (view, index) = open_and_edit(&input, false);
    assert_eq!(index, 5);
    assert_eq!(
        view.session
            .doc
            .as_ref()
            .unwrap()
            .layers
            .get(index)
            .unwrap()
            .opacity,
        255
    );
    let doc = view.session.doc.as_ref().unwrap();
    let shown = crate::cxxqt_object::picture::picture(doc, &view).into_owned();
    assert!(shown.data == pictura_render::composite_rgba(doc).data);
    std::fs::remove_dir_all(dir).ok();
}

#[test]
fn profile_local_input_errors_are_redacted() {
    let dir = temp_dir("input");
    let generated = dir.join("generated.psd");
    let missing = dir.join("sentinel-name.psd");
    assert_eq!(
        resolve_input(None, &generated).expect("generated fallback"),
        generated
    );
    let error = resolve_input(Some(&missing), &generated).expect_err("missing must fail");
    assert!(!error.contains("sentinel-name"), "redacted: {error}");
    assert!(!error.contains(dir.to_str().unwrap()), "redacted: {error}");

    let mut doc = scene(96, 64);
    for layer in doc.layers.iter_mut() {
        layer.opacity = 255;
    }
    assert!(compatible_target(&doc, false).is_err());
    assert_eq!(compatible_target(&doc, true).unwrap(), 5);
    doc.layers.get_mut(3).unwrap().opacity = 100;
    doc.layers.get_mut(4).unwrap().opacity = 190;
    assert_eq!(compatible_target(&doc, true).unwrap(), 4);
    for layer in doc.layers.iter_mut() {
        layer.visible = false;
    }
    let error = compatible_target(&doc, true).expect_err("no compatible target");
    assert!(!error.is_empty());
    std::fs::remove_dir_all(dir).ok();
}

#[test]
fn profile_metrics_preserve_open_edit_and_saved_samples() {
    let dir = temp_dir("exact");
    let input = dir.join("input.psd");
    write_input(&input, 96, 64);
    check_save(&dir, &input);
    std::fs::remove_dir_all(dir).ok();
}

#[test]
fn opaque_local_profile_is_reversible() {
    let dir = temp_dir("opaque");
    let input = dir.join("sentinel-name.psd");
    let mut doc = scene(96, 64);
    doc.layers.get_mut(5).unwrap().opacity = 255;
    let bytes = pictura_codec::write_psd(&doc).unwrap();
    std::fs::write(&input, &bytes).unwrap();
    let mut view = open(&input, false, false);
    let original = pictura_render::composite_rgba(view.session.doc.as_ref().unwrap());
    let index = compatible_target(view.session.doc.as_ref().unwrap(), true).unwrap();
    let frame = edit(&mut view, index, 128, false);
    assert!(matches!(frame.backend, Backend::Cpu));
    assert!(frame.composite.is_none());
    assert!(frame.pixels.data != original.data);
    let previous = picture::composites_so_far();
    warm_region(&mut view, index);
    assert_eq!(picture::composites_so_far() - previous, 1);
    undo(&mut view, index, 255);
    assert!(picture::picture(view.session.doc.as_ref().unwrap(), &view).data == original.data);
    check_save(&dir, &input);
    let output = dir.join("opaque.report");
    let reference = dir.join("reference.bin");
    std::fs::write(&reference, original.data.as_ref()).unwrap();
    assert!(!run_child(&input, &output, true, false, Some(&reference)).success());
    assert!(!output.exists());
    std::fs::write(&reference, frame.pixels.data.as_ref()).unwrap();
    assert!(run_child(&input, &output, true, true, Some(&reference)).success());
    let report = Report::read(&output).unwrap();
    assert!(report.cohort.input.starts_with("local-"));
    assert_eq!(report.cohort.edit_recipe, "opacity-255-to-128");
    assert!(!report.render().contains("sentinel-name"));
    assert!(report.metrics.contains_key("first_edit_composite"));
    assert!(std::fs::read(&input).unwrap() == bytes);
    std::fs::remove_dir_all(dir).ok();
}

fn check_save(dir: &Path, input: &Path) {
    let off = dir.join("off");
    let on = dir.join("on");
    assert!(run_save_child(input, &off, false).success());
    assert!(run_save_child(input, &on, true).success());
    assert!(
        std::fs::read(off.join("composite.bin")).unwrap()
            == std::fs::read(on.join("composite.bin")).unwrap(),
        "composite is identical with metrics on/off"
    );
    assert!(
        std::fs::read(off.join("saved.psd")).unwrap()
            == std::fs::read(on.join("saved.psd")).unwrap(),
        "saved samples are identical with metrics on/off"
    );
}

#[test]
#[ignore = "profile: cargo test -p pictura_app --lib first_full_edit_profile -- --ignored --nocapture"]
fn first_full_edit_profile() {
    if std::env::var_os("PICTURA_COLD_CHILD").is_some() {
        return;
    }
    let dir = temp_dir("parent");
    let generated = dir.join("generated.psd");

    let explicit = std::env::var_os("PICTURA_PROFILE_PSD").map(PathBuf::from);
    let input = resolve_input(explicit.as_deref(), &generated).expect("profile input");

    if explicit.is_none() {
        write_input(&generated, 1200, 800);
    }
    let reference = std::env::var_os("PICTURA_PROFILE_CPU_REFERENCE").map(PathBuf::from);
    let revision = pictura_testkit::cold_revision();
    let mut first = None;
    for metrics_on in [false, true] {
        for sample in 0..SAMPLES {
            let report = dir.join(format!("{metrics_on}-{sample}.report"));
            let status = run_child(
                &input,
                &report,
                explicit.is_some(),
                metrics_on,
                reference.as_deref(),
            );
            assert!(
                status.success(),
                "unsupported input or profile child failed: {status}"
            );
            let parsed = Report::read(&report).expect("read report");
            assert_eq!(parsed.cohort.metrics, if metrics_on { "on" } else { "off" });
            assert_eq!(
                parsed.metrics.contains_key("first_edit_composite"),
                metrics_on
            );
            assert!(parsed.metrics[PRIMARY] > 0);
            assert_eq!(
                parsed.revision, revision,
                "checkout changed during profiling"
            );
            let mut identity = parsed.cohort.clone();
            identity.metrics.clear();
            let current = (identity, parsed.digests.clone());
            assert!(
                first.get_or_insert_with(|| current.clone()) == &current,
                "workload or output changed across children"
            );
            eprint!("{}", parsed.render());
        }
    }
    std::fs::remove_dir_all(dir).ok();
}

#[test]
#[ignore = "profile child: launched by first_full_edit_profile"]
fn first_full_edit_child() {
    if std::env::var_os("PICTURA_COLD_CHILD").is_none() {
        return;
    }
    let input = PathBuf::from(std::env::var_os("PICTURA_COLD_INPUT").expect("PICTURA_COLD_INPUT"));
    let output =
        PathBuf::from(std::env::var_os("PICTURA_PROFILE_REPORT").expect("PICTURA_PROFILE_REPORT"));
    let gpu = std::env::var("PICTURA_COLD_GPU").as_deref() == Ok("1");
    let metrics_on = std::env::var("PICTURA_METRICS").as_deref() == Ok("1");

    let local = std::env::var("PICTURA_COLD_GENERATED").as_deref() != Ok("1");
    let started = Instant::now();
    let mut view = open(&input, gpu, metrics_on);
    let opening = started.elapsed().as_nanos() as u64;
    let doc = view.session.doc.as_ref().unwrap();
    let opening_composite = if doc.composite_is_authoritative() {
        metrics::phase_ns("opening_composite")
    } else {
        None
    };
    let index = compatible_target(doc, local).expect("target");
    let original = doc.layers.get(index).unwrap().opacity;
    let alternate = if original == 255 { 128 } else { 255 };
    let first = edit(&mut view, index, alternate, metrics_on);
    let mut repeated = Vec::new();
    for iteration in 0..3 {
        undo(&mut view, index, original);
        if iteration == 0 {
            let before = picture::picture(view.session.doc.as_ref().unwrap(), &view);
            assert!(
                before.data != first.pixels.data,
                "profile edit has no visible effect"
            );
        }
        let next = edit(&mut view, index, alternate, metrics_on);
        assert!(
            next.pixels.data == first.pixels.data,
            "repeated edit differs"
        );
        repeated.push(next.elapsed);
    }

    let regions = [(); 3].map(|()| warm_region(&mut view, index));

    if let Some(reference) = std::env::var_os("PICTURA_PROFILE_CPU_REFERENCE") {
        assert!(!gpu, "CPU reference requires forced CPU");
        let expected = std::fs::read(reference).expect("missing CPU reference");
        assert!(
            first.pixels.data.as_ref() == expected.as_slice(),
            "CPU reference mismatch"
        );
    }
    let kind = if local { "local" } else { "generated-app-v1" };
    let id =
        pictura_testkit::cold_input_id(kind, std::fs::File::open(input).expect("profile input"));
    let mut report = Report::new(Cohort::observed(
        "application",
        id,
        format!("opacity-{original}-to-{alternate}"),
        pictura_testkit::COLD_BUILD,
        gpu,
        first.backend,
        metrics_on,
    ));
    report.revision = pictura_testkit::cold_revision();
    report.set_metric(PRIMARY, opening.saturating_add(first.elapsed));
    report.set_metric("opening", opening);
    report.set_metric("first_edit", first.elapsed);
    if let Some(ns) = opening_composite {
        report.set_metric("opening_composite", ns);
    }
    if let Some(ns) = first.composite {
        report.set_metric("first_edit_composite", ns);
    }
    report.set_metric(REPEATED_FULL, median(&repeated));
    report.set_metric(REGION, median(&regions));
    report.set_digest(
        "output",
        format!(
            "{:016x}",
            pictura_testkit::hash_bytes(first.pixels.data.as_ref())
        ),
    );
    assert!(
        report.write(&output).is_ok(),
        "could not write profile report"
    );
}

#[test]
#[ignore = "profile child: launched by profile_metrics_preserve_open_edit_and_saved_samples"]
fn profile_save_child() {
    if std::env::var_os("PICTURA_COLD_CHILD").is_none() {
        return;
    }
    let input = PathBuf::from(std::env::var_os("PICTURA_COLD_INPUT").expect("PICTURA_COLD_INPUT"));
    let output = PathBuf::from(
        std::env::var_os("PICTURA_COLD_OUTPUT_DIR").expect("PICTURA_COLD_OUTPUT_DIR"),
    );
    let metrics_on = std::env::var("PICTURA_METRICS").as_deref() == Ok("1");
    let (view, _) = open_and_edit(&input, metrics_on);
    let doc = view.session.doc.as_ref().unwrap();
    let composite = crate::cxxqt_object::picture::picture(doc, &view)
        .data
        .to_vec();
    let saved = pictura_codec::write_psd(&pictura_render::save_view(doc)).expect("save");
    let reopened = pictura_codec::read_psd(&saved).expect("decode saved document");
    assert!(pictura_render::composite_rgba(&reopened).data.as_ref() == composite.as_slice());
    std::fs::write(output.join("composite.bin"), composite).expect("write composite");
    std::fs::write(output.join("saved.psd"), saved).expect("write saved");
}

#[test]
fn first_full_edit_child_failure_is_reported() {
    let dir = temp_dir("failure");
    let missing = dir.join("missing.psd");
    let report = dir.join("failure.report");
    let status = run_child(&missing, &report, true, false, None);
    assert!(!status.success(), "a missing input must fail the child");
    let mut doc = scene(96, 64);
    for layer in doc.layers.iter_mut() {
        layer.visible = false;
    }
    std::fs::write(&missing, pictura_codec::write_psd(&doc).unwrap()).unwrap();
    assert!(!run_child(&missing, &report, true, false, None).success());
    let mut invisible = Document::new(96, 64, ColorMode::Rgb, BitDepth::Eight);
    invisible.layers = LayerStack::from_layers(vec![
        pixel_layer("floor", 96, 64, (0, 0, 0)),
        pixel_layer("identical", 96, 64, (0, 0, 0)),
    ]);
    std::fs::write(&missing, pictura_codec::write_psd(&invisible).unwrap()).unwrap();
    assert!(!run_child(&missing, &report, true, false, None).success());
    assert!(!report.exists());
    std::fs::remove_dir_all(dir).ok();
}
