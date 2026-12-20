use pictura_core::BitDepth;

use super::tests::{channel_of, raster_layer, rgb_settings};
use super::*;

#[test]
fn destructive_local_adjustment_matches_transformed_preview() {
    let mut layer = raster_layer(None);
    layer.rect.right = 16;
    layer.rect.bottom = 8;
    layer.set_channels(
        (0..3)
            .map(|id| Channel {
                id,
                data: vec![128; 16 * 8].into(),
            })
            .collect(),
    );
    let mut doc = Document::new(16, 8, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = pictura_core::LayerStack::from_layers(vec![layer]);
    let settings = PicturaRawSettings {
        tools: RawTools {
            rotation: Some(2),
            crop: Some(pictura_core::RawCrop {
                x: 0.25,
                y: 0.0,
                width: 0.5,
                height: 1.0,
                angle_deg: 0.0,
            }),
            locals: vec![pictura_core::RawLocalAdjustment {
                points: vec![[1.0 / 7.0, 4.0 / 7.0]],
                radius: 0.2,
                effects: pictura_core::RawLocalEffects {
                    exposure: 1.0,
                    ..Default::default()
                },
                ..Default::default()
            }],
            ..Default::default()
        },
        ..Default::default()
    };
    let preview = preview_pictura_raw(&doc, "0", &settings, 16).unwrap();
    assert_eq!((preview.width, preview.height), (8, 8));
    assert!(preview.data[4 * 8 + 1] > 128);
    assert!(apply_pictura_raw_destructive(&mut doc, "0", &settings));
    assert_eq!((doc.width, doc.height), (8, 8));
    let committed = channel_of(&doc, 0);
    let x_in_layer = (1 - doc.layers[0].rect.left) as usize;
    assert_eq!(committed[4 * 16 + x_in_layer], preview.data[4 * 8 + 1]);
}

#[test]
fn smart_filter_commits_geometry_once() {
    let mut doc = Document::new(4, 2, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = pictura_core::LayerStack::from_layers(vec![raster_layer(None)]);
    assert!(super::super::convert_to_smart_object(&mut doc, "0"));
    let mut settings = rgb_settings();
    settings.tools.crop = Some(pictura_core::RawCrop {
        x: 0.0,
        y: 0.0,
        width: 0.5,
        height: 1.0,
        angle_deg: 0.0,
    });
    assert!(apply_pictura_raw(&mut doc, "0", &settings, None));
    assert_eq!((doc.width, doc.height), (2, 2));
    let filter = &doc.layers[0].smart_object().unwrap().smart_filters[0];
    let saved = pictura_codec::decode_pictura_raw_settings(&filter.options);
    assert_eq!(saved.basic, settings.basic);
    assert!(!saved.tools.has_geometry());
    assert!(apply_pictura_raw(&mut doc, "0", &saved, None));
    assert_eq!((doc.width, doc.height), (2, 2));
}

#[test]
fn smart_filter_mask_follows_raw_geometry() {
    let mut doc = Document::new(4, 2, ColorMode::Rgb, BitDepth::Eight);
    doc.layers = pictura_core::LayerStack::from_layers(vec![raster_layer(None)]);
    assert!(super::super::convert_to_smart_object(&mut doc, "0"));
    let mut settings = rgb_settings();
    settings.tools.rotation = Some(2);
    settings.tools.crop = Some(pictura_core::RawCrop {
        x: 0.5,
        y: 0.0,
        width: 0.5,
        height: 1.0,
        angle_deg: 0.0,
    });
    let selection = FilterMask {
        rect: PsdRect {
            top: 0,
            left: 0,
            bottom: 2,
            right: 4,
        },
        data: vec![192, 64, 0, 0, 0, 0, 0, 0].into(),
    };
    assert!(apply_pictura_raw(&mut doc, "0", &settings, Some(selection)));
    assert_eq!((doc.width, doc.height), (2, 2));
    let object = doc.layers[0].smart_object().unwrap();
    let mask = object.filter_mask.as_ref().unwrap();
    assert!(!object.filter_mask_extend_with_white);
    assert_eq!(
        mask.rect,
        PsdRect {
            top: 0,
            left: -2,
            bottom: 2,
            right: 2,
        }
    );
    assert_eq!(mask.data.as_ref(), &[0, 0, 0, 0, 0, 0, 64, 192]);
}
