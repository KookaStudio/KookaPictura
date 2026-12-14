use super::*;

const RGB_JP2: &[u8] = include_bytes!("../../tests/fixtures/jpeg2000/rgb.jp2");
const RGB_J2K: &[u8] = include_bytes!("../../tests/fixtures/jpeg2000/rgb.j2k");
const GRAY_JP2: &[u8] = include_bytes!("../../tests/fixtures/jpeg2000/gray.jp2");
const GRAY_J2K: &[u8] = include_bytes!("../../tests/fixtures/jpeg2000/gray.j2k");
const RGBA_JP2: &[u8] = include_bytes!("../../tests/fixtures/jpeg2000/rgba.jp2");

fn picture(alpha: bool) -> Vec<u8> {
    (0..8)
        .flat_map(|y| {
            (0..8).flat_map(move |x| {
                [
                    x * 30,
                    y * 30,
                    (x + y) * 15,
                    if alpha && x == 0 { 0 } else { 255 },
                ]
            })
        })
        .collect()
}

#[test]
fn jp2_fixture_decodes() {
    let (rgba, w, h) = decode(RGB_JP2, ImageBudget::default()).unwrap();
    assert_eq!((w, h), (8, 8));
    assert_eq!(rgba, picture(false));
}

#[test]
fn j2k_fixture_decodes() {
    let (rgba, w, h) = decode(RGB_J2K, ImageBudget::default()).unwrap();
    assert_eq!((w, h), (8, 8));
    assert_eq!(rgba, picture(false));
}

#[test]
fn jpeg2000_supported_layouts() {
    for input in [GRAY_JP2, GRAY_J2K] {
        let (rgba, w, h) = decode(input, ImageBudget::default()).unwrap();
        assert_eq!((w, h), (8, 8));
        for (i, p) in rgba.as_chunks::<4>().0.iter().enumerate() {
            let v = ((i % 8 + i / 8) * 15) as u8;
            assert_eq!(*p, [v, v, v, 255]);
        }
    }
    assert_eq!(
        decode(RGBA_JP2, ImageBudget::default()).unwrap().0,
        picture(true)
    );
}

#[test]
fn jpeg2000_refuses_invalid() {
    assert!(decode(&RGB_JP2[..20], ImageBudget::default()).is_none());
    assert_eq!(has_palette_boxes(b"\0\0\0\x08pclr"), Some(true));
    assert_eq!(has_palette_boxes(b"\0\0\0\x08cmap"), Some(true));
    assert_eq!(has_palette_boxes(b"\0\0\0\x20pclr"), None);
    assert!(decode(&RGB_J2K[..RGB_J2K.len() / 2], ImageBudget::default()).is_none());
    assert!(decode(&RGB_J2K[..RGB_J2K.len() - 2], ImageBudget::default()).is_none());
    for (offset, value) in [(42, 0x87), (42, 0x1f), (43, 2)] {
        let mut input = RGB_J2K.to_vec();
        input[offset] = value;
        assert!(decode(&input, ImageBudget::default()).is_none());
    }
    let mut origin = RGB_J2K.to_vec();
    origin[19] = 1;
    assert!(decode(&origin, ImageBudget::default()).is_none());
    let mut unsupported_color = RGB_JP2.to_vec();
    let colr = unsupported_color
        .windows(4)
        .position(|w| w == b"colr")
        .unwrap();
    unsupported_color[colr + 7..colr + 11].copy_from_slice(&18u32.to_be_bytes());
    assert!(decode(&unsupported_color, ImageBudget::default()).is_none());
    let raw_alpha = codestream(RGBA_JP2).unwrap();
    assert!(decode(raw_alpha, ImageBudget::default()).is_none());
    let mut palette = RGB_JP2.to_vec();
    let header_at = palette.windows(4).position(|w| w == b"jp2h").unwrap() - 4;
    let length = u32::from_be_bytes(palette[header_at..header_at + 4].try_into().unwrap());
    let end = header_at + length as usize;
    palette.splice(end..end, *b"\0\0\0\x08pclr");
    palette[header_at..header_at + 4].copy_from_slice(&(length + 8).to_be_bytes());
    assert!(decode(&palette, ImageBudget::default()).is_none());
    let budget = ImageBudget {
        max_dimension: 7,
        ..ImageBudget::default()
    };
    assert!(decode(RGB_JP2, budget).is_none());
    let budget = ImageBudget {
        max_alloc_bytes: 32,
        ..ImageBudget::default()
    };
    assert!(decode(RGB_J2K, budget).is_none());
}

