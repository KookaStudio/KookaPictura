//! Luminance/chroma to RGB (#2067), with the steps of OpenEXR's own reader.
//!
//! The filter, the conversion and the saturation fix are ported from
//! `ImfRgbaYca.cpp` of OpenEXR 3.2.4, Copyright (c) Contributors to the OpenEXR
//! Project, SPDX-License-Identifier: BSD-3-Clause. This version works on whole
//! planes in 32-bit float.

use rayon::prelude::*;

/// Bytes a pixel `to_rgb` holds besides its input and output planes.
pub(super) const SCRATCH_BYTES: usize = 8;

/// The weight of the samples 1, 3, … 13 positions to either side of a missing
/// one.
const TAPS: [f32; 7] = [
    0.627_123, -0.186_077, 0.087_929, -0.043_159, 0.019_597, -0.007_540, 0.002_128,
];

/// Turn `planes` from `Y`, `RY`, `BY` into `R`, `G`, `B`. With `halved`, the
/// chroma planes hold every second sample of every second row and both sides
/// of `size` are even. `weights` are the luminance weights of R, G and B.
pub(super) fn to_rgb(
    planes: &mut Vec<Vec<f32>>,
    size: (usize, usize),
    halved: bool,
    weights: [f32; 3],
) {
    let mut taken = std::mem::take(planes).into_iter();
    let mut next = || taken.next().expect("three planes");
    let (luma, ry, by) = (next(), next(), next());
    *planes = if halved {
        reconstruct(luma, [ry, by], size, weights)
    } else {
        let (mut r, mut g, mut b) = (ry, luma, by);
        let width = size.0;
        r.par_chunks_mut(width)
            .zip(g.par_chunks_mut(width))
            .zip(b.par_chunks_mut(width))
            .for_each(|((r, g), b)| convert(r, g, b, weights));
        vec![r, g, b]
    };
}

fn reconstruct(
    luma: Vec<f32>,
    chroma: [Vec<f32>; 2],
    (width, height): (usize, usize),
    weights: [f32; 3],
) -> Vec<Vec<f32>> {
    let chroma = chroma.map(|plane| widen(&plane, width));
    // The saturation of every row and of the two the library reads past the
    // edges.
    let mut saturation = vec![0f32; width * (height + 2)];
    let line = |y: isize, r: &mut [f32], g: &mut [f32], b: &mut [f32], s: &mut [f32]| {
        fill_row(&chroma[0], width, y, r);
        fill_row(&chroma[1], width, y, b);
        convert(r, g, b, weights);
        for (s, ((r, g), b)) in s.iter_mut().zip(r.iter().zip(&*g).zip(&*b)) {
            *s = saturation_of([*r, *g, *b]);
        }
    };
    for (y, from, at) in [
        (-1, 0, 0),
        (height as isize, height - 2, (height + 1) * width),
    ] {
        let mut g = luma[from * width..(from + 1) * width].to_vec();
        let (mut r, mut b) = (vec![0.0; width], vec![0.0; width]);
        line(y, &mut r, &mut g, &mut b, &mut saturation[at..at + width]);
    }

    let mut r = vec![0f32; width * height];
    let mut g = luma;
    let mut b = vec![0f32; width * height];
    r.par_chunks_mut(width)
        .zip(g.par_chunks_mut(width))
        .zip(b.par_chunks_mut(width))
        .zip(saturation[width..(height + 1) * width].par_chunks_mut(width))
        .enumerate()
        .for_each(|(y, (((r, g), b), s))| line(y as isize, r, g, b, s));
    r.par_chunks_mut(width)
        .zip(g.par_chunks_mut(width))
        .zip(b.par_chunks_mut(width))
        .enumerate()
        .for_each(|(y, ((r, g), b))| {
            let rows = &saturation[y * width..(y + 3) * width];
            fix_saturation(r, g, b, rows, weights);
        });
    vec![r, g, b]
}

