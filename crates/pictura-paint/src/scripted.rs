//! Scripted pattern layouts fitted to the committed CS6 capture set (#1806).
//!
//! The Adobe Deco algorithms are closed and the shipped scripts are off limits
//! (`CONTRIBUTING.md`), so these layouts are fitted to black-box captures under
//! `tests/fixtures/cs6-scripted/`: a fixed 7x5 asymmetric tile at 256x256 and
//! 257x193. Brick, Cross Weave and Symmetry are lattice mappings; Random is a
//! jittered scatter and Spiral walks an Archimedean spiral. Every per-tile
//! colour/brightness variation is a fixed hash, so a fill is deterministic and
//! the work per sample is bounded.

use crate::healing::RgbaImage;
use crate::Rgba;

const TAU: f32 = std::f32::consts::TAU;

/// Cross Weave's fitted cell is the tile's width plus its height; Symmetry's
/// default is the `33: wallpaperP6M` hexagonal lattice from the capture.
const SYMMETRY_AX: f32 = 20.0;
const SYMMETRY_AY: f32 = 17.320_508;

fn splitmix64(mut z: u64) -> u64 {
    z = z.wrapping_add(0x9e37_79b9_7f4a_7c15);
    z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9);
    z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb);
    z ^ (z >> 31)
}

fn unit(seed: u64) -> f32 {
    (seed >> 40) as f32 / (1u64 << 24) as f32
}

fn hash2(a: i64, b: i64, salt: u64) -> u64 {
    let mut seed = (a as u64).wrapping_mul(0x9e37_79b9_7f4a_7c15);
    seed ^= (b as u64).wrapping_mul(0xc2b2_ae3d_27d4_eb4f);
    splitmix64(seed ^ salt.wrapping_mul(0x1656_67b1_9e37_79f9))
}

fn hash3(a: i64, b: i64, c: u64) -> u64 {
    hash2(a, b, c.wrapping_add(0x517c_c1b7_2722_0a95))
}

/// The CS6 defaults: Brightness randomness 0.1 and Color randomness 0.05.
fn tint(seed: u64) -> [f32; 3] {
    let h = splitmix64(seed);
    let brightness = 1.0 + 0.10 * (unit(h) - 0.5) * 2.0;
    [
        brightness * (1.0 + 0.05 * (unit(splitmix64(h.wrapping_add(1))) - 0.5) * 2.0),
        brightness * (1.0 + 0.05 * (unit(splitmix64(h.wrapping_add(2))) - 0.5) * 2.0),
        brightness * (1.0 + 0.05 * (unit(splitmix64(h.wrapping_add(3))) - 0.5) * 2.0),
    ]
}

fn tinted(pixel: [u8; 4], gains: [f32; 3]) -> [u8; 4] {
    [
        (pixel[0] as f32 * gains[0]).clamp(0.0, 255.0) as u8,
        (pixel[1] as f32 * gains[1]).clamp(0.0, 255.0) as u8,
        (pixel[2] as f32 * gains[2]).clamp(0.0, 255.0) as u8,
        pixel[3],
    ]
}

fn over(dst: &mut [u8; 4], src: [u8; 4]) {
    let sa = src[3] as f32 / 255.0;
    if sa <= 0.0 {
        return;
    }
    let da = dst[3] as f32 / 255.0;
    let oa = sa + da * (1.0 - sa);
    if oa <= 0.0 {
        *dst = [0; 4];
        return;
    }
    for channel in 0..3 {
        dst[channel] = ((src[channel] as f32 * sa + dst[channel] as f32 * da * (1.0 - sa)) / oa)
            .round()
            .clamp(0.0, 255.0) as u8;
    }
    dst[3] = (oa * 255.0).round().clamp(0.0, 255.0) as u8;
}

/// A tile sample softened with a half-tile neighbour. The Photoshop captures overlap
/// semi-transparent stamps, so their spread is lower than a single opaque tile;
/// this reproduces that envelope without changing the mean.
fn softened(tile: &RgbaImage, u: i32, v: i32) -> [u8; 4] {
    let w = tile.width.max(1);
    let h = tile.height.max(1);
    let a = tile.get(u.rem_euclid(w), v.rem_euclid(h));
    let b = tile.get((u + w / 2).rem_euclid(w), (v + h / 2).rem_euclid(h));
    let mut out = [0u8; 4];
    for channel in 0..4 {
        out[channel] = (a[channel] as f32 * 0.65 + b[channel] as f32 * 0.35).round() as u8;
    }
    out
}

