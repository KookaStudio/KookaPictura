use super::run_folder;
use pictura_script::image_processor::model::ImageProcessorSettings;
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};

static NEXT: AtomicU64 = AtomicU64::new(0);

#[test]
fn jpeg_folder_runs_selected_formats_sequentially() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-job-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    let input = root.join("in");
    let output = root.join("out");
    std::fs::create_dir_all(&input).unwrap();
    std::fs::create_dir_all(&output).unwrap();
    let jpeg =
        super::super::super::pdf_export::ffi::encode_jpeg(&[255, 0, 0, 0, 255, 0], 2, 1, 3, 95);
    std::fs::write(input.join("photo.jpg"), jpeg).unwrap();
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    settings.psd.enabled = true;
    settings.tiff.enabled = true;
    let written = run_folder(
        &input,
        &output,
        &settings,
        &AtomicBool::new(false),
        0,
        None,
        None,
        None,
    )
    .unwrap();
    assert_eq!(written.outputs.len(), 3);
    for path in written.outputs {
        assert!(path.is_file());
    }
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn jpeg_folder_does_not_start_if_cancelled() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-cancel-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    std::fs::create_dir(&root).unwrap();
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    assert!(run_folder(
        &root,
        &root,
        &settings,
        &AtomicBool::new(true),
        0,
        None,
        None,
        None
    )
    .is_err());
    assert_eq!(std::fs::read_dir(&root).unwrap().count(), 0);
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn mixed_folder_reports_unsupported_inputs_while_processing_jpeg() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-mixed-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    let input = root.join("in");
    let output = root.join("out");
    std::fs::create_dir_all(&input).unwrap();
    std::fs::create_dir_all(&output).unwrap();
    let jpeg = super::super::super::pdf_export::ffi::encode_jpeg(&[255, 0, 0], 1, 1, 3, 95);
    std::fs::write(input.join("photo.jpg"), jpeg).unwrap();
    std::fs::write(input.join("other.bmp"), b"raw").unwrap();
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    let report = run_folder(
        &input,
        &output,
        &settings,
        &AtomicBool::new(false),
        0,
        None,
        None,
        None,
    )
    .unwrap();
    assert_eq!(report.outputs.len(), 1);
    assert!(report
        .warnings
        .iter()
        .any(|text| text.contains("other.bmp")));
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn jpeg_folder_rejects_more_than_256_eligible_inputs() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-limit-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    std::fs::create_dir(&root).unwrap();
    for index in 0..257 {
        std::fs::write(root.join(format!("{index}.jpg")), b"x").unwrap();
    }
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    let result = run_folder(
        &root,
        &root,
        &settings,
        &AtomicBool::new(false),
        0,
        None,
        None,
        None,
    );
    assert!(matches!(result, Err(error) if error.message.contains("256")));
    assert!(!root.join("JPEG").exists());
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn failure_names_input_and_retains_prior_outputs_and_warnings() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-fail-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    let input = root.join("in");
    let output = root.join("out");
    std::fs::create_dir_all(&input).unwrap();
    std::fs::create_dir_all(&output).unwrap();
    let jpeg = super::super::super::pdf_export::ffi::encode_jpeg(&[255, 0, 0], 1, 1, 3, 95);
    std::fs::write(input.join("a.jpg"), jpeg).unwrap();
    std::fs::write(input.join("z.jpg"), b"corrupt").unwrap();
    std::fs::write(input.join("other.bmp"), b"raw").unwrap();
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    let report = run_folder(
        &input,
        &output,
        &settings,
        &AtomicBool::new(false),
        0,
        None,
        None,
        None,
    )
    .unwrap();
    assert!(report.warnings.iter().any(|text| text.contains("z.jpg")));
    assert_eq!(report.outputs.len(), 1);
    assert!(report.outputs[0].is_file());
    assert!(report
        .warnings
        .iter()
        .any(|text| text.contains("other.bmp")));
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn mixed_jpeg_and_psd_folder_writes_both() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-psd-job-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    let input = root.join("in");
    let output = root.join("out");
    std::fs::create_dir_all(&input).unwrap();
    std::fs::create_dir_all(&output).unwrap();
    let jpeg = super::super::super::pdf_export::ffi::encode_jpeg(&[255, 0, 0], 1, 1, 3, 95);
    std::fs::write(input.join("photo.jpg"), jpeg).unwrap();
    let doc = pictura_core::Document::from_rgba("source", 2, 1, &[120; 8]);
    std::fs::write(
        input.join("layers.psd"),
        pictura_codec::write_psd(&doc).unwrap(),
    )
    .unwrap();
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    settings.psd.enabled = true;
    settings.tiff.enabled = true;
    let report = run_folder(
        &input,
        &output,
        &settings,
        &AtomicBool::new(false),
        0,
        None,
        None,
        None,
    )
    .unwrap();
    assert_eq!(report.outputs.len(), 6);
    for folder in ["JPEG", "PSD", "TIFF"] {
        assert!(output
            .join(folder)
            .join(format!(
                "photo.{}",
                if folder == "JPEG" {
                    "jpg"
                } else if folder == "PSD" {
                    "psd"
                } else {
                    "tif"
                }
            ))
            .is_file());
        assert!(output
            .join(folder)
            .join(format!(
                "layers.{}",
                if folder == "JPEG" {
                    "jpg"
                } else if folder == "PSD" {
                    "psd"
                } else {
                    "tif"
                }
            ))
            .is_file());
    }
    assert!(report.warnings.is_empty());
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn unsupported_raw_before_jpeg_is_reported_and_processing_continues() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-raw-first-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    let input = root.join("in");
    let output = root.join("out");
    std::fs::create_dir_all(&input).unwrap();
    std::fs::create_dir_all(&output).unwrap();
    std::fs::write(input.join("a.dng"), b"unsupported raw").unwrap();
    let jpeg = super::super::super::pdf_export::ffi::encode_jpeg(&[255, 0, 0], 1, 1, 3, 95);
    std::fs::write(input.join("z.jpg"), jpeg).unwrap();
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    let report = run_folder(
        &input,
        &output,
        &settings,
        &AtomicBool::new(false),
        0,
        None,
        None,
        None,
    )
    .unwrap();
    assert_eq!(report.outputs.len(), 1);
    assert!(report
        .warnings
        .iter()
        .any(|warning| warning.contains("a.dng")));
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn raw_candidates_follow_worker_order_and_ignore_non_raw() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-raw-paths-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    std::fs::create_dir(&root).unwrap();
    for name in ["b.dng", "A.NEF", "photo.jpg", ".hidden.dng"] {
        std::fs::write(root.join(name), b"x").unwrap();
    }
    let paths = super::raw_paths(&root).unwrap();
    assert_eq!(paths, vec![root.join("A.NEF"), root.join("b.dng")]);
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn action_rotates_scratch_before_outputs_without_changing_source() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-action-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    let input = root.join("in");
    let output = root.join("out");
    std::fs::create_dir_all(&input).unwrap();
    std::fs::create_dir_all(&output).unwrap();
    let jpeg =
        super::super::super::pdf_export::ffi::encode_jpeg(&[255, 0, 0, 0, 255, 0], 2, 1, 3, 95);
    let input_path = input.join("source.jpg");
    std::fs::write(&input_path, &jpeg).unwrap();
    let mut set = pictura_script::ActionSet::new("Test");
    let mut action = pictura_script::Action::new("Rotate");
    action.steps.push(pictura_script::ActionStep::command(
        "image.rotate90cw",
        pictura_script::CommandParams::new(),
    ));
    set.actions.push(action);
    let library = pictura_script::ActionLibrary::from_sets(vec![set]);
    let action =
        pictura_script::image_processor::processor_action_library(&library, "Test", "Rotate")
            .unwrap();
    let mut settings = ImageProcessorSettings::default();
    settings.psd.enabled = true;
    settings.maximize_compatibility = true;
    let report = run_folder(
        &input,
        &output,
        &settings,
        &AtomicBool::new(false),
        0,
        None,
        None,
        Some(&action),
    )
    .unwrap();
    assert_eq!(report.outputs.len(), 1);
    let result = pictura_codec::read_psd(&std::fs::read(&report.outputs[0]).unwrap()).unwrap();
    assert_eq!((result.width, result.height), (1, 2));
    assert_eq!(std::fs::read(input_path).unwrap(), jpeg);
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn retained_cmyk_and_lab_psd_refuse_jpeg_before_any_output() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-mode-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    std::fs::create_dir(&root).unwrap();
    for (index, mode) in [pictura_core::ColorMode::Cmyk, pictura_core::ColorMode::Lab]
        .into_iter()
        .enumerate()
    {
        let input = root.join(format!("in{index}"));
        let output = root.join(format!("out{index}"));
        std::fs::create_dir(&input).unwrap();
        std::fs::create_dir(&output).unwrap();
        let mut source = pictura_core::Document::from_rgba("source", 2, 1, &[120; 8]);
        pictura_render::convert_mode(&mut source, mode).unwrap();
        let bytes = pictura_codec::write_psd(&pictura_render::save_view(&source)).unwrap();
        let reopened =
            pictura_codec::read_psd_with(&bytes, pictura_codec::Policy::Preserve).unwrap();
        assert_eq!(pictura_render::document_color_mode(&reopened), mode);
        std::fs::write(input.join("retained.psd"), bytes).unwrap();
        let mut settings = ImageProcessorSettings::default();
        settings.jpeg.enabled = true;
        settings.psd.enabled = true;
        let failure = run_folder(
            &input,
            &output,
            &settings,
            &AtomicBool::new(false),
            0,
            None,
            None,
            None,
        )
        .unwrap_err();
        assert!(failure.report.outputs.is_empty());
        assert!(failure
            .report
            .warnings
            .iter()
            .any(|message| message.contains("retained.psd")));
        assert!(!output.join("PSD/retained.psd").exists());
    }
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn first_profile_applies_without_raw_and_rejects_untagged_input() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-first-profile-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    let input = root.join("in");
    let output = root.join("out");
    std::fs::create_dir_all(&input).unwrap();
    std::fs::create_dir_all(&output).unwrap();
    let jpeg = super::super::super::pdf_export::ffi::encode_jpeg(&[120, 80, 40], 1, 1, 3, 95);
    let metadata = pictura_codec::RasterMetadata {
        icc: Some(pictura_codec::Profile::srgb().to_icc()),
        ..Default::default()
    };
    let tagged = pictura_codec::embed_raster_metadata(&jpeg, "jpeg", &metadata).unwrap();
    std::fs::write(input.join("tagged.jpg"), tagged).unwrap();
    std::fs::write(input.join("untagged.jpg"), jpeg).unwrap();
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    settings.include_icc = true;
    let profile = pictura_codec::Profile::adobe_rgb();
    let report = run_folder(
        &input,
        &output,
        &settings,
        &AtomicBool::new(false),
        0,
        None,
        Some(&profile),
        None,
    )
    .unwrap();
    assert_eq!(report.outputs.len(), 1);
    assert!(report
        .warnings
        .iter()
        .any(|message| message.contains("untagged.jpg") && message.contains("profile")));
    let bytes = std::fs::read(&report.outputs[0]).unwrap();
    assert_eq!(
        pictura_codec::probe_jpeg_profile(&bytes)
            .embedded
            .as_deref(),
        Some(profile.to_icc().as_slice())
    );
    std::fs::remove_dir_all(root).unwrap();
}

