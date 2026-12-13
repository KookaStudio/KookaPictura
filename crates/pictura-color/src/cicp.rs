//! RGB profiles from ITU-T H.273 coding-independent code points (CICP), the
//! colour description AVIF and other video-derived formats carry in place of
//! an ICC profile (#1834).

use lcms2::{CIExyY, CIExyYTRIPLE, ToneCurve};

use super::{rgb_profile, Profile};

const D65: CIExyY = CIExyY {
    x: 0.3127,
    y: 0.3290,
    Y: 1.0,
};

fn xy(x: f64, y: f64) -> CIExyY {
    CIExyY { x, y, Y: 1.0 }
}

fn primaries(code: u16) -> Option<CIExyYTRIPLE> {
    let [r, g, b] = match code {
        1 => [(0.640, 0.330), (0.300, 0.600), (0.150, 0.060)],
        9 => [(0.708, 0.292), (0.170, 0.797), (0.131, 0.046)],
        12 => [(0.680, 0.320), (0.265, 0.690), (0.150, 0.060)],
        _ => return None,
    };
    Some(CIExyYTRIPLE {
        Red: xy(r.0, r.1),
        Green: xy(g.0, g.1),
        Blue: xy(b.0, b.1),
    })
}

fn tabulated(eotf: impl Fn(f64) -> f64) -> ToneCurve {
    const N: usize = 4096;
    let table: Vec<u16> = (0..N)
        .map(|i| (eotf(i as f64 / (N - 1) as f64).clamp(0.0, 1.0) * 65535.0).round() as u16)
        .collect();
    ToneCurve::new_tabulated(&table)
}

/// SMPTE ST 2084, normalised so 10 000 cd/m² is 1.0. The exponents are the
/// standard's m1 and m2.
fn pq(encoded: f64) -> f64 {
    const PQ_EXPONENT_ONE: f64 = 2610.0 / 16384.0;
    const PQ_EXPONENT_TWO: f64 = 2523.0 / 4096.0 * 128.0;
    const C1: f64 = 3424.0 / 4096.0;
    const C2: f64 = 2413.0 / 4096.0 * 32.0;
    const C3: f64 = 2392.0 / 4096.0 * 32.0;
    let p = encoded.powf(1.0 / PQ_EXPONENT_TWO);
    ((p - C1).max(0.0) / (C2 - C3 * p)).powf(1.0 / PQ_EXPONENT_ONE)
}

/// The ARIB STD-B67 (HLG) inverse OETF, scene light normalised to 1.0.
fn hlg(encoded: f64) -> f64 {
    const A: f64 = 0.178_832_77;
    const B: f64 = 0.284_668_92;
    const C: f64 = 0.559_910_73;
    if encoded <= 0.5 {
        encoded * encoded / 3.0
    } else {
        (((encoded - C) / A).exp() + B) / 12.0
    }
}

fn transfer(code: u16) -> Option<ToneCurve> {
    Some(match code {
        // BT.709, BT.601, and the BT.2020 10/12-bit curves share one shape.
        1 | 6 | 14 | 15 => ToneCurve::new_parametric(
            4,
            &[1.0 / 0.45, 1.0 / 1.099, 0.099 / 1.099, 1.0 / 4.5, 0.081],
        )
        .ok()?,
        4 => ToneCurve::new(2.2),
        5 => ToneCurve::new(2.8),
        8 => ToneCurve::new(1.0),
        13 => {
            ToneCurve::new_parametric(4, &[2.4, 1.0 / 1.055, 0.055 / 1.055, 1.0 / 12.92, 0.04045])
                .ok()?
        }
        16 => tabulated(pq),
        // ponytail: HLG's system OOTF depends on display luminance and is not
        // applied, so HLG is tagged by its inverse OETF alone.
        18 => tabulated(hlg),
        _ => return None,
    })
}

impl Profile {
    /// The RGB profile for CICP `colour_primaries` and
    /// `transfer_characteristics`, or `None` when either code is unspecified
    /// or unsupported. BT.709 primaries with the sRGB curve is sRGB itself.
    ///
    /// Supported primaries: 1 (BT.709/sRGB), 9 (BT.2020), 12 (Display P3).
    /// Supported transfers: 1, 6, 14, 15 (BT.709), 4 (gamma 2.2), 5 (gamma
    /// 2.8), 8 (linear), 13 (sRGB), 16 (PQ) and 18 (HLG). PQ and HLG are
    /// tabulated, so their code values are tagged and never tone mapped.
    pub fn from_cicp(colour_primaries: u16, transfer_characteristics: u16) -> Option<Profile> {
        if (colour_primaries, transfer_characteristics) == (1, 13) {
            return Some(Profile::srgb());
        }
        Some(rgb_profile(
            D65,
            primaries(colour_primaries)?,
            transfer(transfer_characteristics)?,
        ))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{convert, Intent};

    fn to_srgb(profile: &Profile, rgb: [u8; 3]) -> [u8; 3] {
        let out = convert(
            profile,
            &Profile::srgb(),
            &rgb,
            1,
            1,
            3,
            8,
            Intent::RelativeColorimetric,
            false,
        )
        .expect("convert");
        [out[0], out[1], out[2]]
    }

    fn srgb_encode(linear: f64) -> f64 {
        if linear <= 0.003_130_8 {
            linear * 12.92
        } else {
            1.055 * linear.powf(1.0 / 2.4) - 0.055
        }
    }

    fn near(a: [u8; 3], b: [u8; 3], tolerance: i32) -> bool {
        a.iter()
            .zip(b)
            .all(|(&x, y)| (i32::from(x) - i32::from(y)).abs() <= tolerance)
    }

    #[test]
    fn from_cicp_matches_known_spaces() {
        assert!(Profile::from_cicp(1, 13).unwrap().is_srgb());
        assert!(Profile::from_cicp(2, 13).is_none());
        assert!(Profile::from_cicp(1, 2).is_none());
        assert!(Profile::from_cicp(22, 13).is_none());

        // Display P3 shares sRGB's white and curve: neutrals pass unchanged,
        // and P3 red lies outside sRGB, so it clips to pure red.
        let p3 = Profile::from_cicp(12, 13).unwrap();
        assert!(near(to_srgb(&p3, [128, 128, 128]), [128, 128, 128], 1));
        let red = to_srgb(&p3, [255, 0, 0]);
        assert!(red[0] == 255 && red[1] <= 10 && red[2] <= 10, "{red:?}");

        // Linear BT.709: half code is half light.
        let linear = Profile::from_cicp(1, 8).unwrap();
        let half = (srgb_encode(128.0 / 255.0) * 255.0).round() as u8;
        assert!(near(to_srgb(&linear, [128, 128, 128]), [half; 3], 2));

        // PQ is tagged, not tone mapped: code 0.58 (about 200 cd/m²) is about
        // 2 % of the 10 000 cd/m² peak, far darker than SDR white.
        let pq_profile = Profile::from_cicp(1, 16).unwrap();
        let code = (0.58f64 * 255.0).round() as u8;
        let expected = (srgb_encode(pq(f64::from(code) / 255.0)) * 255.0).round() as u8;
        assert!(near(to_srgb(&pq_profile, [code; 3]), [expected; 3], 3));

        // HLG mid code is 1/12 of scene light.
        let hlg_profile = Profile::from_cicp(1, 18).unwrap();
        let expected = (srgb_encode(hlg(128.0 / 255.0)) * 255.0).round() as u8;
        assert!(near(to_srgb(&hlg_profile, [128; 3]), [expected; 3], 3));
    }
}
