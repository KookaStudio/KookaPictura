use pictura_testkit::metrics::{delta_e2000, dssim, psnr};

#[test]
fn metrics_identity() {
    let a = [0.0, 0.25, 0.5, 1.0];
    assert_eq!(psnr(&a, &a).unwrap(), f64::INFINITY);
    assert!(dssim(&a, &a, 2, 2).unwrap().abs() < 1e-12);
}

#[test]
fn metrics_psnr() {
    let result = psnr(&[0.0, 1.0], &[0.5, 0.5]).unwrap();
    assert!((result - 6.020_599_913_279_624).abs() < 1e-12);
    assert!((psnr(&[0.0], &[1e-200]).unwrap() - 4000.0).abs() < 1e-10);
}

#[test]
fn metrics_dssim() {
    let actual = dssim(&[0.0; 9], &[1.0; 9], 9, 1).unwrap();
    let expected = (1.0 - 0.0001 / 1.0001) / 2.0;
    assert!((actual - expected).abs() < 1e-12);
}

#[test]
fn metrics_invalid() {
    for (a, b) in [
        (&[][..], &[][..]),
        (&[0.0][..], &[][..]),
        (&[f64::NAN][..], &[0.0][..]),
        (&[1.1][..], &[0.0][..]),
    ] {
        assert!(psnr(a, b).is_err());
        assert!(dssim(a, b, 1, 1).is_err());
    }
    assert!(dssim(&[0.0], &[0.0], usize::MAX, 2).is_err());
    assert!(dssim(&[0.0], &[0.0], 2, 1).is_err());
    assert!(dssim(&[0.0, 0.0], &[0.0, 0.0], 1, 1).is_err());
    assert!(delta_e2000([f64::NAN, 0.0, 0.0], [0.0; 3]).is_err());
    assert!(delta_e2000([10001.0, 0.0, 0.0], [0.0; 3]).is_err());
    assert!(delta_e2000([-10001.0, 0.0, 0.0], [0.0; 3]).is_err());
    assert!(delta_e2000([10000.0; 3], [-10000.0; 3])
        .unwrap()
        .is_finite());
}

#[test]
fn metrics_lab() {
    let pairs = [
        ([50.0, 2.6772, -79.7751], [50.0, 0.0, -82.7485], 2.0425),
        ([50.0, 3.1571, -77.2803], [50.0, 0.0, -82.7485], 2.8615),
        ([50.0, 2.8361, -74.0200], [50.0, 0.0, -82.7485], 3.4412),
        ([50.0, -1.3802, -84.2814], [50.0, 0.0, -82.7485], 1.0000),
    ];
    for (a, b, expected) in pairs {
        assert!((delta_e2000(a, b).unwrap() - expected).abs() < 0.0001);
    }
}

use proptest::prelude::*;

proptest! {
    #![proptest_config(ProptestConfig { cases: 256, rng_seed: proptest::test_runner::RngSeed::Fixed(648), ..ProptestConfig::default() })]
    #[test]
    fn metrics_properties(a in prop::collection::vec(0u8..=255, 1..128), b in prop::collection::vec(0u8..=255, 128)) {
        let a: Vec<f64> = a.iter().map(|v| f64::from(*v) / 255.0).collect();
        let b: Vec<f64> = b[..a.len()].iter().map(|v| f64::from(*v) / 255.0).collect();
        prop_assert_eq!(psnr(&a, &a).unwrap(), f64::INFINITY);
        prop_assert!((psnr(&a, &b).unwrap() - psnr(&b, &a).unwrap()).abs() < 1e-10 || a == b);
        prop_assert!((dssim(&a, &a, a.len(), 1).unwrap()).abs() < 1e-10);
        prop_assert!((dssim(&a, &b, a.len(), 1).unwrap() - dssim(&b, &a, a.len(), 1).unwrap()).abs() < 1e-10);
    }
}
