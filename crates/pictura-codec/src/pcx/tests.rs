use super::{decode_pcx, PcxError};
use crate::ImageBudget;

fn budget() -> ImageBudget {
    ImageBudget {
        max_dimension: 1024,
        max_alloc_bytes: 1024 * 1024,
        max_document_bytes: 1024 * 1024,
        max_tiled_bytes: 1024 * 1024,
    }
}

fn header(width: u16, height: u16, bits: u8, planes: u8, stride: u16) -> Vec<u8> {
    let mut out = vec![0; 128];
    out[0] = 10;
    out[1] = 5;
    out[2] = 1;
    out[3] = bits;
    out[8..10].copy_from_slice(&(width - 1).to_le_bytes());
    out[10..12].copy_from_slice(&(height - 1).to_le_bytes());
    out[65] = planes;
    out[66..68].copy_from_slice(&stride.to_le_bytes());
    out
}

#[test]
fn pcx_read_rgb() {
    let mut bytes = header(2, 1, 8, 3, 2);
    // The run spans red and green planes within the scanline.
    bytes.extend_from_slice(&[0xC3, 7, 9, 11, 13]);
    let image = decode_pcx(&bytes, budget()).expect("RGB scanline");
    assert_eq!((image.width, image.height), (2, 1));
    assert_eq!(image.rgba, [7, 7, 11, 255, 7, 9, 13, 255]);
}

#[test]
fn pcx_refuse_malformed() {
    let mut bytes = header(2, 1, 8, 3, 2);
    bytes.push(0xC3);
    assert!(decode_pcx(&bytes, budget()).is_err());
    assert!(decode_pcx(&bytes[..100], budget()).is_err());
    bytes[66..68].copy_from_slice(&0u16.to_le_bytes());
    assert!(decode_pcx(&bytes, budget()).is_err());
    let bytes = header(2, 1, 8, 3, 2);
    let mut small = budget();
    small.max_dimension = 1;
    assert!(decode_pcx(&bytes, small).is_err());
}

#[test]
fn pcx_refuse_fourth_plane() {
    let mut bytes = header(2, 1, 8, 4, 2);
    bytes.extend_from_slice(&[1, 2, 3, 4, 5, 6, 7, 8]);
    assert!(matches!(
        decode_pcx(&bytes, budget()),
        Err(PcxError::Unsupported(_))
    ));
}

#[test]
fn pcx_rgb_raw_with_origin_and_padding() {
    let mut bytes = header(3, 1, 8, 3, 4);
    bytes[2] = 0;
    bytes[4..6].copy_from_slice(&5u16.to_le_bytes());
    bytes[6..8].copy_from_slice(&9u16.to_le_bytes());
    bytes[8..10].copy_from_slice(&7u16.to_le_bytes());
    bytes[10..12].copy_from_slice(&9u16.to_le_bytes());
    bytes.extend_from_slice(&[1, 2, 3, 99, 4, 5, 6, 99, 7, 8, 9, 99]);
    let image = decode_pcx(&bytes, budget()).expect("raw RGB");
    assert_eq!((image.width, image.height), (3, 1));
    assert_eq!(image.rgba, [1, 4, 7, 255, 2, 5, 8, 255, 3, 6, 9, 255]);
}

#[test]
fn pcx_read_indexed() {
    let mut bytes = header(3, 1, 4, 1, 2);
    bytes[16..22].copy_from_slice(&[0, 0, 0, 255, 0, 0]);
    bytes[22..28].copy_from_slice(&[0, 255, 0, 0, 0, 255]);
    bytes.extend_from_slice(&[0x12, 0x30]);
    let image = decode_pcx(&bytes, budget()).expect("packed indexed");
    assert_eq!(image.rgba, [255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255]);
}

#[test]
fn pcx_read_vga_gray() {
    let mut bytes = header(2, 1, 8, 1, 2);
    bytes[68..70].copy_from_slice(&1u16.to_le_bytes());
    bytes.extend_from_slice(&[1, 0xC1, 200]);
    bytes.push(12);
    let mut palette = [0u8; 768];
    palette[3..6].copy_from_slice(&[10, 20, 30]);
    palette[600..603].copy_from_slice(&[40, 50, 60]);
    bytes.extend_from_slice(&palette);
    let image = decode_pcx(&bytes, budget()).expect("VGA indexed");
    assert_eq!(image.rgba, [10, 20, 30, 255, 40, 50, 60, 255]);
}

