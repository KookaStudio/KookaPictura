use super::{pcx, Raster};
use pictura_core::Document;

fn raster(rgba: &[u8], width: u32, height: u32) -> Raster {
    Raster::from_document(&Document::from_rgba("pcx", width, height, rgba)).expect("raster")
}

// Read one unpadded RGB row independently of the production decoder.
fn rgb_row(bytes: &[u8], width: usize) -> Vec<u8> {
    let stride = u16::from_le_bytes([bytes[66], bytes[67]]) as usize;
    let mut row = Vec::new();
    let mut at = 128;
    while row.len() < stride * 3 {
        let token = bytes[at];
        at += 1;
        let (count, value) = if token & 0xC0 == 0xC0 {
            let value = bytes[at];
            at += 1;
            ((token & 0x3F) as usize, value)
        } else {
            (1, token)
        };
        row.extend(std::iter::repeat_n(value, count));
    }
    let mut rgb = Vec::new();
    for x in 0..width {
        rgb.extend_from_slice(&[row[x], row[stride + x], row[2 * stride + x]]);
    }
    rgb
}

#[test]
fn pcx_write_rgb() {
    let r = raster(&[255, 0, 0, 0, 20, 40, 60, 255], 2, 1);
    let bytes = pcx::write(&r, None).expect("encode");
    assert_eq!((bytes[0], bytes[2], bytes[3], bytes[65]), (10, 1, 8, 3));
    assert_eq!(rgb_row(&bytes, 2), [255, 255, 255, 20, 40, 60]);
}

#[test]
fn pcx_write_deterministic() {
    let r = raster(&[2, 3, 4, 255, 5, 6, 7, 255], 2, 1);
    assert_eq!(pcx::write(&r, None).unwrap(), pcx::write(&r, None).unwrap());
}

#[test]
fn pcx_write_limits() {
    let mut r = raster(&[0, 0, 0, 255], 1, 1);
    r.width = 65_536;
    assert!(pcx::write(&r, None).is_err());
    r.width = 0;
    assert!(pcx::write(&r, None).is_err());
}

#[test]
fn pcx_write_indexed() {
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
    let bytes = pcx::write(&r, None).expect("encode indexed");
    assert_eq!((bytes[3], bytes[65]), (4, 1));
    assert_eq!(&bytes[19..25], &[10, 20, 30, 40, 50, 60]);
    assert_eq!(bytes[128], 0x12);
    r.rgba[0] = 99;
    let bytes = pcx::write(&r, None).expect("encode changed composite");
    assert_eq!(bytes[65], 3);
    assert_eq!(rgb_row(&bytes, 2)[0], 99);
}

#[test]
fn pcx_write_grayscale() {
    let mut r = raster(&[20, 20, 20, 255, 40, 40, 40, 255], 2, 1);
    r.mode = pictura_core::ColorMode::Grayscale;
    let bytes = pcx::write(&r, None).expect("encode grayscale");
    assert_eq!((bytes[3], bytes[65], bytes[68]), (8, 1, 2));
    assert_eq!(&bytes[128..130], &[20, 40]);
    assert_eq!(bytes[bytes.len() - 769], 12);
    assert_eq!(
        &bytes[bytes.len() - 768 + 3 * 20..bytes.len() - 768 + 3 * 21],
        &[20, 20, 20]
    );
}

