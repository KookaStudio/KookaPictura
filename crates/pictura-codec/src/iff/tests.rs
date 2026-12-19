use super::{decode_iff, IffError, IffNative};
use crate::ImageBudget;

fn budget() -> ImageBudget {
    ImageBudget::default()
}

fn chunk(id: &[u8; 4], data: &[u8]) -> Vec<u8> {
    let mut out = id.to_vec();
    out.extend_from_slice(&(data.len() as u32).to_be_bytes());
    out.extend_from_slice(data);
    if !data.len().is_multiple_of(2) {
        out.push(0);
    }
    out
}

fn bmhd(
    width: u16,
    height: u16,
    planes: u8,
    masking: u8,
    compression: u8,
    transparent: u16,
) -> Vec<u8> {
    let mut out = Vec::with_capacity(20);
    out.extend_from_slice(&width.to_be_bytes());
    out.extend_from_slice(&height.to_be_bytes());
    out.extend_from_slice(&0i16.to_be_bytes());
    out.extend_from_slice(&0i16.to_be_bytes());
    out.push(planes);
    out.push(masking);
    out.push(compression);
    out.push(0);
    out.extend_from_slice(&transparent.to_be_bytes());
    out.push(1);
    out.push(1);
    out.extend_from_slice(&(width as i16).to_be_bytes());
    out.extend_from_slice(&(height as i16).to_be_bytes());
    out
}

fn iff_file(form_type: &[u8; 4], chunks: &[(&[u8; 4], Vec<u8>)]) -> Vec<u8> {
    let mut payload = form_type.to_vec();
    for (id, data) in chunks {
        payload.extend_from_slice(&chunk(id, data));
    }
    let mut out = b"FORM".to_vec();
    out.extend_from_slice(&(payload.len() as u32).to_be_bytes());
    out.extend_from_slice(&payload);
    out
}

fn planar(rows: &[Vec<u16>], width: usize, planes: u8, mask: Option<&[Vec<bool>]>) -> Vec<u8> {
    let rowbytes = width.div_ceil(16) * 2;
    let mut out = Vec::new();
    for (y, row) in rows.iter().enumerate() {
        for plane in 0..usize::from(planes) {
            let mut bits = vec![0u8; rowbytes];
            for x in 0..width {
                if (row[x] >> plane) & 1 != 0 {
                    bits[x / 8] |= 0x80 >> (x % 8);
                }
            }
            out.extend_from_slice(&bits);
        }
        if let Some(mask) = mask {
            let mut bits = vec![0u8; rowbytes];
            for x in 0..width {
                if mask[y][x] {
                    bits[x / 8] |= 0x80 >> (x % 8);
                }
            }
            out.extend_from_slice(&bits);
        }
    }
    out
}

fn palette4() -> Vec<u8> {
    [255, 0, 0, 0, 255, 0, 0, 0, 255, 10, 20, 30].to_vec()
}

fn pixel(rgba: &[u8], width: usize, x: usize, y: usize) -> [u8; 4] {
    let at = (y * width + x) * 4;
    [rgba[at], rgba[at + 1], rgba[at + 2], rgba[at + 3]]
}

#[test]
fn iff_read_indexed_fixture() {
    let bmhd = bmhd(4, 1, 2, 0, 1, 0);
    let cmap = palette4();
    // Plane 0: literal with a 128 no-op first; plane 1: repeat of two 0x30
    // bytes, whose second byte is padding beyond the four pixels.
    let body = vec![0x80, 0x01, 0x50, 0x00, 0xFF, 0x30];
    let bytes = iff_file(
        b"ILBM",
        &[
            (b"BMHD", bmhd),
            (b"CMAP", cmap),
            (b"JUNK", vec![1, 2, 3, 4]),
            (b"BODY", body),
        ],
    );
    let image = decode_iff(&bytes, budget()).expect("indexed ILBM");
    assert_eq!((image.width, image.height), (4, 1));
    let expected = [
        [255, 0, 0, 255],
        [0, 255, 0, 255],
        [0, 0, 255, 255],
        [10, 20, 30, 255],
    ];
    for (x, color) in expected.into_iter().enumerate() {
        assert_eq!(pixel(&image.rgba, 4, x, 0), color);
    }
    match image.native.expect("opaque indexed native") {
        IffNative::Indexed {
            indices,
            palette,
            color_count,
        } => {
            assert_eq!(indices, [0, 1, 2, 3]);
            assert_eq!(color_count, 4);
            assert_eq!(&palette[..4], &[255, 0, 0, 10]);
            assert_eq!(&palette[256..260], &[0, 255, 0, 20]);
            assert_eq!(&palette[512..516], &[0, 0, 255, 30]);
        }
    }
}