#[test]
fn jp2_lossless_round_trip() {
    let rgba = picture(true);
    let out = encode(&rgba, 8, 8, true).unwrap();
    assert_eq!(decode(&out, ImageBudget::default()).unwrap().0, rgba);
}

#[test]
fn j2k_lossless_round_trip() {
    let rgba = picture(false);
    let out = encode(&rgba, 8, 8, false).unwrap();
    assert!(out.starts_with(&[0xff, 0x4f]));
    assert_eq!(decode(&out, ImageBudget::default()).unwrap().0, rgba);
}

#[test]
fn j2k_flattens_alpha() {
    let out = encode(&picture(true), 8, 8, false).unwrap();
    let rgba = decode(&out, ImageBudget::default()).unwrap().0;
    for row in rgba.as_chunks::<32>().0.iter() {
        assert_eq!(&row[..4], &[255, 255, 255, 255]);
    }
}

#[test]
fn jpeg2000_guard_preserves_destination() {
    use crate::save::{save_document_with_jpeg_guarded, SaveKind, SaveOptions};
    let path =
        std::env::temp_dir().join(format!("pictura-jpeg2000-{}-guard.jp2", std::process::id()));
    std::fs::write(&path, b"original").unwrap();
    let doc = pictura_core::Document::from_rgba("fixture", 8, 8, &picture(true));
    let result = save_document_with_jpeg_guarded(
        SaveKind::Jp2,
        &doc,
        &SaveOptions::default(),
        &path,
        None,
        Some(&|| false),
    );
    assert!(result.is_err());
    assert_eq!(std::fs::read(&path).unwrap(), b"original");
    std::fs::remove_file(path).unwrap();
}

#[test]
fn jpeg2000_custom_encoder_settings() {
    use crate::save::{Raster, SaveOptions};
    let (w, h) = (128, 128);
    let rgba: Vec<u8> = (0..w * h)
        .flat_map(|i| [(i * 13) as u8, (i * 29) as u8, (i * 71) as u8, 255])
        .collect();
    let doc = pictura_core::Document::from_rgba("settings", w, h, &rgba);
    let raster = Raster::from_document(&doc).unwrap();
    let options = SaveOptions {
        jpeg2000_explicit: true,
        jpeg2000_lossless: false,
        jpeg2000_quality: 25,
        jpeg2000_wavelet: 2,
        jpeg2000_tile_size: 64,
        jpeg2000_progression: 2,
        ..SaveOptions::default()
    };
    let output = super::write::document(&doc, &raster, None, false, &options).unwrap();
    let cod = output.windows(2).position(|v| v == [0xff, 0x52]).unwrap();
    assert_eq!(u32::from_be_bytes(output[24..28].try_into().unwrap()), 64);
    assert_eq!(u32::from_be_bytes(output[28..32].try_into().unwrap()), 64);
    assert_eq!(output[cod + 5], 2);
    assert_eq!(output[cod + 13], 0); // irreversible 9/7
    let decoded = decode(&output, ImageBudget::default()).unwrap().0;
    assert_ne!(decoded, rgba);
    let default =
        super::write::document(&doc, &raster, None, false, &SaveOptions::default()).unwrap();
    assert_eq!(decode(&default, ImageBudget::default()).unwrap().0, rgba);
    assert!(output.len() < default.len());

    let mut random = 0x1234_5678u32;
    let mut noisy = Vec::with_capacity(256 * 256 * 4);
    for _ in 0..256 * 256 {
        for _ in 0..3 {
            random ^= random << 13;
            random ^= random >> 17;
            random ^= random << 5;
            noisy.push(random as u8);
        }
        noisy.push(255);
    }
    let doc = pictura_core::Document::from_rgba("rates", 256, 256, &noisy);
    let raster = Raster::from_document(&doc).unwrap();
    let encode_with = |quality, target_kib| {
        let options = SaveOptions {
            jpeg2000_explicit: true,
            jpeg2000_lossless: false,
            jpeg2000_quality: quality,
            jpeg2000_target_kib: target_kib,
            ..SaveOptions::default()
        };
        super::write::document(&doc, &raster, None, false, &options).unwrap()
    };
    let quality_low = encode_with(10, 0);
    let quality_high = encode_with(90, 0);
    assert!(quality_low.len() < quality_high.len());
    let target_small = encode_with(50, 4);
    let target_large = encode_with(50, 32);
    assert!(target_small.len() < target_large.len());
    assert_eq!(encode_with(0, 4), encode_with(100, 4));
}