#[cfg(unix)]
#[test]
fn worker_refuses_symlinked_format_directory() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-symlink-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    let input = root.join("in");
    let output = root.join("out");
    let outside = root.join("outside");
    std::fs::create_dir_all(&input).unwrap();
    std::fs::create_dir(&output).unwrap();
    std::fs::create_dir(&outside).unwrap();
    std::os::unix::fs::symlink(&outside, output.join("JPEG")).unwrap();
    let jpeg = super::super::super::pdf_export::ffi::encode_jpeg(&[120, 80, 40], 1, 1, 3, 95);
    std::fs::write(input.join("photo.jpg"), jpeg).unwrap();
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    let failure = run_folder(
        &input,
        &output,
        &settings,
        &AtomicBool::new(false),
        0,
        None,
        None,
        None,
    )
    .unwrap_err();
    assert!(failure.report.outputs.is_empty());
    assert_eq!(std::fs::read_dir(&outside).unwrap().count(), 0);
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn same_stem_sources_preserve_existing_output_and_get_unique_names() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-collision-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    let input = root.join("in");
    let output = root.join("out");
    std::fs::create_dir_all(&input).unwrap();
    std::fs::create_dir_all(output.join("JPEG")).unwrap();
    let jpeg = super::super::super::pdf_export::ffi::encode_jpeg(&[120, 80, 40], 1, 1, 3, 95);
    std::fs::write(input.join("same.jpg"), jpeg).unwrap();
    let doc = pictura_core::Document::from_rgba("same", 1, 1, &[120, 80, 40, 255]);
    std::fs::write(
        input.join("same.psd"),
        pictura_codec::write_psd(&doc).unwrap(),
    )
    .unwrap();
    std::fs::write(output.join("JPEG/same.jpg"), b"existing").unwrap();
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    let report = run_folder(
        &input,
        &output,
        &settings,
        &AtomicBool::new(false),
        0,
        None,
        None,
        None,
    )
    .unwrap();
    assert_eq!(report.outputs.len(), 2);
    assert_eq!(
        std::fs::read(output.join("JPEG/same.jpg")).unwrap(),
        b"existing"
    );
    assert!(output.join("JPEG/same 2.jpg").is_file());
    assert!(output.join("JPEG/same 3.jpg").is_file());
    std::fs::remove_dir_all(root).unwrap();
}