#[test]
fn iff_reads_generated_indexed_fixture() {
    let bytes = include_bytes!("../../tests/fixtures/iff_indexed.iff");
    let image = decode_iff(bytes, budget()).expect("generated indexed fixture");
    assert_eq!((image.width, image.height), (4, 2));
    let indices = [0u8, 1, 2, 3, 4, 5, 6, 7];
    for (i, &index) in indices.iter().enumerate() {
        let (x, y) = (i % 4, i / 4);
        let n = usize::from(index);
        assert_eq!(
            pixel(&image.rgba, 4, x, y),
            [
                (n * 17) as u8,
                ((n * 37) % 256) as u8,
                ((n * 53) % 256) as u8,
                255
            ]
        );
    }
    match image.native.expect("indexed native") {
        IffNative::Indexed {
            indices: decoded,
            color_count,
            ..
        } => {
            assert_eq!(decoded, indices);
            assert_eq!(color_count, 16);
        }
    }
}

#[test]
fn iff_read_uncompressed_and_padding() {
    let rows = vec![vec![0u16, 1, 2], vec![3, 2, 1]];
    let mut body = planar(&rows, 3, 2, None);
    // Set padding bits beyond the three pixels; they must not become pixels.
    for row in body.chunks_mut(4) {
        row[1] = 0xFF;
        row[3] = 0xFF;
    }
    let bytes = iff_file(
        b"ILBM",
        &[
            (b"BMHD", bmhd(3, 2, 2, 0, 0, 0)),
            (b"CMAP", palette4()),
            (b"BODY", body),
        ],
    );
    let image = decode_iff(&bytes, budget()).expect("uncompressed ILBM");
    assert_eq!((image.width, image.height), (3, 2));
    let colors = [
        [255, 0, 0, 255],
        [0, 255, 0, 255],
        [0, 0, 255, 255],
        [10, 20, 30, 255],
    ];
    for y in 0..2 {
        for x in 0..3 {
            assert_eq!(pixel(&image.rgba, 3, x, y), colors[usize::from(rows[y][x])]);
        }
    }
}

#[test]
fn iff_read_ehb_fixture() {
    let bytes = include_bytes!("../../tests/fixtures/iff_ehb.iff");
    let image = decode_iff(bytes, budget()).expect("EHB fixture");
    let base = |i: usize| [(i * 7) as u8, (255 - i * 5) as u8, (i * 3) as u8, 255];
    let half = |i: usize| {
        let [r, g, b, _] = base(i);
        [r >> 1, g >> 1, b >> 1, 255]
    };
    assert_eq!(pixel(&image.rgba, 4, 0, 0), base(0));
    assert_eq!(pixel(&image.rgba, 4, 1, 0), base(1));
    assert_eq!(pixel(&image.rgba, 4, 2, 0), half(0));
    assert_eq!(pixel(&image.rgba, 4, 3, 0), half(1));
    assert_eq!(pixel(&image.rgba, 4, 0, 1), base(31));
    assert_eq!(pixel(&image.rgba, 4, 1, 1), half(31));
    assert_eq!(pixel(&image.rgba, 4, 2, 1), base(2));
    assert_eq!(pixel(&image.rgba, 4, 3, 1), base(3));
    match image.native.expect("EHB native") {
        IffNative::Indexed {
            palette,
            color_count,
            ..
        } => {
            assert_eq!(color_count, 64);
            assert_eq!(palette[32], 0);
            assert_eq!(palette[256 + 32], 127);
            assert_eq!(palette[512 + 32], 0);
            assert_eq!(palette[33], 3);
        }
    }
}

#[test]
fn iff_read_ham6_fixture() {
    let bytes = include_bytes!("../../tests/fixtures/iff_ham6.iff");
    let image = decode_iff(bytes, budget()).expect("HAM6 fixture");
    assert_eq!((image.width, image.height), (4, 2));
    assert!(image.native.is_none());
    let expected = [
        [
            [255, 0, 0, 255],
            [255, 0, 0, 255],
            [255, 0, 255, 255],
            [136, 0, 255, 255],
        ],
        [
            [0, 255, 0, 255],
            [0, 68, 0, 255],
            [255, 68, 0, 255],
            [255, 255, 0, 255],
        ],
    ];
    for (y, row) in expected.into_iter().enumerate() {
        for (x, color) in row.into_iter().enumerate() {
            assert_eq!(pixel(&image.rgba, 4, x, y), color);
        }
    }
}