#[test]
fn pcx_one_bit_planar_indices_have_little_endian_planes() {
    let mut bytes = header(2, 1, 1, 4, 2);
    bytes[19..22].copy_from_slice(&[200, 10, 20]);
    bytes[28..31].copy_from_slice(&[30, 40, 210]);
    bytes.extend_from_slice(&[0x80, 0, 0, 0, 0x40, 0, 0, 0]);
    let image = decode_pcx(&bytes, budget()).expect("planar indexed");
    assert_eq!(image.rgba, [200, 10, 20, 255, 30, 40, 210, 255]);
}

#[test]
fn pcx_grayscale_without_palette_uses_ramp() {
    let mut bytes = header(2, 1, 8, 1, 2);
    bytes[68..70].copy_from_slice(&2u16.to_le_bytes());
    bytes.extend_from_slice(&[10, 20]);
    let image = decode_pcx(&bytes, budget()).expect("gray");
    assert_eq!(image.rgba, [10, 10, 10, 255, 20, 20, 20, 255]);
}

#[test]
fn pcx_read_legacy_palettes() {
    let mut bytes = header(4, 1, 2, 1, 2);
    bytes[1] = 3;
    bytes[16] = 0;
    bytes[19] = 0;
    bytes.extend_from_slice(&[0x1B, 0]);
    let image = decode_pcx(&bytes, budget()).expect("CGA palette 0");
    assert_eq!(
        image.rgba,
        [0, 0, 0, 255, 0, 170, 0, 255, 170, 0, 0, 255, 170, 85, 0, 255]
    );
}

#[test]
fn pcx_version_three_ega_uses_hardware_palette() {
    let mut bytes = header(2, 1, 1, 3, 2);
    bytes[1] = 3;
    bytes[16..64].fill(42);
    bytes.extend_from_slice(&[0x80, 0, 0, 0, 0x40, 0]);
    let image = decode_pcx(&bytes, budget()).expect("EGA palette");
    assert_eq!(image.rgba, [0, 0, 170, 255, 170, 0, 0, 255]);
}

#[test]
fn pcx_monochrome_header_palette() {
    let mut bytes = header(2, 1, 1, 1, 2);
    bytes[16..22].copy_from_slice(&[11, 22, 33, 111, 122, 133]);
    bytes.extend_from_slice(&[0x40, 0]);
    let image = decode_pcx(&bytes, budget()).expect("monochrome");
    assert_eq!(image.rgba, [11, 22, 33, 255, 111, 122, 133, 255]);
}

#[test]
fn pcx_version_two_header_palette() {
    let mut bytes = header(2, 1, 4, 1, 2);
    bytes[1] = 2;
    bytes[19..22].copy_from_slice(&[50, 60, 70]);
    bytes[22..25].copy_from_slice(&[80, 90, 100]);
    bytes.extend_from_slice(&[0x12, 0]);
    let image = decode_pcx(&bytes, budget()).expect("version two");
    assert_eq!(image.rgba, [50, 60, 70, 255, 80, 90, 100, 255]);
}

#[test]
fn pcx_version_three_monochrome() {
    let mut bytes = header(2, 1, 1, 1, 2);
    bytes[1] = 3;
    bytes[16..64].fill(42);
    bytes.extend_from_slice(&[0x40, 0]);
    let image = decode_pcx(&bytes, budget()).expect("monochrome");
    assert_eq!(image.rgba, [0, 0, 0, 255, 255, 255, 255, 255]);
}

#[test]
fn pcx_grayscale_pixel_marker_is_not_a_palette() {
    let mut bytes = header(800, 1, 8, 1, 800);
    bytes[2] = 0;
    bytes[68..70].copy_from_slice(&2u16.to_le_bytes());
    let mut pixels = vec![7; 800];
    pixels[31] = 12;
    bytes.extend_from_slice(&pixels);
    let image = decode_pcx(&bytes, budget()).expect("palette-free grayscale");
    assert_eq!(image.rgba.len(), 800 * 4);
    for (sample, pixel) in pixels.iter().zip(image.rgba.as_chunks::<4>().0) {
        assert_eq!(pixel, &[*sample, *sample, *sample, 255]);
    }
}