#[test]
fn jpeg2000_selected_metadata_and_alpha() {
    use crate::save::{Raster, SaveOptions};
    let mut doc = pictura_core::Document::from_rgba("metadata", 8, 8, &picture(true));
    let xmp = b"<x:xmpmeta>jpeg2000-test</x:xmpmeta>";
    let exif = b"II*\0\x08\0\0\0\0\0\0\0\0\0";
    doc.image_resources = crate::encode_image_resources(&[
        crate::frame_image_resource(crate::XMP_METADATA, "", xmp),
        crate::frame_image_resource(
            crate::EXIF_DATA_1,
            "",
            &[b"Exif\0\0".as_slice(), exif].concat(),
        ),
    ])
    .into();
    let raster = Raster::from_document(&doc).unwrap();
    let options = SaveOptions {
        jpeg2000_explicit: true,
        jpeg2000_xmp: true,
        jpeg2000_exif: true,
        jpeg2000_transparency: false,
        ..SaveOptions::default()
    };
    let output = super::write::document(&doc, &raster, None, true, &options).unwrap();
    let xmp_uuid = [
        0xbe, 0x7a, 0xcf, 0xcb, 0x97, 0xa9, 0x42, 0xe8, 0x9c, 0x71, 0x99, 0x94, 0x91, 0xe3, 0xaf,
        0xac,
    ];
    let xmp_at = output.windows(16).position(|v| v == xmp_uuid).unwrap();
    assert_eq!(&output[xmp_at + 16..xmp_at + 16 + xmp.len()], xmp);
    let exif_at = output
        .windows(16)
        .position(|v| v == b"JpgTiffExif->JP2")
        .unwrap();
    assert_eq!(&output[exif_at + 16..exif_at + 16 + exif.len()], exif);
    let reopened = super::native::document(&output, "reopened", ImageBudget::default()).unwrap();
    let resources = crate::decode_image_resources(&reopened);
    assert!(resources
        .iter()
        .any(|r| r.id == crate::XMP_METADATA && r.data == xmp));
    assert!(resources
        .iter()
        .any(|r| r.id == crate::EXIF_DATA_1 && r.data == exif));
    let reopened_raster = Raster::from_document(&reopened).unwrap();
    let resaved =
        super::write::document(&reopened, &reopened_raster, None, true, &options).unwrap();
    assert!(resaved.windows(xmp.len()).any(|v| v == xmp));
    assert!(resaved.windows(exif.len()).any(|v| v == exif));
    assert_eq!(
        &decode(&output, ImageBudget::default()).unwrap().0[..4],
        &[255, 255, 255, 255]
    );
    let omitted =
        super::write::document(&doc, &raster, None, true, &SaveOptions::default()).unwrap();
    assert!(!omitted.windows(xmp.len()).any(|v| v == xmp));
    assert!(!omitted.windows(exif.len()).any(|v| v == exif));
    assert_eq!(
        decode(&omitted, ImageBudget::default()).unwrap().0,
        picture(true)
    );
}

