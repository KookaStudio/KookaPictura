use super::imp::{preview_rgba, save_settings};
use super::rendered::Export;
use super::save_dng::DngOutcome;
use super::store::StoreKind;
use super::tests::{fixture_dng, pending_with, stores, temp_dir, write};
use super::workflow::Workflow;
use super::{raw_has_saved_edits, raw_preset_from_xmp, raw_preset_to_xmp};
use cxx_qt_lib::QString;
use pictura_codec::{document_resolution, DevelopedRgb, ImageBudget};
use pictura_color::{convert_space_16, Intent, Profile};
use pictura_core::{BitDepth, PicturaRawSettings};
use serde_json::json;
use std::cell::Cell;

fn options(changes: serde_json::Value) -> Option<Workflow> {
    let mut json = json!({"profile":"sRGB","depth":16,"width":0,"height":0,"ppi":0,"target":0,"amount":2,"enhance":false});
    for (key, value) in changes.as_object().unwrap() {
        json[key] = value.clone();
    }
    Workflow::parse(&json.to_string(), ImageBudget::default())
}

#[test]
fn raw_workflow_native_output() {
    let dir = temp_dir();
    let srgb = Profile::srgb();
    let icc = Profile::adobe_rgb().to_icc();
    let rgb = Profile::from_icc(&icc).unwrap();
    let path = write(&dir, "rgb.icc", &icc);
    let chart = DevelopedRgb {
        width: 3,
        height: 1,
        rgb: vec![
            11101, 21502, 31903, 32201, 42602, 53003, 32201, 42602, 53003,
        ],
    };
    let original = Workflow::default()
        .document("chart", chart.clone(), Some(180.0), false)
        .unwrap();
    let printed = options(json!({"ppi":300}))
        .unwrap()
        .document("chart", chart.clone(), Some(180.0), false)
        .unwrap();
    assert_eq!(document_resolution(&original).unwrap().ppi, 180.0);
    assert_eq!(document_resolution(&printed).unwrap().ppi, 300.0);
    assert_eq!((printed.width, printed.height), (3, 1));
    let samples =
        |doc: &pictura_core::Document| doc.source.planes().as_ref().unwrap().samples.to_u16();
    assert_eq!(samples(&original), samples(&printed));
    let converted = options(json!({"profile":path}))
        .unwrap()
        .document("chart", chart.clone(), None, false)
        .unwrap();
    assert_eq!(converted.document_bit_depth(), BitDepth::Sixteen);
    assert_eq!(
        converted.source.working_profile().as_deref(),
        Some(icc.as_slice())
    );
    let reference =
        convert_space_16(&srgb, &rgb, &chart.rgb, Intent::RelativeColorimetric, true).unwrap();
    let planar = samples(&converted);
    assert_ne!(planar, samples(&original));
    for (i, sample) in reference.iter().enumerate() {
        assert!(planar[i % 3 * 3 + i / 3].abs_diff(*sample) <= 2);
    }
    let resized = options(json!({"width":6,"height":2,"depth":8,"profile":path}))
        .unwrap()
        .document("chart", chart.clone(), None, false)
        .unwrap();
    assert_eq!(
        (resized.width, resized.height, resized.document_bit_depth()),
        (6, 2, BitDepth::Eight)
    );
    assert_eq!(
        resized.source.working_profile().as_deref(),
        Some(icc.as_slice())
    );
    let edge = |config| options(config).unwrap().render(chart.clone()).unwrap().rgb[3];
    assert!(edge(json!({"enhance":true})) > chart.rgb[3]);
    assert!(edge(json!({"target":1,"amount":1})) > chart.rgb[3]);
    assert!(edge(json!({"target":1,"amount":3})) > edge(json!({"target":1,"amount":1})));
    assert!(edge(json!({"target":2})) > edge(json!({"target":3})));
    assert!(edge(json!({"target":3})) > edge(json!({"target":1})));
    assert!(options(json!({"width":1})).is_none());
    assert!(options(json!({"depth":32})).is_none());
    assert!(options(json!({"width":300000,"height":300000})).is_none());
    assert!(options(json!({"profile":"relative.icc"})).is_none());
    assert!(options(json!({"profile":write(&dir,"bad.icc",b"bad")})).is_none());
}

