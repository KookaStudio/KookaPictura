use pictura_adjust::{
    apply, apply_native, Adjustment, ChannelMixerParams, ColorLookupKind, ColorLookupParams,
    ExposureParams, Lut3d, VibranceParams,
};
use pictura_core::{PixelBuffer, Samples};

#[test]
fn mixer_rounding_tracks_storage_depth() {
    let mix = Adjustment::ChannelMixer(ChannelMixerParams {
        monochrome: true,
        red: [50.0, 0.0, 0.0],
        constant: [0.0; 3],
        ..Default::default()
    });
    let mut buffer = PixelBuffer::new(1, 1, 4);
    buffer.data.copy_from_slice(&[101, 0, 0, 73]);
    let mut bytes = Samples::U8(buffer.data.clone());
    apply(&mix, &mut buffer).unwrap();
    assert_eq!(&buffer.data[..], &[51, 51, 51, 73]);
    apply_native(&mix, &mut bytes, 1, 1, 4).unwrap();
    assert_eq!(bytes, Samples::U8(buffer.data));

    let mut wide = Samples::U16(vec![10002, 0, 0, 12345].into());
    apply_native(&mix, &mut wide, 1, 1, 4).unwrap();
    assert_eq!(wide, Samples::U16(vec![5001, 5001, 5001, 12345].into()));

    let mut float = Samples::F32(vec![0.375, 0.0, 0.0, 1.5].into());
    apply_native(&mix, &mut float, 1, 1, 4).unwrap();
    assert_eq!(
        float,
        Samples::F32(vec![0.1875, 0.1875, 0.1875, 1.5].into())
    );
}

#[test]
fn neutral_kernels_preserve_extended_samples() {
    let original = Samples::F32(vec![-0.5, 0.375, 2.0, 0.75].into());
    for adjustment in [
        Adjustment::Vibrance(VibranceParams {
            vibrance: 0,
            saturation: 0,
        }),
        Adjustment::Exposure(ExposureParams {
            exposure: 0.0,
            offset: 0.0,
            gamma: 1.0,
        }),
        Adjustment::Posterize(255),
    ] {
        let mut samples = original.clone();
        apply_native(&adjustment, &mut samples, 1, 1, 4).unwrap();
        assert_eq!(samples, original, "{adjustment:?}");
    }
}

#[test]
fn lookup_rounds_byte_ties_in_f32() {
    // Multiplication by 255 in f64 would put this f32 just below 128.5.
    let lookup = Adjustment::ColorLookup(ColorLookupParams {
        kind: ColorLookupKind::ThreeDLut,
        lookup: Some(Lut3d {
            size: 2,
            points: vec![[128.5 / 255.0; 3]; 8],
        }),
    });
    let mut buffer = PixelBuffer::new(1, 1, 3);
    buffer.data.fill(0);
    let mut bytes = Samples::U8(buffer.data.clone());
    apply(&lookup, &mut buffer).unwrap();
    assert_eq!(&buffer.data[..], &[129; 3]);
    apply_native(&lookup, &mut bytes, 1, 1, 3).unwrap();
    assert_eq!(bytes, Samples::U8(buffer.data));
}