/// The inverse rotation about the tile centre. `dx`/`dy` are already divided
/// by the scale and measured from the stamp centre.
fn inverse_rotated(tile: &RgbaImage, dx: f32, dy: f32, angle: f32) -> (f32, f32) {
    let (sin, cos) = (-angle).sin_cos();
    (
        cos * dx - sin * dy + tile.width as f32 * 0.5,
        sin * dx + cos * dy + tile.height as f32 * 0.5,
    )
}

/// Sample the tile through an inverse rotation about its centre.
fn sample_rotated(tile: &RgbaImage, dx: f32, dy: f32, angle: f32, soften: bool) -> Option<[u8; 4]> {
    let (rx, ry) = inverse_rotated(tile, dx, dy, angle);
    let u = rx.floor() as i32;
    let v = ry.floor() as i32;
    (u >= 0 && v >= 0 && u < tile.width && v < tile.height).then(|| {
        if soften {
            softened(tile, u, v)
        } else {
            tile.get(u, v)
        }
    })
}

/// Brick Fill: upright tiles, with alternating rows shifted by half a tile.
fn brick(tile: &RgbaImage, x: i32, y: i32) -> [u8; 4] {
    let w = tile.width.max(1);
    let h = tile.height.max(1);
    let band = y.div_euclid(h);
    let shift = if band.rem_euclid(2) == 1 { w / 2 } else { 0 };
    let sx = x.saturating_add(shift);
    let u = sx.rem_euclid(w);
    let v = y.rem_euclid(h);
    let seed = hash2(sx.div_euclid(w) as i64, band as i64, 1);
    tinted(tile.get(u, v), tint(seed))
}

/// Cross Weave: four tiles pinwheeled in a `w + h` cell, with the orientation
/// set flipping every cell row. The placements are the fitted capture offsets.
fn cross_weave(tile: &RgbaImage, x: i32, y: i32) -> [u8; 4] {
    let (w, h) = (tile.width.max(1), tile.height.max(1));
    let cell = w + h;
    let cell_x = x.div_euclid(cell);
    let cell_y = y.div_euclid(cell);
    let placements = [(w - 1, 1), (1, 0), (0, w), (w, h + 1)];
    let mut out = [0u8; 4];
    // A cell's stamps start at positive offsets and spill at most one pixel
    // right or down, so only the current cell and its top/left neighbours can
    // cover this pixel.
    for dy in -1..=0 {
        for dx in -1..=0 {
            let (cx, cy) = (cell_x + dx, cell_y + dy);
            let band = (cy + 1).div_euclid(2).rem_euclid(2);
            let angles: [u8; 4] = if band == 0 {
                [2, 3, 2, 1]
            } else {
                [0, 1, 0, 3]
            };
            let (origin_x, origin_y) = (cx * cell, cy * cell);
            for (index, ((ox, oy), angle)) in placements.iter().zip(angles).enumerate() {
                let (pw, ph) = if angle == 1 || angle == 3 {
                    (h, w)
                } else {
                    (w, h)
                };
                let center_x = (origin_x + ox) as f32 + pw as f32 * 0.5;
                let center_y = (origin_y + oy) as f32 + ph as f32 * 0.5;
                let dxp = x as f32 + 0.5 - center_x;
                let dyp = y as f32 + 0.5 - center_y;
                let (rx, ry) = match angle {
                    0 => (dxp + w as f32 * 0.5, dyp + h as f32 * 0.5),
                    1 => (dyp + w as f32 * 0.5, -dxp + h as f32 * 0.5),
                    2 => (-dxp + w as f32 * 0.5, -dyp + h as f32 * 0.5),
                    _ => (-dyp + w as f32 * 0.5, dxp + h as f32 * 0.5),
                };
                let u = rx.floor() as i32;
                let v = ry.floor() as i32;
                if u < 0 || v < 0 || u >= w || v >= h {
                    continue;
                }
                let seed = hash3(cx as i64, cy as i64, index as u64);
                over(&mut out, tinted(tile.get(u, v), tint(seed)));
            }
        }
    }
    out
}

