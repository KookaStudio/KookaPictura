use super::{prepare_output, OutputFormat};
use pictura_core::{BitDepth, Document};
use pictura_script::image_processor::model::{ImageProcessorSettings, ResizeBounds};

#[test]
fn jpeg_depth_and_resize_do_not_change_psd_or_source() {
    let mut source = Document::from_rgba("source", 8, 4, &vec![120; 8 * 4 * 4]);
    pictura_render::convert_bit_depth(&mut source, BitDepth::Sixteen).unwrap();
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    settings.jpeg.resize = Some(ResizeBounds {
        width: 4,
        height: 4,
    });
    settings.psd.enabled = true;
    let jpeg = prepare_output(&source, OutputFormat::Jpeg, &settings, None).unwrap();
    let psd = prepare_output(&source, OutputFormat::Psd, &settings, None).unwrap();
    assert_eq!((jpeg.document.width, jpeg.document.height), (4, 2));
    assert_eq!(
        pictura_render::document_bit_depth(&jpeg.document),
        BitDepth::Eight
    );
    assert_eq!((psd.document.width, psd.document.height), (8, 4));
    assert_eq!(
        pictura_render::document_bit_depth(&psd.document),
        BitDepth::Sixteen
    );
    assert_eq!(
        pictura_render::document_bit_depth(&source),
        BitDepth::Sixteen
    );
}

#[test]
fn unsupported_jpeg_mode_is_refused_without_mutating_source() {
    let mut source = Document::from_rgba("source", 2, 1, &[0; 8]);
    pictura_render::convert_mode(&mut source, pictura_core::ColorMode::Grayscale).unwrap();
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    assert!(prepare_output(&source, OutputFormat::Jpeg, &settings, None).is_err());
    assert_eq!(
        pictura_render::document_color_mode(&source),
        pictura_core::ColorMode::Grayscale
    );
}

#[test]
fn first_profile_converts_owned_copy_and_keeps_source_profile() {
    let source = Document::from_rgba("source", 2, 1, &[120; 8]);
    let mut settings = ImageProcessorSettings::default();
    settings.psd.enabled = true;
    let profile = pictura_codec::Profile::adobe_rgb();
    let output = prepare_output(&source, OutputFormat::Psd, &settings, Some(&profile)).unwrap();
    assert!(output.document.source.working_profile().is_some());
    assert!(source.source.working_profile().is_none());
}

#[test]
fn preparation_memory_refusal_keeps_original_document_unchanged() {
    let doc = Document::from_rgba("source", 2, 1, &[128; 8]);
    let original = doc.clone();
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    crate::cxxqt_object::helpers::memory_gate::set_cgroup_for_test(1, 1);
    let result = prepare_output(&doc, OutputFormat::Jpeg, &settings, None);
    crate::cxxqt_object::helpers::memory_gate::set_cgroup_for_test(-1, 0);
    assert!(result.is_err());
    assert_eq!(doc, original);
}
