//! A CFA whose colour planes are not exactly red, green and blue (#1796):
//! CMYG, RGB plus emerald, and other three- or four-colour sensors.
//!
//! The N planes are projected into a synthetic three-channel camera space
//! through the pseudo-inverse of the reference `ColorMatrix` (DNG 1.6, the
//! camera-to-XYZ mapping), and the colour tags are rewritten into that space,
//! so the demosaic's output feeds the three-channel colour stage unchanged.
//! `ponytail:` exact for the reference matrix, approximate for the other; no
//! N-colour camera profile is read.

use pictura_color::chroma::{self, Mat3};

use super::camera_color::illuminant_temperature;
use super::{
    baseline_exposure, illuminants, invalid, unsupported, DngColor, Tags, ANALOG_BALANCE,
    AS_SHOT_NEUTRAL, CAMERA_CALIBRATION, COLOR_MATRIX,
};
use crate::error::PsdError;

/// The temperature the reference matrix is chosen nearest to.
const REFERENCE_KELVIN: f64 = 6500.0;

/// An `rows × cols` row-major matrix.
#[derive(Clone)]
struct Matrix {
    rows: usize,
    cols: usize,
    v: Vec<f64>,
}

impl Matrix {
    fn at(&self, r: usize, c: usize) -> f64 {
        self.v[r * self.cols + c]
    }

    fn mul(&self, b: &Matrix) -> Matrix {
        let v = (0..self.rows)
            .flat_map(|r| {
                (0..b.cols).map(move |c| (0..self.cols).map(|k| self.at(r, k) * b.at(k, c)).sum())
            })
            .collect();
        Matrix {
            rows: self.rows,
            cols: b.cols,
            v,
        }
    }

    fn diag(d: &[f64]) -> Matrix {
        let n = d.len();
        let mut v = vec![0.0; n * n];
        d.iter().enumerate().for_each(|(i, &x)| v[i * n + i] = x);
        Matrix {
            rows: n,
            cols: n,
            v,
        }
    }
}

fn read(ifd0: &Tags, tag: u16, rows: usize, cols: usize) -> Result<Option<Matrix>, PsdError> {
    match ifd0.reals(tag)? {
        None => Ok(None),
        Some(v) if v.len() == rows * cols => Ok(Some(Matrix { rows, cols, v })),
        Some(_) => Err(invalid(&format!("tag {tag} count for {rows} colours"))),
    }
}

/// `R = diag(1 / sᵣ) · P` with `P = (AᵀA)⁻¹Aᵀ`, for an `N × 3` camera-from-XYZ
/// matrix `A`, and `sᵣ = Σⱼ P_rj`: a clipped sensor (all ones) reaches white in
/// every channel, as on an RGB sensor. A row whose sum is not positive falls
/// back to the sum of its positive weights.
fn projection(a: &Matrix) -> Result<Matrix, PsdError> {
    let ata: Mat3 = std::array::from_fn(|r| {
        std::array::from_fn(|c| (0..a.rows).map(|i| a.at(i, r) * a.at(i, c)).sum())
    });
    let inv = chroma::invert(&ata).ok_or_else(|| invalid("singular ColorMatrix"))?;
    let mut p = Matrix {
        rows: 3,
        cols: a.rows,
        v: (0..3)
            .flat_map(|r| (0..a.rows).map(move |j| (0..3).map(|k| inv[r][k] * a.at(j, k)).sum()))
            .collect(),
    };
    for r in 0..3 {
        let row = &p.v[r * p.cols..][..p.cols];
        let signed: f64 = row.iter().sum();
        let sum = if signed > 0.0 && signed.is_finite() {
            signed
        } else {
            row.iter().map(|x| x.max(0.0)).sum()
        };
        if !(sum > 0.0 && sum.is_finite()) {
            return Err(invalid("ColorMatrix has no positive response"));
        }
        p.v[r * p.cols..][..p.cols]
            .iter_mut()
            .for_each(|x| *x /= sum);
    }
    Ok(p)
}

/// The projection's N columns and the colour tags rewritten into the
/// synthetic camera space, for `planes` (`CFAPlaneColor` codes).
pub(super) fn reduce(ifd0: &Tags, planes: &[u8]) -> Result<(Vec<[f64; 3]>, DngColor), PsdError> {
    let n = planes.len();
    let cm = [
        read(ifd0, COLOR_MATRIX[0], n, 3)?,
        read(ifd0, COLOR_MATRIX[1], n, 3)?,
    ];
    if cm.iter().all(Option::is_none) {
        return Err(unsupported("non-RGB CFA without a ColorMatrix"));
    }
    let analog = match read(ifd0, ANALOG_BALANCE, n, 1)? {
        Some(ab) if ab.v.iter().all(|&x| x > 0.0) => Matrix::diag(&ab.v),
        Some(_) => return Err(invalid("AnalogBalance")),
        None => Matrix::diag(&vec![1.0; n]),
    };
    let illuminant = illuminants(ifd0)?;
    let mut a: [Option<Matrix>; 2] = [None, None];
    for k in 0..2 {
        if let Some(m) = &cm[k] {
            let calibrated = match read(ifd0, CAMERA_CALIBRATION[k], n, n)? {
                Some(cc) => cc.mul(m),
                None => m.clone(),
            };
            a[k] = Some(analog.mul(&calibrated));
        }
    }
    let distance = |k: usize| {
        illuminant[k]
            .and_then(illuminant_temperature)
            .map_or(f64::INFINITY, |t| (t - REFERENCE_KELVIN).abs())
    };
    let reference = (0..2)
        .filter(|&k| a[k].is_some())
        .min_by(|&x, &y| distance(x).total_cmp(&distance(y)))
        .and_then(|k| a[k].as_ref())
        .expect("one matrix exists");
    let r = projection(reference)?;

    let color_matrix = a.clone().map(|m| {
        m.map(|m| {
            let v = r.mul(&m).v;
            std::array::from_fn(|i| v[i])
        })
    });
    let as_shot_neutral = read(ifd0, AS_SHOT_NEUTRAL, n, 1)?
        .map(|neutral| r.mul(&neutral).v)
        .filter(|v| v.iter().all(|&x| x > 0.0))
        .map(|v| [v[0], v[1], v[2]]);
    let reduction = (0..n)
        .map(|c| [r.at(0, c), r.at(1, c), r.at(2, c)])
        .collect();
    let color = DngColor {
        color_matrix,
        forward_matrix: [None, None],
        camera_calibration: [None, None],
        calibration_illuminant: illuminant,
        as_shot_neutral,
        analog_balance: None,
        baseline_exposure: baseline_exposure(ifd0)?,
        profile_tone_curve: None,
    };
    Ok((reduction, color))
}