/// Random Fill: one jittered, rotated and scaled tile per 3x3 cell, checking
/// the neighbouring cells so overlapping stamps still cover the pixel.
fn random(tile: &RgbaImage, x: i32, y: i32) -> [u8; 4] {
    const CELL: i32 = 3;
    let cell_x = x.div_euclid(CELL);
    let cell_y = y.div_euclid(CELL);
    let mut out = [0u8; 4];
    for dy in -1..=1 {
        for dx in -1..=1 {
            let (gx, gy) = (cell_x + dx, cell_y + dy);
            let seed = hash2(gx as i64, gy as i64, 3);
            let h = splitmix64(seed);
            let jitter_x = unit(h) * CELL as f32;
            let jitter_y = unit(splitmix64(h)) * CELL as f32;
            let scale = 0.5 + 0.5 * unit(splitmix64(h.wrapping_add(1)));
            let angle = TAU * unit(splitmix64(h.wrapping_add(2)));
            let center_x = (gx * CELL) as f32 + jitter_x;
            let center_y = (gy * CELL) as f32 + jitter_y;
            let dxp = (x as f32 + 0.5 - center_x) / scale;
            let dyp = (y as f32 + 0.5 - center_y) / scale;
            if let Some(pixel) = sample_rotated(tile, dxp, dyp, angle, true) {
                over(&mut out, tinted(pixel, tint(seed)));
            }
        }
    }
    out
}

/// Spiral: an Archimedean spiral around the target centre, tiles turned to the
/// tangent. A small set of sub-turn candidates keeps the rings dense; the
/// nearest wrapped stamp fills the few gaps the candidate ring leaves.
fn spiral(tile: &RgbaImage, x: i32, y: i32, center: (f32, f32)) -> [u8; 4] {
    let dx = x as f32 + 0.5 - center.0;
    let dy = y as f32 + 0.5 - center.1;
    let radius = dx.hypot(dy);
    let angle = dy.atan2(dx);
    let pitch = tile.width.max(tile.height).max(1) as f32;
    let a = pitch / TAU;
    let step = 3.0 / radius.max(1.0);
    let base_turn = ((radius / a - angle) / TAU).round();
    let mut best: Option<(f32, u64, [u8; 4])> = None;
    let mut nearest: Option<(f32, u64, i32, i32)> = None;
    for turn in -1..=1 {
        for sub in -1..=1 {
            let t = angle + (base_turn + turn as f32) * TAU + sub as f32 * step;
            if t < 0.0 {
                continue;
            }
            let r = a * t;
            let sx = r * t.cos();
            let sy = r * t.sin();
            let lx = dx - sx;
            let ly = dy - sy;
            let distance = lx * lx + ly * ly;
            let stamp = hash3(sx.round() as i64, sy.round() as i64, 4);
            let angle = t + 19.0 * std::f32::consts::PI / 12.0;
            let (rx, ry) = inverse_rotated(tile, lx, ly, angle);
            let u = rx.floor() as i32;
            let v = ry.floor() as i32;
            if u >= 0
                && v >= 0
                && u < tile.width
                && v < tile.height
                && best.is_none_or(|(current, _, _)| distance < current)
            {
                best = Some((distance, stamp, softened(tile, u, v)));
            }
            if nearest.is_none_or(|(current, _, _, _)| distance < current) {
                nearest = Some((distance, stamp, u, v));
            }
        }
    }
    if let Some((_, seed, pixel)) = best {
        tinted(pixel, tint(seed))
    } else if let Some((_, seed, u, v)) = nearest {
        tinted(softened(tile, u, v), tint(seed))
    } else {
        [0; 4]
    }
}

/// Symmetry Fill's default `wallpaperP6M`: a hexagonal lattice with a mirrored
/// six-sector tile mapping around each point.
fn symmetry(tile: &RgbaImage, x: i32, y: i32) -> [u8; 4] {
    let w = tile.width.max(1);
    let h = tile.height.max(1);
    let px = x as f32 + 0.5;
    let py = y as f32 + 0.5;
    let j = (py / SYMMETRY_AY).round();
    let i = (px / SYMMETRY_AX - py / (2.0 * SYMMETRY_AY)).round();
    let lx = px - (i * SYMMETRY_AX + j * SYMMETRY_AX * 0.5);
    let ly = py - j * SYMMETRY_AY;
    let sector = (ly.atan2(lx) / (std::f32::consts::PI / 3.0)).round();
    let (sin, cos) = (-sector * std::f32::consts::PI / 3.0).sin_cos();
    let mut rx = cos * lx - sin * ly;
    let ry = sin * lx + cos * ly;
    if (sector as i32).rem_euclid(2) == 0 {
        rx = -rx;
    }
    let u = (rx.floor() as i32).rem_euclid(w);
    let v = (ry.floor() as i32).rem_euclid(h);
    let seed = hash3(i as i64, j as i64, sector as i64 as u64);
    tinted(softened(tile, u, v), tint(seed))
}