/// Fill in the missing columns of a chroma plane.
fn widen(plane: &[f32], width: usize) -> Vec<f32> {
    let stored = width / 2;
    let mut out = vec![0f32; plane.len() * 2];
    out.par_chunks_mut(width)
        .zip(plane.par_chunks(stored))
        .for_each(|(out, row)| {
            for (x, pair) in out.as_chunks_mut::<2>().0.iter_mut().enumerate() {
                let sum = TAPS.iter().enumerate().map(|(k, tap)| {
                    tap * (row[x.saturating_sub(k)] + row[(x + 1 + k).min(stored - 1)])
                });
                *pair = [row[x], sum.sum()];
            }
        });
    out
}

/// Row `y` of a chroma plane that holds the even rows only.
fn fill_row(plane: &[f32], width: usize, y: isize, out: &mut [f32]) {
    let last = (plane.len() / width - 1) as isize;
    let row = |i: isize| {
        let at = i.clamp(0, last) as usize * width;
        &plane[at..at + width]
    };
    let above = y.div_euclid(2);
    if y % 2 == 0 {
        out.copy_from_slice(row(above));
        return;
    }
    out.fill(0.0);
    for (k, tap) in (0..).zip(TAPS) {
        let pair = row(above - k).iter().zip(row(above + 1 + k));
        for (out, (a, b)) in out.iter_mut().zip(pair) {
            *out += tap * (a + b);
        }
    }
}

/// Convert one row in place: `r` holds `RY`, `g` holds `Y` and `b` holds `BY`.
fn convert(r: &mut [f32], g: &mut [f32], b: &mut [f32], weights: [f32; 3]) {
    for ((r, g), b) in r.iter_mut().zip(g).zip(b) {
        let luma = *g;
        if *r == 0.0 && *b == 0.0 {
            // Without rounding, so that neutral pixels stay neutral.
            (*r, *b) = (luma, luma);
            continue;
        }
        *r = (*r + 1.0) * luma;
        *b = (*b + 1.0) * luma;
        *g = (luma - *r * weights[0] - *b * weights[2]) / weights[1];
    }
}

fn saturation_of([r, g, b]: [f32; 3]) -> f32 {
    let max = r.max(g).max(b);
    if max > 0.0 {
        1.0 - r.min(g).min(b) / max
    } else {
        0.0
    }
}

/// Desaturate the pixels of a row that stand out from their diagonal
/// neighbours. `saturation` holds the row above, the row and the row below.
fn fix_saturation(
    r: &mut [f32],
    g: &mut [f32],
    b: &mut [f32],
    saturation: &[f32],
    weights: [f32; 3],
) {
    let width = r.len();
    let (above, rest) = saturation.split_at(width);
    let (own, below) = rest.split_at(width);
    for x in 0..width {
        let (left, right) = (x.saturating_sub(1), (x + 1).min(width - 1));
        let mean = (0.25 * (above[left] + above[right] + below[left] + below[right])).min(1.0);
        let limit = (1.0 - (1.0 - mean) * 0.25).min(1.0);
        if own[x] <= mean || own[x] <= limit {
            continue;
        }
        let pixel = [r[x], g[x], b[x]];
        let max = pixel[0].max(pixel[1]).max(pixel[2]);
        let reduced = pixel.map(|v| (max - (max - v) * (limit / own[x])).max(0.0));
        let luma = |p: [f32; 3]| p[0] * weights[0] + p[1] * weights[1] + p[2] * weights[2];
        let gain = match luma(reduced) {
            after if after > 0.0 => luma(pixel) / after,
            _ => 1.0,
        };
        [r[x], g[x], b[x]] = reduced.map(|v| v * gain);
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Neutral pixels come through without rounding, and one colour next to
    /// them does not spread past the filter's reach.
    #[test]
    fn zero_chroma_is_exactly_neutral() {
        let (width, height) = (64, 4);
        let luma: Vec<f32> = (0..width * height).map(|i| i as f32 * 0.137).collect();
        let weights = [0.2126, 0.7152, 0.0722];
        for halved in [false, true] {
            let step = if halved { 2 } else { 1 };
            let mut ry = vec![0.0; (width / step) * (height / step)];
            let by = ry.clone();
            ry[0] = 0.5;
            let mut planes = vec![luma.clone(), ry, by];
            to_rgb(&mut planes, (width, height), halved, weights);
            for y in 0..height {
                for i in y * width + 16..(y + 1) * width {
                    assert_eq!([planes[0][i], planes[1][i], planes[2][i]], [luma[i]; 3]);
                }
            }
        }
    }
}