#[test]
fn cancellation_during_second_input_keeps_first_and_no_partial_second() {
    let root = std::env::temp_dir().join(format!(
        "pictura-ip-later-cancel-{}-{}",
        std::process::id(),
        NEXT.fetch_add(1, Ordering::Relaxed)
    ));
    let input = root.join("in");
    let output = root.join("out");
    std::fs::create_dir_all(&input).unwrap();
    std::fs::create_dir(&output).unwrap();
    let jpeg = super::super::super::pdf_export::ffi::encode_jpeg(&[120, 80, 40], 1, 1, 3, 95);
    std::fs::write(input.join("a.jpg"), &jpeg).unwrap();
    std::fs::write(input.join("b.jpg"), &jpeg).unwrap();
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    let cancelled = AtomicBool::new(false);
    super::super::image_processor_write::CANCEL_AFTER_ENCODE.with(|count| count.set(2));
    let failure =
        run_folder(&input, &output, &settings, &cancelled, 0, None, None, None).unwrap_err();
    super::super::image_processor_write::CANCEL_AFTER_ENCODE.with(|count| count.set(0));
    assert_eq!(failure.report.outputs.len(), 1);
    assert!(output.join("JPEG/a.jpg").is_file());
    assert!(!output.join("JPEG/b.jpg").exists());
    assert_eq!(std::fs::read_dir(output.join("JPEG")).unwrap().count(), 1);
    std::fs::remove_dir_all(root).unwrap();
}
