//! A Gaussian blur approximated by three box passes: its cost is independent
//! of the radius, which a neighbourhood operator with a radius in the hundreds
//! (HDR Toning's Local Adaptation, Shadows/Highlights) needs to stay
//! interactive.
//!
//! ponytail: three equal boxes, not the exact Gaussian; the profile differs
//! from a true kernel by a few percent at the tails.

/// Blur the `width` × `height` row-major `plane` in place to approximate a
/// Gaussian of standard deviation `sigma`, edges clamped.
pub fn approx_gaussian(plane: &mut [f64], width: usize, height: usize, sigma: f64) {
    let _ = approx_gaussian_cancellable(plane, width, height, sigma, |_, _| false);
}

/// Blur staged samples, stopping at a work boundary when `stop` returns true.
/// The caller must discard the plane on cancellation because it can contain
/// a partial pass.
pub fn approx_gaussian_cancellable(
    plane: &mut [f64],
    width: usize,
    height: usize,
    sigma: f64,
    mut stop: impl FnMut(&'static str, usize) -> bool,
) -> Result<(), crate::job::Cancelled> {
    if width == 0 || height == 0 || plane.len() != width * height || sigma.is_nan() || sigma <= 0.0
    {
        return Ok(());
    }
    // Three boxes of width w have variance 3 (w² - 1) / 12 = sigma².
    let box_width = (4.0 * sigma * sigma + 1.0).sqrt();
    let half = ((box_width - 1.0) / 2.0).round().max(1.0) as usize;
    let mut scratch = Vec::new();
    let mut column = Vec::with_capacity(height);
    while column.len() < height {
        if stop("hdr-box-allocation", column.len()) {
            return Err(crate::job::Cancelled);
        }
        column.resize((column.len() + 1024).min(height), 0.0);
    }
    for _ in 0..3 {
        for (i, row) in plane.chunks_exact_mut(width).enumerate() {
            if stop("hdr-box-row", i) {
                return Err(crate::job::Cancelled);
            }
            box_blur(row, half, &mut scratch, &mut stop)?;
        }
        for x in 0..width {
            if stop("hdr-box-column", x) {
                return Err(crate::job::Cancelled);
            }
            for (y, v) in column.iter_mut().enumerate() {
                if y.is_multiple_of(1024) && stop("hdr-box-column-read", y) {
                    return Err(crate::job::Cancelled);
                }
                *v = plane[y * width + x];
            }
            box_blur(&mut column, half, &mut scratch, &mut stop)?;
            for (y, v) in column.iter().enumerate() {
                if y.is_multiple_of(1024) && stop("hdr-box-column-write", y) {
                    return Err(crate::job::Cancelled);
                }
                plane[y * width + x] = *v;
            }
        }
    }
    Ok(())
}

/// A running-sum box blur of `values` over `2 * half + 1` samples, edges
/// clamped.
fn box_blur(
    values: &mut [f64],
    half: usize,
    scratch: &mut Vec<f64>,
    stop: &mut impl FnMut(&'static str, usize) -> bool,
) -> Result<(), crate::job::Cancelled> {
    let n = values.len();
    if n < 2 {
        return Ok(());
    }
    scratch.clear();
    scratch.reserve(n);
    for (i, chunk) in values.chunks(1024).enumerate() {
        if stop("hdr-box-copy", i) {
            return Err(crate::job::Cancelled);
        }
        scratch.extend_from_slice(chunk);
    }
    let at = |i: isize| scratch[i.clamp(0, n as isize - 1) as usize];
    let width = (2 * half + 1) as f64;
    let half = half as isize;
    let mut sum = 0.0;
    for (i, sample) in (-half..=half).enumerate() {
        if i.is_multiple_of(256) && stop("hdr-box-prime", i) {
            return Err(crate::job::Cancelled);
        }
        sum += at(sample);
    }
    for (i, v) in values.iter_mut().enumerate() {
        if i.is_multiple_of(128) && stop("hdr-box-output", i) {
            return Err(crate::job::Cancelled);
        }
        *v = sum / width;
        let i = i as isize;
        sum += at(i + half + 1) - at(i - half);
    }
    Ok(())
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_flat_plane_stays_flat_and_a_spike_spreads_like_a_gaussian() {
        let mut flat = vec![0.4; 64];
        approx_gaussian(&mut flat, 8, 8, 5.0);
        assert!(flat.iter().all(|v| (v - 0.4).abs() < 1e-12));

        let (w, sigma) = (201usize, 10.0);
        let mut spike = vec![0.0; w * w];
        let centre = 100 * w + 100;
        spike[centre] = 1.0;
        approx_gaussian(&mut spike, w, w, sigma);
        let total: f64 = spike.iter().sum();
        assert!((total - 1.0).abs() < 1e-9, "mass is kept: {total}");
        // The variance along a row through the centre matches sigma².
        let row: Vec<f64> = (0..w).map(|x| spike[100 * w + x]).collect();
        let mass: f64 = row.iter().sum();
        let variance: f64 = row
            .iter()
            .enumerate()
            .map(|(x, v)| v * (x as f64 - 100.0).powi(2))
            .sum::<f64>()
            / mass;
        assert!(
            (variance.sqrt() - sigma).abs() < 0.6,
            "sigma {}",
            variance.sqrt()
        );
    }
}
