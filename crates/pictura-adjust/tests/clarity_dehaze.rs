use pictura_adjust::{apply, apply_native, Adjustment};
use pictura_core::{ClarityDehazeParams, PixelBuffer, Samples};

#[test]
fn clarity_dehaze_controls() {
    let mut source = PixelBuffer::new(2, 1, 4);
    source
        .data
        .copy_from_slice(&[96, 160, 96, 160, 96, 160, 39, 231]);
    let run = |clarity, dehaze| {
        let adjustment = Adjustment::ClarityDehaze(ClarityDehazeParams { clarity, dehaze });
        let mut buf = source.clone();
        apply(&adjustment, &mut buf).unwrap();
        assert_eq!(&buf.data[6..], &source.data[6..]);
        let mut native = Samples::U16(
            source
                .data
                .iter()
                .map(|&v| u16::from(v) * 257)
                .collect::<Vec<_>>()
                .into(),
        );
        apply_native(&adjustment, &mut native, 2, 1, 4).unwrap();
        let Samples::U16(values) = native else {
            unreachable!()
        };
        for (&v, &byte) in values.iter().zip(buf.data.iter()) {
            assert!(v.abs_diff(u16::from(byte) * 257) <= 129);
        }
        buf
    };
    assert_eq!(run(0, 0).data, source.data);
    for buf in [run(100, 0), run(0, 100)] {
        assert!(buf.data[1] - buf.data[0] > 64);
    }
    for buf in [run(-100, 0), run(0, -100)] {
        assert!(buf.data[1] - buf.data[0] < 64);
    }
    let invalid = Adjustment::ClarityDehaze(ClarityDehazeParams {
        clarity: -101,
        dehaze: 0,
    });
    let mut buf = source.clone();
    assert!(apply(&invalid, &mut buf).is_err());
    assert_eq!(buf.data, source.data);
}
