use super::super::image_processor_prepare::OutputFormat;
use super::write_output;
use pictura_core::Document;
use pictura_script::image_processor::model::{ImageProcessorSettings, ResizeBounds};
use std::path::PathBuf;
use std::sync::atomic::{AtomicBool, AtomicU64, Ordering};

static NEXT: AtomicU64 = AtomicU64::new(0);
struct Tree(PathBuf);
impl Tree {
    fn new() -> Self {
        let path = std::env::temp_dir().join(format!(
            "pictura-ip-oracle-{}-{}",
            std::process::id(),
            NEXT.fetch_add(1, Ordering::Relaxed)
        ));
        std::fs::create_dir(&path).unwrap();
        Self(path)
    }
}
impl Drop for Tree {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

fn source() -> Document {
    let pixels: Vec<u8> = (0..32).flat_map(|_| [40, 100, 180, 255]).collect();
    Document::from_rgba("source", 8, 4, &pixels)
}

fn dqt(bytes: &[u8]) -> Vec<Vec<u8>> {
    let mut at = 2;
    let mut tables = Vec::new();
    while at + 4 <= bytes.len() && bytes[at] == 0xff {
        let marker = bytes[at + 1];
        if marker == 0xda || marker == 0xd9 {
            break;
        }
        let len = u16::from_be_bytes([bytes[at + 2], bytes[at + 3]]) as usize;
        assert!(len >= 2 && at + 2 + len <= bytes.len());
        if marker == 0xdb {
            tables.push(bytes[at + 4..at + 2 + len].to_vec());
        }
        at += 2 + len;
    }
    assert!(!tables.is_empty());
    tables
}

fn tiff_short_tag(bytes: &[u8], tag: u16) -> Option<u16> {
    let little = bytes.get(..2)? == b"II";
    let u16_at = |at: usize| {
        let b: [u8; 2] = bytes.get(at..at + 2)?.try_into().ok()?;
        Some(if little {
            u16::from_le_bytes(b)
        } else {
            u16::from_be_bytes(b)
        })
    };
    let u32_at = |at: usize| {
        let b: [u8; 4] = bytes.get(at..at + 4)?.try_into().ok()?;
        Some(if little {
            u32::from_le_bytes(b)
        } else {
            u32::from_be_bytes(b)
        })
    };
    let ifd = u32_at(4)? as usize;
    let count = u16_at(ifd)? as usize;
    for index in 0..count {
        let at = ifd + 2 + index * 12;
        if u16_at(at)? == tag {
            return u16_at(at + 8);
        }
    }
    None
}

#[test]
fn encoded_quality_and_format_options_match_requested_values() {
    let dir = Tree::new();
    let doc = source();
    let cancel = AtomicBool::new(false);
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    for (quality, qt) in [(0, 60), (3, 72), (12, 98)] {
        settings.quality = quality;
        let path = write_output(
            &doc,
            OutputFormat::Jpeg,
            &settings,
            &dir.0.join(format!("q{quality}.jpg")),
            &cancel,
            None,
        )
        .unwrap();
        let expected =
            super::super::super::pdf_export::ffi::encode_jpeg(&vec![100; 8 * 4 * 3], 8, 4, 3, qt);
        assert_eq!(dqt(&std::fs::read(path).unwrap()), dqt(&expected));
    }
    settings.psd.enabled = true;
    settings.tiff.enabled = true;
    settings.maximize_compatibility = true;
    settings.tiff_lzw = true;
    let psd = write_output(
        &doc,
        OutputFormat::Psd,
        &settings,
        &dir.0.join("compat.psd"),
        &cancel,
        None,
    )
    .unwrap();
    assert!(pictura_codec::read_psd(&std::fs::read(psd).unwrap())
        .unwrap()
        .composite
        .merged_output());
    let tiff = write_output(
        &doc,
        OutputFormat::Tiff,
        &settings,
        &dir.0.join("compressed.tif"),
        &cancel,
        None,
    )
    .unwrap();
    assert_eq!(tiff_short_tag(&std::fs::read(tiff).unwrap(), 259), Some(5));
}

#[test]
fn output_metadata_round_trips_and_icc_can_be_omitted() {
    let dir = Tree::new();
    let mut doc = source();
    let cancel = AtomicBool::new(false);
    let profile = pictura_codec::Profile::adobe_rgb().to_icc();
    pictura_codec::embed_document_icc(&mut doc, &profile);
    pictura_codec::set_iptc_fields(&mut doc, &[(2, 116, "old notice".into())]);
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    settings.psd.enabled = true;
    settings.tiff.enabled = true;
    settings.maximize_compatibility = true;
    settings.copyright = "new notice".into();
    for include in [true, false] {
        settings.include_icc = include;
        for (format, suffix) in [
            (OutputFormat::Jpeg, "jpg"),
            (OutputFormat::Psd, "psd"),
            (OutputFormat::Tiff, "tif"),
        ] {
            let path = write_output(
                &doc,
                format,
                &settings,
                &dir.0.join(format!("{include}.{suffix}")),
                &cancel,
                None,
            )
            .unwrap();
            let bytes = std::fs::read(path).unwrap();
            let (probe, metadata_doc) = match format {
                OutputFormat::Psd => (
                    pictura_codec::probe_psd_profile(&bytes),
                    pictura_codec::read_psd(&bytes).unwrap(),
                ),
                OutputFormat::Jpeg | OutputFormat::Tiff => {
                    let probe = if matches!(format, OutputFormat::Jpeg) {
                        pictura_codec::probe_jpeg_profile(&bytes)
                    } else {
                        pictura_codec::probe_tiff_profile(&bytes)
                    };
                    let mut reopened = source();
                    reopened.image_resources = pictura_codec::raster_image_resources(&bytes)
                        .unwrap()
                        .into();
                    (probe, reopened)
                }
            };
            assert_eq!(probe.embedded.is_some(), include, "{suffix}");
            if include {
                assert_eq!(
                    probe.embedded.as_deref(),
                    Some(profile.as_slice()),
                    "{suffix}"
                );
            }
            assert_eq!(
                pictura_codec::read_metadata(&metadata_doc)
                    .iptc
                    .text(2, 116)
                    .as_deref(),
                Some("new notice"),
                "{suffix}"
            );
        }
    }
}

#[test]
fn output_dimensions_and_jpeg_srgb_conversion_are_format_local() {
    let dir = Tree::new();
    let cancel = AtomicBool::new(false);
    let pixels: Vec<u8> = (0..800 * 400).flat_map(|_| [40, 100, 180, 255]).collect();
    let mut doc = Document::from_rgba("source", 800, 400, &pixels);
    let adobe = pictura_codec::Profile::adobe_rgb().to_icc();
    pictura_codec::embed_document_icc(&mut doc, &adobe);
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    settings.psd.enabled = true;
    settings.include_icc = true;
    settings.jpeg.resize = Some(ResizeBounds {
        width: 200,
        height: 200,
    });
    settings.psd.resize = Some(ResizeBounds {
        width: 400,
        height: 400,
    });
    settings.quality = 12;
    settings.convert_srgb = true;
    settings.maximize_compatibility = true;
    let jpeg = write_output(
        &doc,
        OutputFormat::Jpeg,
        &settings,
        &dir.0.join("out.jpg"),
        &cancel,
        None,
    )
    .unwrap();
    let psd = write_output(
        &doc,
        OutputFormat::Psd,
        &settings,
        &dir.0.join("out.psd"),
        &cancel,
        None,
    )
    .unwrap();
    let jpeg = std::fs::read(jpeg).unwrap();
    let psd = std::fs::read(psd).unwrap();
    let dims = pictura_codec::probe_image(&jpeg, pictura_codec::ImageBudget::default()).unwrap();
    assert_eq!((dims.width, dims.height, dims.bit_depth), (200, 100, 8));
    let reopened = pictura_codec::read_psd_with(&psd, pictura_codec::Policy::Preserve).unwrap();
    assert_eq!((reopened.width, reopened.height), (400, 200));
    assert!(pictura_codec::probe_jpeg_profile(&jpeg).is_srgb);
    assert_eq!(
        pictura_codec::probe_psd_profile(&psd).embedded.as_deref(),
        Some(adobe.as_slice())
    );
    let (decoded, _, _) = super::super::decode_import(&jpeg).unwrap();
    let expected = pictura_color::convert(
        &pictura_color::Profile::adobe_rgb(),
        &pictura_color::Profile::srgb(),
        &[40, 100, 180, 255],
        1,
        1,
        4,
        8,
        pictura_color::Intent::RelativeColorimetric,
        false,
    )
    .unwrap();
    for (sample, expected) in decoded[..3].iter().zip(&expected[..3]) {
        assert!((*sample as i16 - *expected as i16).abs() <= 8);
    }
}

#[test]
fn rgb_jpeg_without_conversion_keeps_profile_and_decoded_samples() {
    let dir = Tree::new();
    let mut doc = source();
    let cancel = AtomicBool::new(false);
    let adobe = pictura_codec::Profile::adobe_rgb().to_icc();
    pictura_codec::embed_document_icc(&mut doc, &adobe);
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    settings.include_icc = true;
    settings.quality = 12;
    let path = write_output(
        &doc,
        OutputFormat::Jpeg,
        &settings,
        &dir.0.join("profile.jpg"),
        &cancel,
        None,
    )
    .unwrap();
    let bytes = std::fs::read(path).unwrap();
    assert_eq!(
        pictura_codec::probe_jpeg_profile(&bytes)
            .embedded
            .as_deref(),
        Some(adobe.as_slice())
    );
    let (rgba, _, _) = super::super::decode_import(&bytes).unwrap();
    for pixel in rgba.chunks_exact(4) {
        for (sample, expected) in pixel[..3].iter().zip([40u8, 100, 180]) {
            assert!((*sample as i16 - expected as i16).abs() <= 8);
        }
    }
}

#[test]
fn output_resize_does_not_enlarge_small_image() {
    let dir = Tree::new();
    let doc = source();
    let cancel = AtomicBool::new(false);
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    settings.jpeg.resize = Some(ResizeBounds {
        width: 20,
        height: 20,
    });
    let path = write_output(
        &doc,
        OutputFormat::Jpeg,
        &settings,
        &dir.0.join("small.jpg"),
        &cancel,
        None,
    )
    .unwrap();
    let probe = pictura_codec::probe_image(
        &std::fs::read(path).unwrap(),
        pictura_codec::ImageBudget::default(),
    )
    .unwrap();
    assert_eq!((probe.width, probe.height), (8, 4));
}