#[test]
fn pcx_reads_pillow_fixtures() {
    let expected = [
        255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 10, 20, 30, 255,
    ];
    for bytes in [
        &include_bytes!("../../tests/fixtures/pcx_rgb.pcx")[..],
        &include_bytes!("../../tests/fixtures/pcx_indexed.pcx")[..],
    ] {
        let image = decode_pcx(bytes, budget()).expect("Pillow fixture");
        assert_eq!((image.width, image.height), (2, 2));
        assert_eq!(image.rgba, expected);
    }
}

#[test]
fn pcx_multibit_planes_use_successive_low_to_high_groups() {
    let mut four = header(2, 1, 2, 2, 2);
    four[2] = 0;
    four[16 + 9 * 3..16 + 10 * 3].copy_from_slice(&[10, 20, 30]);
    four[16 + 6 * 3..16 + 7 * 3].copy_from_slice(&[40, 50, 60]);
    four.extend_from_slice(&[0x60, 0, 0x90, 0]);
    assert_eq!(
        decode_pcx(&four, budget()).unwrap().rgba,
        [10, 20, 30, 255, 40, 50, 60, 255]
    );
    for (bits, planes, data, first) in [
        (2, 3, vec![0x30, 0, 0x60, 0, 0x90, 0], 0x24),
        (2, 4, vec![0x30, 0, 0x60, 0, 0x90, 0, 0xC0, 0], 0xE4),
        (4, 2, vec![0x4B, 0, 0xE1, 0], 0xE4),
    ] {
        let mut bytes = header(2, 1, bits, planes, 2);
        bytes[2] = 0;
        bytes.extend_from_slice(&data);
        bytes.push(12);
        let mut palette = [0u8; 768];
        palette[first * 3..first * 3 + 3].copy_from_slice(&[1, 2, 3]);
        palette[0x1B * 3..0x1B * 3 + 3].copy_from_slice(&[4, 5, 6]);
        bytes.extend_from_slice(&palette);
        assert_eq!(
            decode_pcx(&bytes, budget()).unwrap().rgba,
            [1, 2, 3, 255, 4, 5, 6, 255]
        );
    }
}

#[test]
fn pcx_explicit_palettes_take_precedence_even_when_black_or_gray_flagged() {
    let mut black = header(1, 1, 4, 1, 2);
    black[1] = 2;
    black.extend_from_slice(&[0x10, 0]);
    assert_eq!(decode_pcx(&black, budget()).unwrap().rgba, [0, 0, 0, 255]);
    let mut color = header(1, 1, 8, 1, 2);
    color[68..70].copy_from_slice(&2u16.to_le_bytes());
    color.extend_from_slice(&[1, 0]);
    color.push(12);
    let mut palette = [0u8; 768];
    palette[3..6].copy_from_slice(&[10, 20, 30]);
    color.extend_from_slice(&palette);
    assert_eq!(
        decode_pcx(&color, budget()).unwrap().rgba,
        [10, 20, 30, 255]
    );
}

#[test]
fn pcx_default_palettes_are_selected_by_version() {
    let mut ega = header(2, 1, 1, 2, 2);
    ega[1] = 3;
    ega[16] = 0;
    ega[19] = 0;
    ega.extend_from_slice(&[0x80, 0, 0x40, 0]);
    assert_eq!(
        decode_pcx(&ega, budget()).unwrap().rgba,
        [0, 170, 0, 255, 170, 0, 0, 255]
    );
    let mut mono = header(2, 1, 1, 1, 2);
    mono[1] = 0;
    mono.extend_from_slice(&[0x40, 0]);
    assert_eq!(
        decode_pcx(&mono, budget()).unwrap().rgba,
        [0, 0, 0, 255, 255, 255, 255, 255]
    );
}

#[test]
fn pcx_refuses_undocumented_planes_borrowed_palette_and_combined_budget() {
    let mut planes = header(1, 1, 1, 5, 2);
    planes.extend_from_slice(&[0; 10]);
    assert!(matches!(
        decode_pcx(&planes, budget()),
        Err(PcxError::Unsupported(_))
    ));

    let mut truncated = header(1, 1, 8, 1, 2);
    truncated[68] = 1;
    truncated.push(0xC1);
    truncated.push(12);
    truncated.extend_from_slice(&[0; 768]);
    assert!(decode_pcx(&truncated, budget()).is_err());

    let mut rgb = header(1, 1, 8, 3, 2);
    rgb.extend_from_slice(&[0; 6]);
    let mut small = budget();
    small.max_alloc_bytes = 4;
    assert!(matches!(decode_pcx(&rgb, small), Err(PcxError::Budget)));
}
