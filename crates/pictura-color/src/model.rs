//! Scalar colour-model conversions shared by every colour readout: sRGB to and
//! from CIELAB in the D50 ICC connection space or relative to D65
//! (`docs/07-color-painting/color-models.md`).

/// D50 reference white (ICC PCS), `Y = 1`.
const XN: f64 = 0.96422;
const ZN: f64 = 0.82521;

/// Linear sRGB → XYZ D50 (Bradford D65→D50).
const LINEAR_SRGB_TO_XYZ_D50: [[f64; 3]; 3] = [
    [0.4360747, 0.3850649, 0.1430804],
    [0.2225045, 0.7168786, 0.0606169],
    [0.0139322, 0.0971045, 0.7141733],
];

/// XYZ D50 → linear sRGB (Bradford D50→D65), the inverse of
/// [`LINEAR_SRGB_TO_XYZ_D50`].
const XYZ_D50_TO_LINEAR_SRGB: [[f64; 3]; 3] = [
    [3.1338561, -1.6168667, -0.4906146],
    [-0.9787684, 1.9161415, 0.0334540],
    [0.0719453, -0.2289914, 1.4052427],
];

/// Reference white for scalar Lab conversions. Match Color uses native sRGB
/// D65 while ICC readouts use Bradford-adapted D50.
#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum LabWhite {
    D50,
    D65,
}

const LINEAR_SRGB_TO_XYZ_D65: [[f64; 3]; 3] = [
    [0.4124564, 0.3575761, 0.1804375],
    [0.2126729, 0.7151522, 0.0721750],
    [0.0193339, 0.1191920, 0.9503041],
];

const XYZ_D65_TO_LINEAR_SRGB: [[f64; 3]; 3] = [
    [3.2404542, -1.5371385, -0.4985314],
    [-0.9692660, 1.8760108, 0.0415560],
    [0.0556434, -0.2040259, 1.0572252],
];

const EPSILON: f64 = 216.0 / 24389.0;
const KAPPA: f64 = 24389.0 / 27.0;

/// 8-bit sRGB → CIELAB D50 as `[L, a, b]` (L in 0–100, a/b unbounded before
/// the caller clamps to −128…127). ponytail: the standard profile-free
/// CIELAB(D50) ↔ sRGB(D65) pair; it matches lcms2's exact transform within one
/// unit, not Adobe's closed CMS.
pub fn srgb_to_lab(rgb: [u8; 3]) -> [f64; 3] {
    srgb_unit_to_lab(rgb.map(|value| f64::from(value) / 255.0))
}

/// Unit sRGB (`0.0..=1.0`) → CIELAB D50, the f64 form the adjustment kernels
/// share with [`srgb_to_lab`].
pub fn srgb_unit_to_lab(rgb: [f64; 3]) -> [f64; 3] {
    srgb_unit_to_lab_with_white(rgb, LabWhite::D50)
}

/// Unit sRGB to `[L*, a*, b*]` under the selected reference white.
pub fn srgb_unit_to_lab_with_white(rgb: [f64; 3], white: LabWhite) -> [f64; 3] {
    let (matrix, xn, zn) = match white {
        LabWhite::D50 => (LINEAR_SRGB_TO_XYZ_D50, XN, ZN),
        LabWhite::D65 => (LINEAR_SRGB_TO_XYZ_D65, 0.95047, 1.08883),
    };
    let linear = rgb.map(srgb_to_linear);
    let [x, y, z] = matrix.map(|row| dot(row, linear));
    let [fx, fy, fz] = [x / xn, y, z / zn].map(|t| lab_fwd(t, white));
    [116.0 * fy - 16.0, 500.0 * (fx - fy), 200.0 * (fy - fz)]
}

/// CIELAB D50 `[L, a, b]` → 8-bit sRGB, the inverse of [`srgb_to_lab`];
/// out-of-gamut channels clamp to 0–255.
pub fn lab_to_srgb(lab: [f64; 3]) -> [u8; 3] {
    lab_to_srgb_unit(lab).map(srgb_byte)
}

/// CIELAB D50 `[L, a, b]` → unit sRGB (`0.0..=1.0`), the f64 form the
/// adjustment kernels share with [`lab_to_srgb`]; out-of-gamut channels clamp.
pub fn lab_to_srgb_unit(lab: [f64; 3]) -> [f64; 3] {
    lab_to_srgb_unit_with_white(lab, LabWhite::D50)
}

/// Lab under the selected reference white to clamped unit sRGB.
pub fn lab_to_srgb_unit_with_white(lab: [f64; 3], white: LabWhite) -> [f64; 3] {
    let fy = (lab[0] + 16.0) / 116.0;
    let fx = fy + lab[1] / 500.0;
    let fz = fy - lab[2] / 200.0;
    let [x, y, z] = [fx, fy, fz].map(|t| lab_f(t, white));
    match white {
        LabWhite::D50 => xyz_d50_to_srgb_unit([XN * x, y, ZN * z]),
        LabWhite::D65 => {
            let xyz = [0.95047 * x, y, 1.08883 * z];
            XYZ_D65_TO_LINEAR_SRGB.map(|row| srgb_encode_unit(dot(row, xyz)))
        }
    }
}

/// CIE XYZ (D50) → 8-bit sRGB through the same Bradford matrix as
/// [`lab_to_srgb`]; out-of-gamut channels clamp.
pub fn xyz_d50_to_srgb(xyz: [f64; 3]) -> [u8; 3] {
    xyz_d50_to_srgb_unit(xyz).map(srgb_byte)
}