#[test]
fn jpeg2000_explicit_options_do_not_reuse_retained_codestream() {
    use crate::save::{Raster, SaveOptions};
    let source = include_bytes!("../../tests/fixtures/jpeg2000/indexed16.jp2");
    let marker = b"<x:xmpmeta>retained</x:xmpmeta>";
    let mut original = source.to_vec();
    let stream = original.windows(4).position(|v| v == b"jp2c").unwrap() - 4;
    let uuid = [
        0xbe, 0x7a, 0xcf, 0xcb, 0x97, 0xa9, 0x42, 0xe8, 0x9c, 0x71, 0x99, 0x94, 0x91, 0xe3, 0xaf,
        0xac,
    ];
    let mut metadata = Vec::new();
    metadata.extend_from_slice(&((24 + marker.len()) as u32).to_be_bytes());
    metadata.extend_from_slice(b"uuid");
    metadata.extend_from_slice(&uuid);
    metadata.extend_from_slice(marker);
    original.splice(stream..stream, metadata);
    let mut unknown = original.clone();
    unknown[stream + 8] ^= 0xff;
    let unknown_doc = super::native::document(&unknown, "unknown", ImageBudget::default()).unwrap();
    assert!(unknown_doc.source.jpeg2000_indexed().is_none());
    let doc = super::native::document(&original, "retained", ImageBudget::default()).unwrap();
    let raster = Raster::from_document(&doc).unwrap();
    let legacy =
        super::write::document(&doc, &raster, None, true, &SaveOptions::default()).unwrap();
    assert_eq!(legacy, original);
    let automatic = SaveOptions {
        jpeg2000_explicit: true,
        jpeg2000_xmp: true,
        ..SaveOptions::default()
    };
    assert_eq!(
        super::write::document(&doc, &raster, None, true, &automatic).unwrap(),
        original
    );
    let explicit = SaveOptions {
        jpeg2000_explicit: true,
        jpeg2000_wavelet: 1,
        ..SaveOptions::default()
    };
    let saved = super::write::document(&doc, &raster, None, true, &explicit).unwrap();
    assert_ne!(saved, original);
    assert!(!saved.windows(marker.len()).any(|v| v == marker));
    assert_eq!(
        decode(&saved, ImageBudget::default()).unwrap().0,
        decode(&original, ImageBudget::default()).unwrap().0
    );
}

fn subsampled_jp2(dx: u32, dy: u32) -> Vec<u8> {
    let (w, h) = (8u32, 8u32);
    let comps = (0..3u32)
        .map(|c| {
            let (cdx, cdy) = if c == 0 { (1, 1) } else { (dx, dy) };
            let (cw, ch) = (w.div_ceil(cdx), h.div_ceil(cdy));
            let data = (0..cw * ch).map(|i| (i % 256) as i32).collect();
            jpeg2k::CoreImageComp {
                dx: cdx,
                dy: cdy,
                w: cw,
                h: ch,
                x0: 0,
                y0: 0,
                prec: 8,
                bpp: 8,
                sgnd: 0,
                resno_decoded: 0,
                factor: 0,
                alpha: 0,
                data,
            }
        })
        .collect();
    jpeg2k::Image::from_core_image(jpeg2k::CoreImage {
        x0: 0,
        y0: 0,
        x1: w,
        y1: h,
        numcomps: 3,
        color_space: jpeg2k::ColorSpace::Srgb,
        comps,
        icc_profile_buf: Vec::new(),
        icc_profile_is_cielab: false,
    })
    .encode_jp2(
        jpeg2k::EncodeParameters::new()
            .num_resolutions(2)
            .layer_rate(0.0),
    )
    .unwrap()
}

fn signed_j2k() -> Vec<u8> {
    let (w, h) = (8u32, 8u32);
    let data = (0..w * h).map(|i| (i % 128) as i32).collect();
    jpeg2k::Image::from_core_image(jpeg2k::CoreImage {
        x0: 0,
        y0: 0,
        x1: w,
        y1: h,
        numcomps: 1,
        color_space: jpeg2k::ColorSpace::Gray,
        comps: vec![jpeg2k::CoreImageComp {
            dx: 1,
            dy: 1,
            w,
            h,
            x0: 0,
            y0: 0,
            prec: 8,
            bpp: 8,
            sgnd: 1,
            resno_decoded: 0,
            factor: 0,
            alpha: 0,
            data,
        }],
        icc_profile_buf: Vec::new(),
        icc_profile_is_cielab: false,
    })
    .encode(
        jpeg2k::EncodeParameters::new()
            .num_resolutions(2)
            .layer_rate(0.0),
    )
    .unwrap()
}

