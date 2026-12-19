use super::{iff, Raster};
use pictura_core::Document;

fn raster(rgba: &[u8], width: u32, height: u32) -> Raster {
    Raster::from_document(&Document::from_rgba("iff", width, height, rgba)).expect("raster")
}

fn budget() -> crate::ImageBudget {
    crate::ImageBudget::default()
}

fn indexed_raster() -> Raster {
    let mut r = raster(&[10, 20, 30, 255, 40, 50, 60, 255], 2, 1);
    let mut palette = [0u8; 768];
    palette[1] = 10;
    palette[257] = 20;
    palette[513] = 30;
    palette[2] = 40;
    palette[258] = 50;
    palette[514] = 60;
    r.palette = Some(palette);
    r.indices = Some(vec![1, 2]);
    r
}

#[test]
fn iff_write_indexed_preserves_palette() {
    let r = indexed_raster();
    let bytes = iff::write(&r, None).expect("encode indexed");
    assert_eq!(&bytes[..4], b"FORM");
    assert_eq!(&bytes[8..12], b"ILBM");
    let image = crate::decode_iff(&bytes, budget()).expect("decode");
    assert_eq!((image.width, image.height), (2, 1));
    assert_eq!(image.rgba, r.rgba);
    match image.native.expect("indexed native") {
        crate::IffNative::Indexed {
            indices,
            palette,
            color_count,
        } => {
            assert_eq!(indices, [1, 2]);
            assert_eq!(color_count, 4);
            assert_eq!(&palette[1..3], &[10, 40]);
            assert_eq!(&palette[257..259], &[20, 50]);
            assert_eq!(&palette[513..515], &[30, 60]);
        }
    }
}

#[test]
fn iff_write_grayscale() {
    let mut r = raster(&[20, 20, 20, 255, 40, 40, 40, 255], 2, 1);
    r.mode = pictura_core::ColorMode::Grayscale;
    let bytes = iff::write(&r, None).expect("encode grayscale");
    // BMHD starts after FORM+ILBM headers and its 8-byte chunk header.
    assert_eq!(bytes[28], 8);
    let image = crate::decode_iff(&bytes, budget()).expect("decode");
    assert_eq!(image.rgba, [20, 20, 20, 255, 40, 40, 40, 255]);
    match image.native.expect("grayscale indexed native") {
        crate::IffNative::Indexed { indices, .. } => assert_eq!(indices, [20, 40]),
    }
}

#[test]
fn iff_write_rgb_exact_palette() {
    let r = raster(
        &[
            255, 0, 0, 255, 0, 255, 0, 255, 0, 0, 255, 255, 10, 20, 30, 255,
        ],
        2,
        2,
    );
    let bytes = iff::write(&r, None).expect("encode RGB exact");
    assert_eq!(bytes[28], 2);
    let image = crate::decode_iff(&bytes, budget()).expect("decode");
    assert_eq!(image.rgba, r.rgba);
    match image.native.expect("indexed native") {
        crate::IffNative::Indexed { color_count, .. } => assert_eq!(color_count, 4),
    }
    // Editing the composite falls back to a fresh palette instead of stale indices.
    let mut changed = r;
    changed.rgba[0] = 99;
    let bytes = iff::write(&changed, None).expect("encode changed");
    let image = crate::decode_iff(&bytes, budget()).expect("decode changed");
    assert_eq!(image.rgba[0], 99);
}

#[test]
fn iff_write_rgb_transparency_over_white() {
    let r = raster(&[255, 0, 0, 0, 20, 40, 60, 255], 2, 1);
    let bytes = iff::write(&r, None).expect("encode transparent");
    let image = crate::decode_iff(&bytes, budget()).expect("decode");
    assert_eq!(image.rgba, [255, 255, 255, 255, 20, 40, 60, 255]);
}

#[test]
fn iff_write_rgb_quantizes_over_256() {
    let mut rgba = Vec::new();
    for y in 0..32u32 {
        for x in 0..32u32 {
            rgba.extend_from_slice(&[(x * 8) as u8, (y * 8) as u8, ((x + y) * 4) as u8, 255]);
        }
    }
    let r = raster(&rgba, 32, 32);
    let bytes = iff::write(&r, None).expect("encode quantized");
    let image = crate::decode_iff(&bytes, budget()).expect("decode");
    assert_eq!((image.width, image.height), (32, 32));
    assert_eq!(image.rgba.len(), 32 * 32 * 4);
    assert!(image
        .rgba
        .as_chunks::<4>()
        .0
        .iter()
        .all(|pixel| pixel[3] == 255));
    let mut colors = std::collections::HashSet::new();
    for pixel in image.rgba.as_chunks::<4>().0 {
        colors.insert([pixel[0], pixel[1], pixel[2]]);
    }
    assert!(colors.len() <= 256);
}

#[test]
fn iff_write_limits() {
    let mut r = raster(&[0, 0, 0, 255], 1, 1);
    r.width = 65_536;
    assert!(iff::write(&r, None).is_err());
    r.width = 0;
    assert!(iff::write(&r, None).is_err());
    let mut short = raster(&[0, 0, 0, 255], 1, 1);
    short.rgba.clear();
    assert!(iff::write(&short, None).is_err());
}

#[test]
fn iff_write_deterministic() {
    let r = raster(&[2, 3, 4, 255, 5, 6, 7, 255], 2, 1);
    assert_eq!(iff::write(&r, None).unwrap(), iff::write(&r, None).unwrap());
}

#[test]
fn iff_guarded_save_preserves_existing_destination() {
    let dir = std::env::temp_dir().join(format!("pictura-iff-guard-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("image.iff");
    std::fs::write(&path, b"existing").unwrap();
    let doc = Document::from_rgba("iff", 1, 1, &[1, 2, 3, 255]);
    let guard = || false;
    assert!(super::save_document_with_jpeg_guarded(
        super::SaveKind::Iff,
        &doc,
        &super::SaveOptions::default(),
        &path,
        None,
        Some(&guard)
    )
    .is_err());
    assert_eq!(std::fs::read(&path).unwrap(), b"existing");
    let _ = std::fs::remove_dir_all(dir);
}
