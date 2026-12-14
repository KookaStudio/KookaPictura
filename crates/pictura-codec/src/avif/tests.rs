use super::container::{self, Coded, Transform};
use super::writer::{self, Colour, Image, Metadata};
use super::{apply, rescale};
use rav1e::color::ChromaSampling;

#[test]
fn rescale_rounds_between_depths() {
    assert_eq!(rescale(1023, 10, 16), 65535);
    assert_eq!(rescale(0, 12, 16), 0);
    assert_eq!(rescale(512, 10, 8), 128);
    assert_eq!(rescale(4095, 12, 8), 255);
    assert_eq!(rescale(77, 8, 8), 77);
}

#[test]
fn transforms_move_pixels() {
    // A 3 × 2 plane numbered in raster order.
    let source = vec![0u16, 1, 2, 3, 4, 5];
    let mut planes = vec![source.clone()];
    let mut size = (3, 2);
    apply(&mut planes, &mut size, Transform::Rotate(1)).unwrap();
    // Anti-clockwise: the right column becomes the top row.
    assert_eq!(size, (2, 3));
    assert_eq!(planes[0], vec![2, 5, 1, 4, 0, 3]);

    let mut planes = vec![source.clone()];
    let mut size = (3, 2);
    apply(&mut planes, &mut size, Transform::Mirror(0)).unwrap();
    assert_eq!(planes[0], vec![2, 1, 0, 5, 4, 3]);
    apply(&mut planes, &mut size, Transform::Mirror(1)).unwrap();
    assert_eq!(planes[0], vec![5, 4, 3, 2, 1, 0]);

    let mut planes = vec![source.clone()];
    let mut size = (3, 2);
    // A 1 × 1 aperture half a pixel right of and below the centre (1, 0.5).
    apply(
        &mut planes,
        &mut size,
        Transform::Clap([(1, 1), (1, 1), (0, 1), (1, 2)]),
    )
    .unwrap();
    assert_eq!((size, planes[0].clone()), ((1, 1), vec![4]));

    // A fractional or out-of-bounds aperture is refused.
    let mut planes = vec![source];
    let mut size = (3, 2);
    assert!(apply(
        &mut planes,
        &mut size,
        Transform::Clap([(5, 1), (1, 1), (0, 1), (0, 1)])
    )
    .is_none());
}

#[test]
fn writer_output_parses_back() {
    let color = Image {
        data: vec![1, 2, 3, 4],
        config: vec![0x81, 0x00, 0x0C, 0x00],
    };
    let alpha = Image {
        data: vec![9, 8],
        config: vec![0x81, 0x00, 0x1C, 0x00],
    };
    let icc = b"fake profile bytes".to_vec();
    let bytes = writer::write(
        5,
        3,
        8,
        ChromaSampling::Cs420,
        &color,
        Some(&alpha),
        Colour {
            primaries: 1,
            transfer: 13,
            matrix: 6,
            icc: Some(&icc),
        },
        Metadata {
            exif: Some(b"MM\0*\0\0\0\x08"),
            xmp: Some(b"<x/>"),
        },
    );
    assert!(container::is_avif(&bytes));
    let parsed = container::parse(&bytes, u64::MAX).expect("parses");
    assert_eq!(
        parsed.color,
        Coded::Single {
            data: vec![1, 2, 3, 4],
            width: 5,
            height: 3
        }
    );
    assert_eq!(
        parsed.alpha,
        Some(Coded::Single {
            data: vec![9, 8],
            width: 5,
            height: 3
        })
    );
    assert!(!parsed.premultiplied);
    let nclx = parsed.nclx.unwrap();
    assert_eq!(
        (nclx.primaries, nclx.transfer, nclx.matrix, nclx.full_range),
        (1, 13, 6, true)
    );
    assert_eq!(parsed.icc.as_deref(), Some(icc.as_slice()));
    assert_eq!(parsed.exif.as_deref(), Some(&b"MM\0*\0\0\0\x08"[..]));
    assert_eq!(parsed.xmp.as_deref(), Some(&b"<x/>"[..]));
    assert!(parsed.transforms.is_empty());
}