fn signed_alpha_jp2() -> Vec<u8> {
    let (w, h) = (8u32, 8u32);
    let comps = (0..4u32)
        .map(|c| jpeg2k::CoreImageComp {
            dx: 1,
            dy: 1,
            w,
            h,
            x0: 0,
            y0: 0,
            prec: 8,
            bpp: 8,
            sgnd: u32::from(c == 3),
            resno_decoded: 0,
            factor: 0,
            alpha: u16::from(c == 3),
            data: (0..w * h).map(|i| (i % 128) as i32).collect(),
        })
        .collect();
    jpeg2k::Image::from_core_image(jpeg2k::CoreImage {
        x0: 0,
        y0: 0,
        x1: w,
        y1: h,
        numcomps: 4,
        color_space: jpeg2k::ColorSpace::Srgb,
        comps,
        icc_profile_buf: Vec::new(),
        icc_profile_is_cielab: false,
    })
    .encode_jp2(
        jpeg2k::EncodeParameters::new()
            .num_resolutions(2)
            .layer_rate(0.0),
    )
    .unwrap()
}

#[test]
fn jpeg2000_refuses_nonzero_origin() {
    // The SIZ grid origin also fixes every component origin, so refusing it is
    // the guard that keeps a nonzero origin from being absorbed by sampling.
    let mut input = RGB_J2K.to_vec();
    input[19] = 1;
    input[23] = 1;
    assert!(decode(&input, ImageBudget::default()).is_none());
}

#[test]
fn jpeg2000_refuses_subsampled_components() {
    for (dx, dy) in [(2, 1), (2, 2)] {
        let input = subsampled_jp2(dx, dy);
        assert!(
            decode(&input, ImageBudget::default()).is_none(),
            "subsampling {dx}x{dy}"
        );
    }
}

#[test]
fn jpeg2000_refuses_signed_samples() {
    assert!(decode(&signed_j2k(), ImageBudget::default()).is_none());
    assert!(decode(&signed_alpha_jp2(), ImageBudget::default()).is_none());
}

#[test]
fn jpeg2000_refuses_unsupported_colorspaces() {
    for enumcs in [18u32, 12, 14] {
        let mut input = RGB_JP2.to_vec();
        let colr = input.windows(4).position(|w| w == b"colr").unwrap();
        input[colr + 7..colr + 11].copy_from_slice(&enumcs.to_be_bytes());
        assert!(
            decode(&input, ImageBudget::default()).is_none(),
            "colourspace {enumcs}"
        );
    }
}

fn cod_transform(output: &[u8]) -> u8 {
    let cod = output.windows(2).position(|w| w == [0xff, 0x52]).unwrap();
    output[cod + 13]
}

#[test]
fn jpeg2000_transform_is_independent_of_lossless() {
    use crate::save::{Raster, SaveOptions};
    let (w, h) = (64, 64);
    let mut random = 0x1234_5678u32;
    let rgba: Vec<u8> = (0..w * h)
        .flat_map(|_| {
            let mut next = || {
                random ^= random << 13;
                random ^= random >> 17;
                random ^= random << 5;
                random as u8
            };
            [next(), next(), next(), 255]
        })
        .collect();
    let doc = pictura_core::Document::from_rgba("transform", w, h, &rgba);
    let raster = Raster::from_document(&doc).unwrap();
    let encode_with = |lossless: bool, wavelet: u8| {
        let options = SaveOptions {
            jpeg2000_explicit: true,
            jpeg2000_lossless: lossless,
            jpeg2000_wavelet: wavelet,
            ..SaveOptions::default()
        };
        super::write::document(&doc, &raster, None, false, &options).unwrap()
    };
    let reversible_lossless = encode_with(true, 1);
    assert_eq!(cod_transform(&reversible_lossless), 1);
    assert_eq!(
        decode(&reversible_lossless, ImageBudget::default())
            .unwrap()
            .0,
        rgba
    );
    let irreversible_lossless = encode_with(true, 2);
    assert_eq!(cod_transform(&irreversible_lossless), 0);
    assert_ne!(
        decode(&irreversible_lossless, ImageBudget::default())
            .unwrap()
            .0,
        rgba
    );
    let reversible_lossy = encode_with(false, 1);
    assert_eq!(cod_transform(&reversible_lossy), 1);
    assert_ne!(
        decode(&reversible_lossy, ImageBudget::default()).unwrap().0,
        rgba
    );
    assert_eq!(cod_transform(&encode_with(true, 0)), 1);
    assert_eq!(cod_transform(&encode_with(false, 0)), 0);
}