#[test]
fn raw_rendered_export_formats() {
    let dir = temp_dir();
    let path = write(&dir, "shot.dng", &fixture_dng(16, 12, true, None));
    let mut pending = pending_with(&path, &stores(&dir, StoreKind::Sidecar));
    let icc = Profile::adobe_rgb().to_icc();
    let profile = write(&dir, "rgb.icc", &icc);
    pending.workflow = options(json!({"profile":profile,"width":8,"height":6,"ppi":300})).unwrap();
    let mut adjusted = pending.seed.clone();
    adjusted.basic.exposure = Some(-1.0);
    for suffix in ["jpg", "tif", "psd", "png"] {
        let target = dir.join(format!("copy.{suffix}"));
        let export = |settings| {
            assert_eq!(
                Export::from(&pending).save(target.to_str().unwrap(), settings, &|_| {}, &|| false),
                Ok(DngOutcome::Written)
            );
            std::fs::read(&target).unwrap()
        };
        let original = export(&pending.seed);
        let bytes = export(&adjusted);
        assert_ne!(original, bytes);
        if suffix == "psd" {
            let doc =
                pictura_codec::read_psd_with(&bytes, pictura_color::Policy::Preserve).unwrap();
            assert_eq!(
                (doc.width, doc.height, doc.document_bit_depth()),
                (8, 6, BitDepth::Sixteen)
            );
            assert_eq!(document_resolution(&doc).unwrap().ppi, 300.0);
            assert_eq!(
                pictura_codec::probe_psd_profile(&bytes).embedded.as_deref(),
                Some(icc.as_slice())
            );
        } else {
            let probe = pictura_codec::probe_image(&bytes, ImageBudget::default()).unwrap();
            assert_eq!((probe.width, probe.height), (8, 6));
            assert_eq!(probe.bit_depth, if suffix == "tif" { 16 } else { 8 });
            if suffix != "png" {
                assert_eq!(
                    pictura_codec::probe_raster_profile(&bytes)
                        .embedded
                        .as_deref(),
                    Some(icc.as_slice())
                );
            }
            if suffix == "tif" {
                assert_eq!(
                    pictura_codec::resolution_ppi(&pictura_codec::parse_exif(&bytes)),
                    Some(300.0)
                );
            }
        }
        let cancel = Cell::new(false);
        assert_eq!(
            Export::from(&pending).save(
                target.to_str().unwrap(),
                &pending.seed,
                &|p| cancel.set(p >= 975),
                &|| cancel.get()
            ),
            Ok(DngOutcome::Cancelled)
        );
        assert_eq!(std::fs::read(&target).unwrap(), bytes);
    }
    assert!(Export::from(&pending)
        .save(path.to_str().unwrap(), &adjusted, &|_| {}, &|| false)
        .is_err());
    std::fs::write(&path, b"replaced").unwrap();
    assert!(Export::from(&pending)
        .save(
            dir.join("changed.jpg").to_str().unwrap(),
            &adjusted,
            &|_| {},
            &|| false
        )
        .is_err());
    assert!(!dir.join("changed.jpg").exists());
}

#[test]
fn raw_rendered_source_edits() {
    assert!(
        super::rendered::opaque_rgb(&[1, 2, 3, u16::MAX, 4, 5, 6, u16::MAX - 1])
            .unwrap_err()
            .contains("transparency")
    );
    assert_eq!(
        super::rendered::opaque_rgb(&[1, 2, 3, u16::MAX]).unwrap(),
        [1, 2, 3]
    );
    let dir = temp_dir();
    let stores = stores(&dir, StoreKind::Sidecar);
    let image = DevelopedRgb {
        width: 8,
        height: 6,
        rgb: [12001, 22002, 32003].repeat(48),
    };
    for suffix in ["jpg", "tiff"] {
        let mut bytes = vec![];
        if suffix == "jpg" {
            pictura_codec::write_jpeg_rgb(&mut bytes, &[42, 82, 122].repeat(48), 8, 6, 95).unwrap();
        } else {
            pictura_codec::write_developed_tiff(
                &mut bytes,
                &image,
                BitDepth::Sixteen,
                &[],
                Some(240.0),
            )
            .unwrap();
        }
        let path = write(&dir, &format!("source-{suffix}.{suffix}"), &bytes);
        let name = QString::from(path.to_str().unwrap());
        assert!(!raw_has_saved_edits(&name, 1));
        let pending = pending_with(&path, &stores);
        assert!(pending.info.rendered);
        if suffix == "tiff" {
            assert_eq!(pending.source.camera.rgb, image.rgb);
        }
        let preview = preview_rgba(&pending, &pending.seed, 64).unwrap();
        let mut settings = pending.seed.clone();
        settings.basic.exposure = Some(1.0);
        save_settings(&pending, &settings, &stores).unwrap();
        assert!(raw_has_saved_edits(&name, 1));
        let reopened = pending_with(&path, &stores);
        assert_eq!(reopened.seed.basic.exposure, Some(1.0));
        assert_ne!(
            preview,
            preview_rgba(&reopened, &reopened.seed, 64).unwrap()
        );
        assert_eq!(std::fs::read(&path).unwrap(), bytes);
    }
}

#[test]
fn raw_preset_xmp_roundtrip() {
    let mut settings = PicturaRawSettings::default();
    settings.basic.exposure = Some(0.75);
    let text = QString::from(pictura_codec::pictura_raw_to_text(&settings));
    let xmp = raw_preset_to_xmp(&text);
    assert!(xmp.to_string().contains("Exposure2012"));
    let restored = pictura_codec::pictura_raw_from_text(&raw_preset_from_xmp(&xmp).to_string());
    assert_eq!(restored.basic.exposure, Some(0.75));
    assert_eq!(restored.basic.temperature, None);
    assert!(raw_preset_to_xmp(&QString::from("invalid"))
        .to_string()
        .is_empty());
    assert!(raw_preset_from_xmp(&QString::from("<bad"))
        .to_string()
        .is_empty());
}