#[test]
fn iff_read_ham8_fixture() {
    let bytes = include_bytes!("../../tests/fixtures/iff_ham8.iff");
    let image = decode_iff(bytes, budget()).expect("HAM8 fixture");
    assert_eq!((image.width, image.height), (4, 1));
    assert!(image.native.is_none());
    let expected = [
        [10, 20, 30, 255],
        [10, 20, 170, 255],
        [255, 20, 170, 255],
        [255, 4, 170, 255],
    ];
    for (x, color) in expected.into_iter().enumerate() {
        assert_eq!(pixel(&image.rgba, 4, x, 0), color);
    }
}

#[test]
fn iff_mask_plane_and_transparent_color_set_alpha() {
    let rows = vec![vec![0u16, 1, 2]];
    let mask = vec![vec![true, false, true]];
    let masked = iff_file(
        b"ILBM",
        &[
            (b"BMHD", bmhd(3, 1, 2, 1, 0, 0)),
            (b"CMAP", palette4()),
            (b"BODY", planar(&rows, 3, 2, Some(&mask))),
        ],
    );
    let image = decode_iff(&masked, budget()).expect("masked ILBM");
    assert!(image.native.is_none());
    assert_eq!(pixel(&image.rgba, 3, 0, 0), [255, 0, 0, 255]);
    assert_eq!(pixel(&image.rgba, 3, 1, 0), [0, 255, 0, 0]);
    assert_eq!(pixel(&image.rgba, 3, 2, 0), [0, 0, 255, 255]);

    let transparent = iff_file(
        b"ILBM",
        &[
            (b"BMHD", bmhd(3, 1, 2, 2, 0, 1)),
            (b"CMAP", palette4()),
            (b"BODY", planar(&rows, 3, 2, None)),
        ],
    );
    let image = decode_iff(&transparent, budget()).expect("transparent-color ILBM");
    assert!(image.native.is_none());
    assert_eq!(pixel(&image.rgba, 3, 0, 0), [255, 0, 0, 255]);
    assert_eq!(pixel(&image.rgba, 3, 1, 0), [0, 255, 0, 0]);
    assert_eq!(pixel(&image.rgba, 3, 2, 0), [0, 0, 255, 255]);
}

#[test]
fn iff_missing_cmap_uses_grayscale_default() {
    let mono = iff_file(
        b"ILBM",
        &[
            (b"BMHD", bmhd(2, 1, 1, 0, 0, 0)),
            (b"BODY", planar(&[vec![0, 1]], 2, 1, None)),
        ],
    );
    let image = decode_iff(&mono, budget()).expect("monochrome default");
    assert_eq!(pixel(&image.rgba, 2, 0, 0), [0, 0, 0, 255]);
    assert_eq!(pixel(&image.rgba, 2, 1, 0), [255, 255, 255, 255]);

    let gray = iff_file(
        b"ILBM",
        &[
            (b"BMHD", bmhd(2, 1, 8, 0, 0, 0)),
            (b"BODY", planar(&[vec![0, 255]], 2, 8, None)),
        ],
    );
    let image = decode_iff(&gray, budget()).expect("grayscale default");
    assert_eq!(pixel(&image.rgba, 2, 0, 0), [0, 0, 0, 255]);
    assert_eq!(pixel(&image.rgba, 2, 1, 0), [255, 255, 255, 255]);
}

