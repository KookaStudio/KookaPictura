use super::super::store::StoreKind;
use super::super::tests::{crs_packet, fixture_dng, stores, temp_dir, write};
use super::{bounded_preview, decode_for_processor, load_bounded_processor_raw};
use pictura_codec::ImageBudget;

#[test]
fn raw_sources_use_individual_settings_or_reuse_first() {
    let dir = temp_dir();
    let a = crs_packet(r#"crs:Exposure2012="+0.50""#);
    let b = crs_packet(r#"crs:Exposure2012="-0.50""#);
    let first = write(&dir, "first.dng", &fixture_dng(16, 12, true, Some(&a)));
    let second = write(&dir, "second.dng", &fixture_dng(16, 12, true, Some(&b)));
    let stores = stores(&dir, StoreKind::Sidecar);
    let budget = ImageBudget::default();
    let (_, first_settings) =
        decode_for_processor(first.to_str().unwrap(), &budget, &stores, None).unwrap();
    let (_, second_settings) =
        decode_for_processor(second.to_str().unwrap(), &budget, &stores, None).unwrap();
    assert_eq!(first_settings.basic.exposure, Some(0.5));
    assert_eq!(second_settings.basic.exposure, Some(-0.5));
    let (_, reused) = decode_for_processor(
        second.to_str().unwrap(),
        &budget,
        &stores,
        Some(&first_settings),
    )
    .unwrap();
    assert_eq!(reused, first_settings);
    assert!(!first.with_extension("xmp").exists());
    assert!(!second.with_extension("xmp").exists());
}

#[test]
fn raw_source_reports_unsupported_record_without_writing() {
    let dir = temp_dir();
    let packet = crs_packet(r#"crs:LensBlurAmount="20""#);
    let path = write(
        &dir,
        "source.dng",
        &fixture_dng(16, 12, true, Some(&packet)),
    );
    let stores = stores(&dir, StoreKind::Sidecar);
    let error = decode_for_processor(
        path.to_str().unwrap(),
        &ImageBudget::default(),
        &stores,
        None,
    )
    .expect_err("unsupported setting");
    assert!(error.contains("LensBlurAmount"));
    assert!(!path.with_extension("xmp").exists());
}

#[test]
fn bounded_raw_source_develops_embedded_settings() {
    let dir = temp_dir();
    let packet = crs_packet(r#"crs:Exposure2012="+0.50""#);
    let path = write(
        &dir,
        "bounded.dng",
        &fixture_dng(16, 12, true, Some(&packet)),
    );
    let source = load_bounded_processor_raw(path.to_str().unwrap(), 1, None).unwrap();
    assert_eq!(source.settings.basic.exposure, Some(0.5));
    assert_eq!(
        pictura_render::document_bit_depth(&source.document),
        pictura_core::BitDepth::Sixteen
    );
    assert!(!path.with_extension("xmp").exists());
}

#[test]
fn bounded_raw_refuses_memory_before_decode() {
    use pictura_core::memory::{set_host_for_test, Governor, HostPaths, HostReading};
    use std::cell::Cell;

    let dir = temp_dir();
    let path = write(&dir, "bounded-memory.dng", &fixture_dng(16, 12, true, None));
    let governor = Governor::new(HostPaths::default());
    let decoder_entered = Cell::new(false);
    set_host_for_test(Some(HostReading {
        total: Some(768 * 1024 * 1024),
        available: Some(768 * 1024 * 1024),
        rss: Some(0),
        ..HostReading::default()
    }));
    let result = super::admit_and_decode(&governor, path.to_str().unwrap(), 1, &|_, _| {
        decoder_entered.set(true);
    });
    set_host_for_test(None);
    let error = match result {
        Err(error) => error,
        Ok(_) => panic!("test memory ceiling should refuse the Raw decode"),
    };
    assert!(error.contains("Image Processor Raw decode"), "{error}");
    assert!(!decoder_entered.get());
    assert_eq!(governor.reserved(), 0);
    assert_eq!(
        std::fs::read(path).unwrap(),
        fixture_dng(16, 12, true, None)
    );
}

#[test]
fn bounded_raw_runs_through_jpeg_and_psd_outputs() {
    let dir = temp_dir();
    let input = dir.join("in");
    let output = dir.join("out");
    std::fs::create_dir(&input).unwrap();
    std::fs::create_dir(&output).unwrap();
    let packet = crs_packet(r#"crs:Exposure2012="+0.50""#);
    let raw = write(
        &input,
        "sample.dng",
        &fixture_dng(16, 12, true, Some(&packet)),
    );
    let mut settings = pictura_script::image_processor::model::ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    settings.psd.enabled = true;
    settings.maximize_compatibility = true;
    let result = crate::cxxqt_object::helpers::image_processor_job::run_folder(
        &input,
        &output,
        &settings,
        &std::sync::atomic::AtomicBool::new(false),
        1,
        None,
        None,
        None,
    )
    .unwrap();
    assert_eq!(result.outputs.len(), 2);
    let psd = std::fs::read(output.join("PSD/sample.psd")).unwrap();
    let doc = pictura_codec::read_psd(&psd).unwrap();
    assert_eq!(
        pictura_render::document_bit_depth(&doc),
        pictura_core::BitDepth::Sixteen
    );
    let jpeg = std::fs::read(output.join("JPEG/sample.jpg")).unwrap();
    let probe = pictura_codec::probe_image(&jpeg, ImageBudget::default()).unwrap();
    assert_eq!(probe.bit_depth, 8);
    assert!(!raw.with_extension("xmp").exists());
}

#[test]
fn bounded_preview_keeps_seed_and_rejects_bad_record() {
    let dir = temp_dir();
    let good = crs_packet(r#"crs:Exposure2012="+0.50""#);
    let path = write(&dir, "preview.dng", &fixture_dng(16, 12, true, Some(&good)));
    let pending = bounded_preview(path.to_str().unwrap(), 1).unwrap();
    assert_eq!(pending.seed.basic.exposure, Some(0.5));
    drop(pending);
    let bad = crs_packet(r#"crs:LensBlurAmount="20""#);
    let path = write(
        &dir,
        "bad-preview.dng",
        &fixture_dng(16, 12, true, Some(&bad)),
    );
    assert!(
        matches!(bounded_preview(path.to_str().unwrap(), 1), Err(error) if error.contains("LensBlurAmount"))
    );
}

#[test]
fn reused_settings_do_not_hide_unsupported_source_record() {
    let dir = temp_dir();
    let bad = crs_packet(r#"crs:LensBlurAmount="20""#);
    let path = write(
        &dir,
        "unsupported.dng",
        &fixture_dng(16, 12, true, Some(&bad)),
    );
    let stores = stores(&dir, StoreKind::Sidecar);
    let reused = pictura_core::PicturaRawSettings::default();
    let failure = decode_for_processor(
        path.to_str().unwrap(),
        &ImageBudget::default(),
        &stores,
        Some(&reused),
    )
    .unwrap_err();
    assert!(failure.contains("LensBlurAmount"));
}

#[test]
fn worker_reuses_first_raw_settings_without_mutating_sources() {
    let dir = temp_dir();
    let input = dir.join("in");
    let output = dir.join("out");
    std::fs::create_dir(&input).unwrap();
    std::fs::create_dir(&output).unwrap();
    let a = crs_packet(r#"crs:Exposure2012="+0.50""#);
    let b = crs_packet(r#"crs:Exposure2012="-0.50""#);
    let first = write(&input, "a.dng", &fixture_dng(16, 12, true, Some(&a)));
    let second = write(&input, "b.dng", &fixture_dng(16, 12, true, Some(&b)));
    let mut accepted = pictura_core::PicturaRawSettings::default();
    accepted.basic.exposure = Some(0.75);
    let mut settings = pictura_script::image_processor::model::ImageProcessorSettings::default();
    settings.psd.enabled = true;
    settings.maximize_compatibility = true;
    let result = crate::cxxqt_object::helpers::image_processor_job::run_folder(
        &input,
        &output,
        &settings,
        &std::sync::atomic::AtomicBool::new(false),
        1,
        Some(&accepted),
        None,
        None,
    )
    .unwrap();
    assert_eq!(result.outputs.len(), 2);
    let a = pictura_codec::read_psd(&std::fs::read(output.join("PSD/a.psd")).unwrap()).unwrap();
    let b = pictura_codec::read_psd(&std::fs::read(output.join("PSD/b.psd")).unwrap()).unwrap();
    assert_eq!(a.composite.buffer(), b.composite.buffer());
    assert!(!first.with_extension("xmp").exists());
    assert!(!second.with_extension("xmp").exists());
}

#[test]
fn raw_store_preference_selects_record_without_modifying_either() {
    let dir = temp_dir();
    let raw = fixture_dng(16, 12, true, None);
    let path = write(&dir, "photo.dng", &raw);
    let sidecar = crs_packet(r#"crs:Exposure2012="+0.50""#);
    let database = crs_packet(r#"crs:Exposure2012="-0.50""#);
    let sidecar_path = path.with_extension("xmp");
    std::fs::write(&sidecar_path, &sidecar).unwrap();
    let database_dir = dir.join("db");
    std::fs::create_dir(&database_dir).unwrap();
    let database_path = database_dir.join(format!("{}.xmp", pictura_codec::raw_settings_key(&raw)));
    std::fs::write(&database_path, &database).unwrap();
    for (preference, expected) in [(StoreKind::Sidecar, 0.5), (StoreKind::Database, -0.5)] {
        let (_, settings) = decode_for_processor(
            path.to_str().unwrap(),
            &ImageBudget::default(),
            &stores(&dir, preference),
            None,
        )
        .unwrap();
        assert_eq!(settings.basic.exposure, Some(expected));
    }
    assert_eq!(std::fs::read_to_string(sidecar_path).unwrap(), sidecar);
    assert_eq!(std::fs::read_to_string(database_path).unwrap(), database);
}

#[test]
fn first_profile_refuses_untagged_ordinary_input_and_continues() {
    let dir = temp_dir();
    let input = dir.join("in");
    let output = dir.join("out");
    std::fs::create_dir(&input).unwrap();
    std::fs::create_dir(&output).unwrap();
    let raw = write(&input, "a.dng", &fixture_dng(16, 12, true, None));
    let jpeg = crate::cxxqt_object::pdf_export::ffi::encode_jpeg(&[120, 80, 40], 1, 1, 3, 95);
    std::fs::write(input.join("z.jpg"), jpeg).unwrap();
    let mut settings = pictura_script::image_processor::model::ImageProcessorSettings::default();
    settings.psd.enabled = true;
    let accepted = pictura_core::PicturaRawSettings::default();
    let profile = pictura_codec::Profile::adobe_rgb();
    let result = crate::cxxqt_object::helpers::image_processor_job::run_folder(
        &input,
        &output,
        &settings,
        &std::sync::atomic::AtomicBool::new(false),
        1,
        Some(&accepted),
        Some(&profile),
        None,
    )
    .unwrap();
    assert_eq!(result.outputs.len(), 1);
    assert!(result
        .warnings
        .iter()
        .any(|message| message.contains("z.jpg") && message.contains("profile")));
    assert!(!raw.with_extension("xmp").exists());
}

#[test]
fn worker_develops_each_raw_with_its_own_stored_exposure() {
    let dir = temp_dir();
    let input = dir.join("in");
    let output = dir.join("out");
    std::fs::create_dir(&input).unwrap();
    std::fs::create_dir(&output).unwrap();
    let a = crs_packet(r#"crs:Exposure2012="+1.50""#);
    let b = crs_packet(r#"crs:Exposure2012="-1.50""#);
    let first = write(&input, "a.dng", &fixture_dng(16, 12, true, Some(&a)));
    let second = write(&input, "b.dng", &fixture_dng(16, 12, true, Some(&b)));
    let mut settings = pictura_script::image_processor::model::ImageProcessorSettings::default();
    settings.psd.enabled = true;
    settings.maximize_compatibility = true;
    let report = crate::cxxqt_object::helpers::image_processor_job::run_folder(
        &input,
        &output,
        &settings,
        &std::sync::atomic::AtomicBool::new(false),
        1,
        None,
        None,
        None,
    )
    .unwrap();
    assert_eq!(report.outputs.len(), 2);
    let a = pictura_codec::read_psd(&std::fs::read(output.join("PSD/a.psd")).unwrap()).unwrap();
    let b = pictura_codec::read_psd(&std::fs::read(output.join("PSD/b.psd")).unwrap()).unwrap();
    assert_ne!(a.composite.buffer(), b.composite.buffer());
    assert!(!first.with_extension("xmp").exists());
    assert!(!second.with_extension("xmp").exists());
}

#[test]
fn worker_reports_malformed_raw_setting_and_processes_valid_metadata() {
    let dir = temp_dir();
    let input = dir.join("in");
    let output = dir.join("out");
    std::fs::create_dir(&input).unwrap();
    std::fs::create_dir(&output).unwrap();
    let bad = crs_packet(r#"crs:Exposure2012="invalid""#);
    let good = crs_packet(
        r#"xmlns:custom="urn:other" custom:rating="x" crs:Version="7.0" crs:HasSettings="True" crs:Exposure2012="+0.50""#,
    );
    write(&input, "a.dng", &fixture_dng(16, 12, true, Some(&bad)));
    write(&input, "b.dng", &fixture_dng(16, 12, true, Some(&good)));
    let mut settings = pictura_script::image_processor::model::ImageProcessorSettings::default();
    settings.psd.enabled = true;
    settings.maximize_compatibility = true;
    let report = crate::cxxqt_object::helpers::image_processor_job::run_folder(
        &input,
        &output,
        &settings,
        &std::sync::atomic::AtomicBool::new(false),
        1,
        None,
        None,
        None,
    )
    .unwrap();
    assert_eq!(report.outputs.len(), 1);
    assert!(report
        .warnings
        .iter()
        .any(|message| message.contains("a.dng") && message.contains("Exposure2012")));
    assert!(output.join("PSD/b.psd").is_file());
    assert!(!output.join("PSD/a.psd").exists());
}
