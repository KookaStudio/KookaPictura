use super::*;

#[test]
fn float_tiff_retains_native_samples() {
    let mut doc = rgba_doc(&[255, 77, 32, 255], 1, 1);
    let rgb = [2.5_f32, 0.301, 0.125];
    doc.source
        .set_native(
            Some(BitDepth::ThirtyTwo),
            Some(SourcePlanes {
                depth: BitDepth::ThirtyTwo,
                width: 1,
                height: 1,
                samples: Samples::F32(rgb.to_vec().into()),
            }),
        )
        .unwrap();
    let mut o = opts();
    o.tiff_layer_compression = 2;
    o.tiff_compression = 0;
    for big in [true, false] {
        o.tiff_byte_order_mac = big;
        let bytes = tiff::write(&doc, &raster(&doc), &o, None).unwrap();
        assert_eq!(tiff_tag(&bytes, 258).unwrap(), [32; 3]);
        assert_eq!(tiff_tag(&bytes, 339).unwrap(), [3; 3]);
        let offset = tiff_tag(&bytes, 273).unwrap()[0] as usize;
        let encode = if big {
            f32::to_be_bytes
        } else {
            f32::to_le_bytes
        };
        let expected = rgb.map(encode);
        assert_eq!(&bytes[offset..offset + 12], expected.as_flattened());
        let hdr = crate::probe_image(&bytes, crate::ImageBudget::default()).unwrap();
        assert_eq!(hdr.bit_depth, 32);
    }
}

#[test]
fn float_tiff_distinguishes_opacity_from_extra_channels() {
    let mut doc = rgba_doc(&[255, 77, 32, 255], 1, 1);
    doc.source
        .set_native(
            Some(BitDepth::ThirtyTwo),
            Some(SourcePlanes {
                depth: BitDepth::ThirtyTwo,
                width: 1,
                height: 1,
                samples: Samples::F32(vec![2.5, 0.301, 0.125, 0.999].into()),
            }),
        )
        .unwrap();
    let mut o = opts();
    o.tiff_layer_compression = 2;
    o.tiff_compression = 0;
    o.tiff_byte_order_mac = false;
    o.tiff_transparency = false;
    let bytes = tiff::write(&doc, &raster(&doc), &o, None).unwrap();
    let offset = tiff_tag(&bytes, 273).unwrap()[0] as usize;
    assert_eq!(&bytes[offset..offset + 4], &2.5_f32.to_le_bytes());

    doc.composite.set_signed_merged_alpha(true);
    o.tiff_transparency = true;
    let bytes = tiff::write(&doc, &raster(&doc), &o, None).unwrap();
    assert_eq!(tiff_tag(&bytes, 338).unwrap(), [2]);
    let offset = tiff_tag(&bytes, 273).unwrap()[0] as usize;
    assert_eq!(&bytes[offset + 12..offset + 16], &0.999_f32.to_le_bytes());
}
