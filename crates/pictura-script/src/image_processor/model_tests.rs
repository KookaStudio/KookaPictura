use super::model::{fit_dimensions, jpeg_quality, ImageProcessorSettings, ResizeBounds};

#[test]
fn settings_round_trip_and_validate() {
    let mut settings = ImageProcessorSettings::default();
    settings.jpeg.enabled = true;
    settings.jpeg.resize = Some(ResizeBounds {
        width: 200,
        height: 100,
    });
    settings.psd.enabled = true;
    settings.psd.resize = Some(ResizeBounds {
        width: 400,
        height: 300,
    });
    settings.quality = 3;
    let encoded = serde_json::to_string(&settings).unwrap();
    let decoded: ImageProcessorSettings = serde_json::from_str(&encoded).unwrap();
    assert_eq!(decoded, settings);
    assert!(decoded.validate().is_ok());
    settings.quality = 13;
    assert!(settings.validate().is_err());
    settings.quality = 3;
    settings.jpeg.resize = Some(ResizeBounds {
        width: 0,
        height: 1,
    });
    assert!(settings.validate().is_err());
}

#[test]
fn resize_fit_never_upscales_and_rounds() {
    assert_eq!(
        fit_dimensions(
            800,
            400,
            ResizeBounds {
                width: 200,
                height: 200
            }
        ),
        Some((200, 100))
    );
    assert_eq!(
        fit_dimensions(
            100,
            50,
            ResizeBounds {
                width: 200,
                height: 200
            }
        ),
        Some((100, 50))
    );
    assert_eq!(
        fit_dimensions(
            3,
            2,
            ResizeBounds {
                width: 2,
                height: 2
            }
        ),
        Some((2, 1))
    );
    assert_eq!(
        fit_dimensions(
            0,
            2,
            ResizeBounds {
                width: 2,
                height: 2
            }
        ),
        None
    );
    assert_eq!(
        fit_dimensions(
            3,
            2,
            ResizeBounds {
                width: 0,
                height: 2
            }
        ),
        None
    );
}

#[test]
fn quality_values_map_and_out_of_range_is_rejected() {
    assert_eq!(jpeg_quality(0), Some(60));
    assert_eq!(jpeg_quality(3), Some(72));
    assert_eq!(jpeg_quality(12), Some(98));
    assert_eq!(jpeg_quality(13), None);
}