/// The colour a scripted fill lays at document pixel `(x, y)`.
pub fn sample(tile: &RgbaImage, script: i32, x: i32, y: i32, center: (f32, f32)) -> Rgba {
    if tile.width <= 0 || tile.height <= 0 {
        return Rgba {
            r: 0,
            g: 0,
            b: 0,
            a: 0,
        };
    }
    let [r, g, b, a] = match script {
        1 => brick(tile, x, y),
        2 => cross_weave(tile, x, y),
        3 => random(tile, x, y),
        4 => spiral(tile, x, y, center),
        5 => symmetry(tile, x, y),
        _ => tile.get(x.rem_euclid(tile.width), y.rem_euclid(tile.height)),
    };
    Rgba { r, g, b, a }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn tile() -> RgbaImage {
        RgbaImage {
            width: 3,
            height: 2,
            data: vec![
                [255, 0, 0, 255],
                [0, 255, 0, 255],
                [0, 0, 255, 255],
                [255, 255, 0, 255],
                [0, 255, 255, 255],
                [255, 0, 255, 255],
            ],
        }
    }

    #[test]
    fn scripts_are_deterministic_and_distinct() {
        let tile = tile();
        let render = |script| {
            (-24..24)
                .flat_map(|y| (-24..24).map(move |x| (x, y)))
                .map(|(x, y)| sample(&tile, script, x, y, (0.0, 0.0)))
                .collect::<Vec<_>>()
        };
        let layouts: Vec<_> = (1..=5).map(render).collect();
        for (index, layout) in layouts.iter().enumerate() {
            assert_eq!(*layout, render(index as i32 + 1));
            for previous in &layouts[..index] {
                assert_ne!(layout, previous);
            }
        }
    }

    #[test]
    fn brick_tint_matches_the_shifted_tile() {
        let tile = RgbaImage {
            width: 7,
            height: 5,
            data: vec![[100, 100, 100, 255]; 35],
        };
        // Odd rows shift by three pixels, so the tile starting at x = 4 spans
        // x = 4..=10; both samples must share the same tint cell.
        assert_eq!(
            sample(&tile, 1, 4, 5, (0.0, 0.0)),
            sample(&tile, 1, 9, 5, (0.0, 0.0))
        );
        assert_ne!(
            sample(&tile, 1, 3, 5, (0.0, 0.0)),
            sample(&tile, 1, 4, 5, (0.0, 0.0))
        );
    }

    #[test]
    fn cross_weave_places_the_four_markers() {
        let mut data = vec![[0, 0, 0, 255]; 35];
        data[0] = [255, 0, 0, 255];
        let tile = RgbaImage {
            width: 7,
            height: 5,
            data,
        };
        let mut reds = Vec::new();
        for y in 0..12 {
            for x in 0..12 {
                let pixel = sample(&tile, 2, x, y, (0.0, 0.0));
                if pixel.r > 100 && pixel.r > pixel.g + 50 && pixel.r > pixel.b + 50 {
                    reds.push((x, y));
                }
            }
        }
        assert_eq!(reds, vec![(0, 5), (1, 6), (11, 6), (6, 11)]);
    }

    #[test]
    fn random_is_dense_and_spiral_covers_the_canvas() {
        let tile = RgbaImage {
            width: 7,
            height: 5,
            data: vec![[100, 100, 100, 255]; 35],
        };
        let mut random_covered = 0;
        for y in -24..24 {
            for x in -24..24 {
                if sample(&tile, 3, x, y, (0.0, 0.0)).a != 0 {
                    random_covered += 1;
                }
                assert_ne!(
                    sample(&tile, 4, x, y, (0.0, 0.0)).a,
                    0,
                    "spiral leaves ({x},{y}) empty"
                );
            }
        }
        // The capture is fully covered; the jittered scatter is dense rather
        // than a sparse set of stamps.
        assert!(
            random_covered as f32 / (48.0 * 48.0) > 0.9,
            "random fill covered only {random_covered} of 2304 pixels"
        );
    }

    #[test]
    fn symmetry_covers_every_pixel() {
        let tile = tile();
        for y in -20..20 {
            for x in -20..20 {
                assert_ne!(sample(&tile, 5, x, y, (0.0, 0.0)).a, 0);
            }
        }
    }
}
