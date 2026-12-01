//! Image quality metrics. Image samples are normalized grayscale values in 0..=1.

fn validate(a: &[f64], b: &[f64]) -> Result<(), &'static str> {
    if a.is_empty() || a.len() != b.len() {
        return Err("images must have equal nonzero sample counts");
    }
    if a.iter()
        .chain(b)
        .any(|x| !x.is_finite() || !(0.0..=1.0).contains(x))
    {
        return Err("image samples must be finite and normalized");
    }
    Ok(())
}

/// Peak signal-to-noise ratio in dB, with unit peak. Identical images yield infinity.
pub fn psnr(a: &[f64], b: &[f64]) -> Result<f64, &'static str> {
    validate(a, b)?;
    let scale = a
        .iter()
        .zip(b)
        .map(|(x, y)| (x - y).abs())
        .fold(0.0_f64, f64::max);
    if scale == 0.0 {
        return Ok(f64::INFINITY);
    }
    let scaled_mse = a
        .iter()
        .zip(b)
        .map(|(x, y)| ((x - y) / scale).powi(2))
        .sum::<f64>()
        / a.len() as f64;
    Ok(-20.0 * scale.log10() - 10.0 * scaled_mse.log10())
}

/// Mean local DSSIM using non-overlapping 8x8 windows, clipped at image edges.
/// SSIM uses population variance, C1=0.01², C2=0.03², and DSSIM=(1-SSIM)/2.
pub fn dssim(a: &[f64], b: &[f64], width: usize, height: usize) -> Result<f64, &'static str> {
    validate(a, b)?;
    if width == 0 || height == 0 || width.checked_mul(height) != Some(a.len()) {
        return Err("image dimensions do not match samples");
    }
    let mut total = 0.0;
    let mut windows = 0usize;
    for y in (0..height).step_by(8) {
        for x in (0..width).step_by(8) {
            let x_end = x.saturating_add(8).min(width);
            let y_end = y.saturating_add(8).min(height);
            let n = ((x_end - x) * (y_end - y)) as f64;
            let (mut ma, mut mb) = (0.0, 0.0);
            for row in y..y_end {
                for col in x..x_end {
                    let i = row * width + col;
                    ma += a[i];
                    mb += b[i];
                }
            }
            ma /= n;
            mb /= n;
            let (mut va, mut vb, mut cov) = (0.0, 0.0, 0.0);
            for row in y..y_end {
                for col in x..x_end {
                    let i = row * width + col;
                    let da = a[i] - ma;
                    let db = b[i] - mb;
                    va += da * da;
                    vb += db * db;
                    cov += da * db;
                }
            }
            let ssim = ((2.0 * ma * mb + 0.0001) * (2.0 * cov / n + 0.0009))
                / ((ma * ma + mb * mb + 0.0001) * ((va + vb) / n + 0.0009));
            total += (1.0 - ssim) / 2.0;
            windows += 1;
        }
    }
    Ok(total / windows as f64)
}

/// CIEDE2000 color difference for CIELAB values, with unit parametric factors.
/// Components must be finite and in -10000..=10000 to avoid overflow.
pub fn delta_e2000(a: [f64; 3], b: [f64; 3]) -> Result<f64, &'static str> {
    if a.iter()
        .chain(&b)
        .any(|v| !v.is_finite() || v.abs() > 10_000.0)
    {
        return Err("Lab components must be finite and within -10000..=10000");
    }
    let (l1, a1, b1) = (a[0], a[1], a[2]);
    let (l2, a2, b2) = (b[0], b[1], b[2]);
    let c1 = a1.hypot(b1);
    let c2 = a2.hypot(b2);
    let cbar = (c1 + c2) / 2.0;
    let c7 = cbar.powi(7);
    let g = 0.5 * (1.0 - (c7 / (c7 + 25_f64.powi(7))).sqrt());
    let ap1 = (1.0 + g) * a1;
    let ap2 = (1.0 + g) * a2;
    let cp1 = ap1.hypot(b1);
    let cp2 = ap2.hypot(b2);
    let hue = |x: f64, y: f64| {
        if x == 0.0 && y == 0.0 {
            0.0
        } else {
            y.atan2(x).to_degrees().rem_euclid(360.0)
        }
    };
    let h1 = hue(ap1, b1);
    let h2 = hue(ap2, b2);
    let dl = l2 - l1;
    let dc = cp2 - cp1;
    let mut dh = h2 - h1;
    if cp1 * cp2 == 0.0 {
        dh = 0.0;
    } else if dh > 180.0 {
        dh -= 360.0;
    } else if dh < -180.0 {
        dh += 360.0;
    }
    let dh_term = 2.0 * (cp1 * cp2).sqrt() * (dh.to_radians() / 2.0).sin();
    let lbar = (l1 + l2) / 2.0;
    let cpbar = (cp1 + cp2) / 2.0;
    let hbar = if cp1 * cp2 == 0.0 {
        h1 + h2
    } else if (h1 - h2).abs() <= 180.0 {
        (h1 + h2) / 2.0
    } else if h1 + h2 < 360.0 {
        (h1 + h2 + 360.0) / 2.0
    } else {
        (h1 + h2 - 360.0) / 2.0
    };
    let cosd = |d: f64| d.to_radians().cos();
    let t =
        1.0 - 0.17 * cosd(hbar - 30.0) + 0.24 * cosd(2.0 * hbar) + 0.32 * cosd(3.0 * hbar + 6.0)
            - 0.20 * cosd(4.0 * hbar - 63.0);
    let sl = 1.0 + 0.015 * (lbar - 50.0).powi(2) / (20.0 + (lbar - 50.0).powi(2)).sqrt();
    let sc = 1.0 + 0.045 * cpbar;
    let sh = 1.0 + 0.015 * cpbar * t;
    let cp7 = cpbar.powi(7);
    let rt = -2.0
        * (cp7 / (cp7 + 25_f64.powi(7))).sqrt()
        * (60.0 * (-((hbar - 275.0) / 25.0).powi(2)).exp())
            .to_radians()
            .sin();
    let (x, y, z) = (dl / sl, dc / sc, dh_term / sh);
    Ok((x * x + y * y + z * z + rt * y * z).sqrt())
}
