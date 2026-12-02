use super::*;
use pictura_codec::{InkColor, SPOT_CHANNEL_MODE, alpha_names, display_info, set_alpha_names};

fn gray_doc() -> Document {
    let mut doc = Document::new(3, 1, ColorMode::Grayscale, BitDepth::Eight);
    doc.composite
        .replace(PixelBuffer {
            width: 3,
            height: 1,
            channels: 1,
            data: vec![0, 127, 255].into(),
        })
        .unwrap();
    doc
}

#[test]
fn authored_duotone_saves_and_reopens() {
    for plates in 1..=4 {
        let mut doc = gray_doc();
        let spec = DuotoneSpec::defaults(plates).unwrap();
        assert!(convert_to_duotone(&mut doc, &spec).unwrap());
        assert_eq!(doc.document_color_mode(), ColorMode::Duotone);
        assert!(doc.layers.is_empty());
        assert_eq!(
            doc.source.planes().as_ref().unwrap().samples.to_bytes(),
            [0, 127, 255]
        );
        let reopened = pictura_codec::read_psd(&pictura_codec::write_psd(&doc).unwrap()).unwrap();
        assert_eq!(reopened.composite, doc.composite);
        assert_eq!(reopened.color_mode_data, doc.color_mode_data);
        assert_eq!(duotone_document_options(&reopened).unwrap(), spec);
    }
}

#[test]
fn duotone_option_reedit_keeps_original_gray() {
    let mut doc = gray_doc();
    let mut spec = DuotoneSpec::defaults(2).unwrap();
    assert!(convert_to_duotone(&mut doc, &spec).unwrap());
    assert!(!convert_to_duotone(&mut doc, &spec).unwrap());
    let original_gray = doc.source.planes().clone();
    let original_preview = doc.composite.clone();
    spec.overprints[0] = InkColor::from_rgb([230, 160, 100]);
    assert!(convert_to_duotone(&mut doc, &spec).unwrap());
    assert_eq!(doc.source.planes(), &original_gray);
    assert_ne!(doc.composite, original_preview);
    assert_eq!(duotone_document_options(&doc).unwrap(), spec);
}

#[test]
fn duotone_refusals_do_not_change_source() {
    let spec = DuotoneSpec::defaults(4).unwrap();
    let mut invalid = spec.clone();
    invalid.inks[2].transfer[6] = 2000;
    for (mut doc, settings) in [
        (Document::from_rgba("RGB", 1, 1, &[10, 30, 50, 255]), &spec),
        (
            Document::new(1, 1, ColorMode::Grayscale, BitDepth::Sixteen),
            &spec,
        ),
        (gray_doc(), &invalid),
    ] {
        let original = doc.clone();
        assert!(convert_to_duotone(&mut doc, settings).is_err());
        assert_eq!(doc, original);
    }
    let mut doc = gray_doc();
    convert_to_duotone(&mut doc, &spec).unwrap();
    doc.channels.resize(
        pictura_core::channels::MAX_CHANNELS as usize - 3,
        Channel {
            id: 0,
            data: vec![10, 20, 30].into(),
        },
    );
    let original = doc.clone();
    assert!(super::super::convert_mode(&mut doc, ColorMode::Multichannel).is_err());
    assert_eq!(doc, original);
}

#[test]
fn duotone_splits_named_spot_plates() {
    for plates in 1..=4 {
        let mut doc = gray_doc();
        doc.channels.push(Channel {
            id: 0,
            data: vec![9, 18, 27].into(),
        });
        set_alpha_names(&mut doc, &["Saved Selection".to_string()]);
        let mut spec = DuotoneSpec::defaults(plates).unwrap();
        for (index, ink) in spec.inks.iter_mut().enumerate() {
            ink.name = format!("Plate {}", index + 1);
            ink.color = InkColor::from_rgb([50 * index as u8, 20, 80]);
            ink.transfer[6] = 200 * (index as i16 + 1);
        }
        let mut changed_overprints = spec.clone();
        changed_overprints
            .overprints
            .fill(InkColor::from_rgb([23, 255, 80]));
        let mut alternate = doc.clone();
        convert_to_duotone(&mut doc, &spec).unwrap();
        convert_to_duotone(&mut alternate, &changed_overprints).unwrap();
        for doc in [&mut doc, &mut alternate] {
            super::super::convert_mode(doc, ColorMode::Multichannel).unwrap();
            assert!(doc.source.multichannel_plates());
            assert!(doc.layers.is_empty());
            let names = alpha_names(doc);
            let display = display_info(doc);
            for (index, ink) in spec.inks.iter().enumerate() {
                assert_eq!(names[index], ink.name);
                assert_eq!(display[index].mode, SPOT_CHANNEL_MODE);
                assert_eq!(display[index].components, ink.color.components);
                let lut = pictura_codec::duotone_spot_lut(ink);
                assert_eq!(doc.channels[index].data.to_vec(), [0, lut[127], 255]);
            }
            assert_eq!(names.last().unwrap(), "Saved Selection");
            assert_eq!(doc.channels.last().unwrap().data.to_vec(), [9, 18, 27]);
        }
        assert_eq!(doc.channels, alternate.channels);
    }
}

#[test]
fn duotone_exit_preserves_gray_or_tint() {
    let mut doc = gray_doc();
    let spec = DuotoneSpec::defaults(2).unwrap();
    convert_to_duotone(&mut doc, &spec).unwrap();
    let mut rgb = doc.clone();
    super::super::convert_mode(&mut rgb, ColorMode::Rgb).unwrap();
    assert_eq!(rgb.document_color_mode(), ColorMode::Rgb);
    assert_eq!(rgb.composite, doc.composite);
    super::super::convert_mode(&mut doc, ColorMode::Grayscale).unwrap();
    assert_eq!(doc.document_color_mode(), ColorMode::Grayscale);
    assert_eq!(doc.composite.data.to_vec(), [0, 127, 255]);
}