#[test]
fn pcx_guarded_save_preserves_existing_destination() {
    let dir = std::env::temp_dir().join(format!("pictura-pcx-guard-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let path = dir.join("image.pcx");
    std::fs::write(&path, b"existing").unwrap();
    let doc = Document::from_rgba("pcx", 1, 1, &[1, 2, 3, 255]);
    let guard = || false;
    assert!(super::save_document_with_jpeg_guarded(
        super::SaveKind::Pcx,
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

#[test]
fn pcx_writes_lossless_low_depth_and_wide_packed_rows() {
    let mut mono = raster(&[0, 0, 0, 255, 255, 255, 255, 255], 2, 1);
    let mut palette = [0u8; 768];
    palette[1] = 255;
    palette[257] = 255;
    palette[513] = 255;
    mono.palette = Some(palette);
    mono.indices = Some(vec![0, 1]);
    let encoded = pcx::write(&mono, None).unwrap();
    assert_eq!((encoded[3], encoded[65]), (1, 1));
    assert_eq!(
        crate::decode_pcx(&encoded, crate::ImageBudget::default())
            .unwrap()
            .rgba,
        mono.rgba
    );

    let mut cga = raster(
        &[
            0, 0, 0, 255, 0, 170, 0, 255, 170, 0, 0, 255, 170, 85, 0, 255,
        ],
        4,
        1,
    );
    let mut palette = [0u8; 768];
    for (i, [r, g, b]) in [[0, 0, 0], [0, 170, 0], [170, 0, 0], [170, 85, 0]]
        .into_iter()
        .enumerate()
    {
        palette[i] = r;
        palette[256 + i] = g;
        palette[512 + i] = b;
    }
    cga.palette = Some(palette);
    cga.indices = Some(vec![0, 1, 2, 3]);
    let encoded = pcx::write(&cga, None).unwrap();
    assert_eq!((encoded[1], encoded[3], encoded[65]), (3, 2, 1));
    assert_eq!(
        crate::decode_pcx(&encoded, crate::ImageBudget::default())
            .unwrap()
            .rgba,
        cga.rgba
    );

    let mut wide = raster(&vec![255; 65_536 * 4], 65_536, 1);
    wide.palette = mono.palette;
    wide.indices = Some(vec![1; 65_536]);
    let encoded = pcx::write(&wide, None).unwrap();
    assert_eq!(encoded[3], 1);
    assert_eq!(u16::from_le_bytes([encoded[66], encoded[67]]), 8192);
}

#[test]
fn pcx_writes_vga_palette_for_large_indices() {
    let mut r = raster(&[10, 20, 30, 255, 40, 50, 60, 255], 2, 1);
    let mut palette = [0u8; 768];
    for (i, [red, green, blue]) in [(17, [10, 20, 30]), (200, [40, 50, 60])] {
        palette[i] = red;
        palette[256 + i] = green;
        palette[512 + i] = blue;
    }
    r.palette = Some(palette);
    r.indices = Some(vec![17, 200]);
    let bytes = pcx::write(&r, None).unwrap();
    assert_eq!((bytes[3], bytes[65]), (8, 1));
    assert_eq!(bytes[bytes.len() - 769], 12);
    assert_eq!(&bytes[128..131], &[17, 0xC1, 200]);
    let palette = bytes.len() - 768;
    assert_eq!(
        &bytes[palette + 17 * 3..palette + 17 * 3 + 3],
        &[10, 20, 30]
    );
    assert_eq!(
        &bytes[palette + 200 * 3..palette + 200 * 3 + 3],
        &[40, 50, 60]
    );
    assert_eq!(
        crate::decode_pcx(&bytes, crate::ImageBudget::default())
            .unwrap()
            .rgba,
        r.rgba
    );
}

#[test]
fn pcx_preserves_unused_palette_entries_and_declared_count() {
    let mut r = raster(&[10, 20, 30, 255], 1, 1);
    let mut palette = [0u8; 768];
    palette[1] = 10;
    palette[257] = 20;
    palette[513] = 30;
    palette[200] = 99;
    r.palette = Some(palette);
    r.indices = Some(vec![1]);
    let bytes = pcx::write(&r, Some(2)).unwrap();
    assert_eq!(bytes[3], 8);
    assert_eq!(bytes[bytes.len() - 768 + 200 * 3], 99);
    r.palette.as_mut().unwrap()[200] = 0;
    assert_eq!(pcx::write(&r, Some(256)).unwrap()[3], 8);
}