#[test]
fn iff_refuses_malformed_and_truncated() {
    let valid = iff_file(
        b"ILBM",
        &[
            (b"BMHD", bmhd(2, 1, 2, 0, 0, 0)),
            (b"CMAP", palette4()),
            (b"BODY", planar(&[vec![0, 1]], 2, 2, None)),
        ],
    );
    assert!(decode_iff(&valid, budget()).is_ok());
    assert!(matches!(
        decode_iff(&valid[..valid.len() - 1], budget()),
        Err(IffError::Malformed(_))
    ));
    assert!(matches!(
        decode_iff(b"FORM", budget()),
        Err(IffError::Malformed(_))
    ));
    let mut bad_size = valid.clone();
    bad_size[4..8].copy_from_slice(&u32::MAX.to_be_bytes());
    assert!(matches!(
        decode_iff(&bad_size, budget()),
        Err(IffError::Malformed(_))
    ));
    assert!(matches!(
        decode_iff(&iff_file(b"ILBM", &[(b"BODY", vec![0, 0])]), budget()),
        Err(IffError::Malformed(_))
    ));
    assert!(matches!(
        decode_iff(
            &iff_file(b"ILBM", &[(b"BMHD", bmhd(2, 1, 2, 0, 0, 0))]),
            budget()
        ),
        Err(IffError::Malformed(_))
    ));
    assert!(matches!(
        decode_iff(
            &iff_file(
                b"ILBM",
                &[
                    (b"BMHD", bmhd(2, 1, 2, 0, 0, 0)),
                    (b"CMAP", vec![1, 2, 3, 4]),
                    (b"BODY", vec![0, 0, 0, 0, 0, 0]),
                ]
            ),
            budget()
        ),
        Err(IffError::Malformed(_))
    ));
    assert!(matches!(
        decode_iff(
            &iff_file(
                b"ILBM",
                &[
                    (b"BMHD", bmhd(2, 1, 2, 0, 0, 0)),
                    (b"CAMG", vec![0, 0]),
                    (b"BODY", vec![0, 0, 0, 0, 0, 0]),
                ]
            ),
            budget()
        ),
        Err(IffError::Malformed(_))
    ));
    assert!(matches!(
        decode_iff(
            &iff_file(
                b"ILBM",
                &[
                    (b"BMHD", bmhd(2, 1, 2, 0, 1, 0)),
                    (b"BODY", vec![0x05, 0x01]),
                ]
            ),
            budget()
        ),
        Err(IffError::Malformed(_))
    ));
    let mut bad_chunk = valid.clone();
    // First chunk length runs past the FORM payload.
    bad_chunk[16..20].copy_from_slice(&10_000u32.to_be_bytes());
    assert!(matches!(
        decode_iff(&bad_chunk, budget()),
        Err(IffError::Malformed(_))
    ));
    assert!(matches!(
        decode_iff(
            &iff_file(
                b"ILBM",
                &[
                    (b"BMHD", bmhd(2, 1, 2, 4, 0, 0)),
                    (b"BODY", vec![0, 0, 0, 0, 0, 0]),
                ]
            ),
            budget()
        ),
        Err(IffError::Malformed(_))
    ));
    assert!(matches!(
        decode_iff(
            &iff_file(
                b"ILBM",
                &[(b"BMHD", bmhd(0, 1, 2, 0, 0, 0)), (b"BODY", vec![]),]
            ),
            budget()
        ),
        Err(IffError::Malformed(_))
    ));
}

#[test]
fn iff_refuses_budget_and_lasso() {
    let bytes = include_bytes!("../../tests/fixtures/iff_indexed.iff");
    let small_dimension = ImageBudget {
        max_dimension: 1,
        ..budget()
    };
    assert!(matches!(
        decode_iff(bytes, small_dimension),
        Err(IffError::Budget)
    ));
    let small_alloc = ImageBudget {
        max_alloc_bytes: 8,
        ..budget()
    };
    assert!(matches!(
        decode_iff(bytes, small_alloc),
        Err(IffError::Budget)
    ));
    let lasso = iff_file(
        b"ILBM",
        &[
            (b"BMHD", bmhd(2, 1, 2, 3, 0, 1)),
            (b"CMAP", palette4()),
            (b"BODY", vec![0, 0, 0, 0]),
        ],
    );
    assert!(matches!(
        decode_iff(&lasso, budget()),
        Err(IffError::Unsupported(_))
    ));
}

#[test]
fn iff_refuses_unsupported_variants() {
    let compressed2 = iff_file(
        b"ILBM",
        &[
            (b"BMHD", bmhd(2, 1, 2, 0, 2, 0)),
            (b"BODY", vec![0, 0, 0, 0]),
        ],
    );
    assert!(matches!(
        decode_iff(&compressed2, budget()),
        Err(IffError::Unsupported(_))
    ));
    let pbm = iff_file(
        b"PBM ",
        &[
            (b"BMHD", bmhd(2, 1, 2, 0, 0, 0)),
            (b"BODY", vec![0, 0, 0, 0]),
        ],
    );
    assert!(matches!(
        decode_iff(&pbm, budget()),
        Err(IffError::Unsupported(_))
    ));
    let deep = iff_file(
        b"ILBM",
        &[
            (b"BMHD", bmhd(2, 1, 9, 0, 0, 0)),
            (b"BODY", vec![0, 0, 0, 0]),
        ],
    );
    assert!(matches!(
        decode_iff(&deep, budget()),
        Err(IffError::Unsupported(_))
    ));
    let ham_planes = iff_file(
        b"ILBM",
        &[
            (b"BMHD", bmhd(2, 1, 5, 0, 0, 0)),
            (b"CAMG", 0x800u32.to_be_bytes().to_vec()),
            (b"CMAP", palette4()),
            (b"BODY", vec![0, 0, 0, 0]),
        ],
    );
    assert!(matches!(
        decode_iff(&ham_planes, budget()),
        Err(IffError::Unsupported(_))
    ));
}