/// CIE XYZ (D50) → unit sRGB, the f64 form of [`xyz_d50_to_srgb`].
pub fn xyz_d50_to_srgb_unit(xyz: [f64; 3]) -> [f64; 3] {
    XYZ_D50_TO_LINEAR_SRGB.map(|row| srgb_encode_unit(dot(row, xyz)))
}

fn dot(row: [f64; 3], v: [f64; 3]) -> f64 {
    row[0] * v[0] + row[1] * v[1] + row[2] * v[2]
}

// Keep the original grouping of the linear toe for each conversion.
// Match Color accumulates these values before computing its variance.
fn lab_f(t: f64, white: LabWhite) -> f64 {
    let t3 = t * t * t;
    if t3 > EPSILON {
        t3
    } else {
        match white {
            LabWhite::D50 => (116.0 * t - 16.0) / KAPPA,
            LabWhite::D65 => (108.0 / 841.0) * (t - 4.0 / 29.0),
        }
    }
}

/// The forward CIELAB `f` function: the exact inverse of [`lab_f`].
fn lab_fwd(t: f64, white: LabWhite) -> f64 {
    if t > EPSILON {
        t.cbrt()
    } else {
        match white {
            LabWhite::D50 => (KAPPA * t + 16.0) / 116.0,
            LabWhite::D65 => (841.0 / 108.0) * t + 4.0 / 29.0,
        }
    }
}

fn srgb_encode_unit(linear: f64) -> f64 {
    linear_to_srgb(linear).clamp(0.0, 1.0)
}

/// Encode one linear channel without clipping extended values.
pub fn linear_to_srgb(linear: f64) -> f64 {
    if linear <= 0.0031308 {
        12.92 * linear
    } else {
        1.055 * linear.powf(1.0 / 2.4) - 0.055
    }
}

fn srgb_byte(unit: f64) -> u8 {
    (unit.clamp(0.0, 1.0) * 255.0 + 0.5).floor() as u8
}

/// Decode one normalized sRGB channel without clipping.
pub fn srgb_to_linear(value: f64) -> f64 {
    if value <= 0.04045 {
        value / 12.92
    } else {
        ((value + 0.055) / 1.055).powf(2.4)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::{Intent, Profile};
    use lcms2::{CIExyY, GlobalContext, PixelFormat, Profile as LcmsProfile, Transform};

    /// lcms2's own sRGB → Lab (D50) for `rgb`, the connection-space reference.
    fn lcms_lab(rgb: [u8; 3]) -> [f64; 3] {
        let d50 = CIExyY {
            x: 0.3457,
            y: 0.3585,
            Y: 1.0,
        };
        let lab = LcmsProfile::new_lab4_context(GlobalContext::new(), &d50).unwrap();
        let t: Transform<[f64; 3], [f64; 3]> = Transform::new(
            &Profile::srgb().0,
            PixelFormat::RGB_DBL,
            &lab,
            PixelFormat::Lab_DBL,
            Intent::RelativeColorimetric.to_lcms(),
        )
        .unwrap();
        let mut out = [[0.0; 3]];
        t.transform_pixels(&[rgb.map(|v| f64::from(v) / 255.0)], &mut out);
        out[0]
    }

    fn sweep() -> impl Iterator<Item = [u8; 3]> {
        (0..=255u16).step_by(15).flat_map(|r| {
            (0..=255u16).step_by(15).flat_map(move |g| {
                (0..=255u16)
                    .step_by(15)
                    .map(move |b| [r as u8, g as u8, b as u8])
            })
        })
    }

    #[test]
    fn lab_white_is_neutral() {
        let [l, a, b] = srgb_to_lab([255, 255, 255]);
        assert_eq!((l.round(), a.round(), b.round()), (100.0, 0.0, 0.0));
        assert_eq!(srgb_to_lab([0, 0, 0]).map(f64::round), [0.0, 0.0, 0.0]);
    }

    #[test]
    fn lab_matches_lcms_connection_space() {
        let [l, a, b] = srgb_to_lab([255, 0, 0]);
        assert!((l - 54.3).abs() < 1.0 && (a - 80.8).abs() < 1.0 && (b - 69.9).abs() < 1.0);
        for rgb in sweep().chain([[255, 0, 0], [0, 255, 0], [0, 0, 255], [128, 128, 128]]) {
            let ours = srgb_to_lab(rgb);
            let theirs = lcms_lab(rgb);
            for c in 0..3 {
                assert!(
                    (ours[c] - theirs[c]).abs() <= 1.0,
                    "{rgb:?} channel {c}: ours {ours:?} lcms2 {theirs:?}"
                );
            }
        }
    }

    #[test]
    fn lab_round_trips_srgb_grid() {
        for rgb in sweep() {
            let back = lab_to_srgb(srgb_to_lab(rgb));
            for c in 0..3 {
                assert!(
                    back[c].abs_diff(rgb[c]) <= 1,
                    "{rgb:?} came back as {back:?}"
                );
            }
        }
    }

    #[test]
    fn lab_out_of_gamut_clamps() {
        assert_eq!(lab_to_srgb([50.0, 127.0, -128.0])[1], 0);
        assert_eq!(lab_to_srgb([100.0, 0.0, 0.0]), [255, 255, 255]);
        assert_eq!(lab_to_srgb([120.0, 0.0, 0.0]), [255, 255, 255]);
    }
}
