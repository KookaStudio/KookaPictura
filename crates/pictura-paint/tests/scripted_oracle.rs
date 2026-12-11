//! Oracle for the CS6 scripted-pattern captures (#1806).
//!
//! The committed fixtures under `tests/fixtures/cs6-scripted/` are black-box
//! Photoshop CS6 exports made with the fixed 7x5 asymmetric tile. The layouts
//! cannot be pixel-identical because CS6 applies its own per-tile colour and
//! brightness randomness, so the checks compare the visual envelope: channel
//! mean/spread, lattice autocorrelation, radial structure and a blurred pixel
//! difference. Regenerate the raw fixtures with
//! `python3 scripts/cs6_scripted_capture.py`.

use std::path::PathBuf;

use pictura_paint::healing::RgbaImage;
use pictura_paint::scripted;

fn fixtures() -> PathBuf {
    PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("tests/fixtures/cs6-scripted")
}

fn read_rgba(name: &str) -> Vec<[u8; 4]> {
    let path = fixtures().join(name);
    let bytes = std::fs::read(&path)
        .unwrap_or_else(|error| panic!("cannot read {} ({error})", path.display()));
    assert_eq!(bytes.len() % 4, 0, "{name}: raw RGBA length");
    bytes
        .as_chunks::<4>()
        .0
        .iter()
        .map(|pixel| [pixel[0], pixel[1], pixel[2], pixel[3]])
        .collect()
}

fn tile() -> RgbaImage {
    RgbaImage {
        width: 7,
        height: 5,
        data: read_rgba("tile_geometry.rgba"),
    }
}

struct Capture {
    width: usize,
    height: usize,
    pixels: Vec<[u8; 4]>,
}

fn capture(name: &str, width: usize, height: usize) -> Capture {
    let pixels = read_rgba(&format!("{name}.rgba"));
    assert_eq!(pixels.len(), width * height, "{name}: pixel count");
    Capture {
        width,
        height,
        pixels,
    }
}

fn render(tile: &RgbaImage, script: i32, width: usize, height: usize) -> Vec<[u8; 4]> {
    let center = (width as f32 / 2.0, height as f32 / 2.0);
    let mut out = Vec::with_capacity(width * height);
    for y in 0..height as i32 {
        for x in 0..width as i32 {
            let sample = scripted::sample(tile, script, x, y, center);
            out.push([sample.r, sample.g, sample.b, sample.a]);
        }
    }
    out
}

fn luminance(pixel: &[u8; 4]) -> f32 {
    (pixel[0] as f32 + pixel[1] as f32 + pixel[2] as f32) / 3.0
}

fn stats(pixels: &[[u8; 4]]) -> ([f32; 3], [f32; 3]) {
    let count = pixels.len() as f32;
    let mut mean = [0.0f32; 3];
    for pixel in pixels {
        for channel in 0..3 {
            mean[channel] += pixel[channel] as f32;
        }
    }
    for value in &mut mean {
        *value /= count;
    }
    let mut variance = [0.0f32; 3];
    for pixel in pixels {
        for channel in 0..3 {
            let delta = pixel[channel] as f32 - mean[channel];
            variance[channel] += delta * delta;
        }
    }
    let std = variance.map(|value| (value / count).sqrt());
    (mean, std)
}

/// Pearson correlation of the luminance with itself shifted by `(dx, dy)`.
fn autocorrelation(pixels: &[[u8; 4]], width: usize, height: usize, dx: i32, dy: i32) -> f32 {
    let (mut sum_a, mut sum_b, mut sum_ab, mut sum_aa, mut sum_bb) =
        (0.0f64, 0.0f64, 0.0f64, 0.0f64, 0.0f64);
    let mut count = 0.0f64;
    for y in 0..height as i32 {
        for x in 0..width as i32 {
            let (nx, ny) = (x + dx, y + dy);
            if nx < 0 || ny < 0 || nx >= width as i32 || ny >= height as i32 {
                continue;
            }
            let a = luminance(&pixels[(y as usize) * width + x as usize]) as f64;
            let b = luminance(&pixels[(ny as usize) * width + nx as usize]) as f64;
            sum_a += a;
            sum_b += b;
            sum_ab += a * b;
            sum_aa += a * a;
            sum_bb += b * b;
            count += 1.0;
        }
    }
    let covariance = sum_ab - sum_a * sum_b / count;
    let variance = ((sum_aa - sum_a * sum_a / count) * (sum_bb - sum_b * sum_b / count)).sqrt();
    if variance <= f64::EPSILON {
        1.0
    } else {
        (covariance / variance) as f32
    }
}

/// A one-bit map of the tile's corner markers. It survives the per-tile colour
/// randomness, so its autocorrelation checks the lattice even when luminance
/// does not repeat.
fn marker_map(pixels: &[[u8; 4]]) -> Vec<f32> {
    pixels
        .iter()
        .map(|pixel| {
            let [r, g, b] = [pixel[0] as i32, pixel[1] as i32, pixel[2] as i32];
            let red = r - g.max(b);
            let green = g - r.max(b);
            let blue = b - r.max(g);
            let white = r.min(g).min(b);
            f32::from(red > 170 || green > 170 || blue > 170 || white > 215)
        })
        .collect()
}

fn marker_autocorrelation(map: &[f32], width: usize, height: usize, dx: i32, dy: i32) -> f32 {
    let (mut sum_a, mut sum_b, mut sum_ab, mut sum_aa, mut sum_bb) =
        (0.0f64, 0.0f64, 0.0f64, 0.0f64, 0.0f64);
    let mut count = 0.0f64;
    for y in 0..height as i32 {
        for x in 0..width as i32 {
            let (nx, ny) = (x + dx, y + dy);
            if nx < 0 || ny < 0 || nx >= width as i32 || ny >= height as i32 {
                continue;
            }
            let a = map[(y as usize) * width + x as usize] as f64;
            let b = map[(ny as usize) * width + nx as usize] as f64;
            sum_a += a;
            sum_b += b;
            sum_ab += a * b;
            sum_aa += a * a;
            sum_bb += b * b;
            count += 1.0;
        }
    }
    let covariance = sum_ab - sum_a * sum_b / count;
    let variance = ((sum_aa - sum_a * sum_a / count) * (sum_bb - sum_b * sum_b / count)).sqrt();
    if variance <= f64::EPSILON {
        1.0
    } else {
        (covariance / variance) as f32
    }
}

fn box_blur(pixels: &[[u8; 4]], width: usize, height: usize, radius: usize) -> Vec<[f32; 3]> {
    let mut out = vec![[0.0f32; 3]; width * height];
    for y in 0..height {
        for x in 0..width {
            let mut sum = [0.0f32; 3];
            let mut count = 0.0f32;
            for sy in y.saturating_sub(radius)..=(y + radius).min(height - 1) {
                for sx in x.saturating_sub(radius)..=(x + radius).min(width - 1) {
                    let pixel = pixels[sy * width + sx];
                    for channel in 0..3 {
                        sum[channel] += pixel[channel] as f32;
                    }
                    count += 1.0;
                }
            }
            for channel in 0..3 {
                out[y * width + x][channel] = sum[channel] / count;
            }
        }
    }
    out
}

fn blurred_mae(a: &[[u8; 4]], b: &[[u8; 4]], width: usize, height: usize, radius: usize) -> f32 {
    let a = box_blur(a, width, height, radius);
    let b = box_blur(b, width, height, radius);
    let mut total = 0.0f32;
    for (left, right) in a.iter().zip(&b) {
        for channel in 0..3 {
            total += (left[channel] - right[channel]).abs();
        }
    }
    total / (a.len() * 3) as f32
}

fn radial_profile(pixels: &[[u8; 4]], width: usize, height: usize) -> Vec<f32> {
    let (cx, cy) = (width as f32 / 2.0, height as f32 / 2.0);
    let max_radius = (cx.min(cy) as usize).max(1);
    let mut sums = vec![0.0f32; max_radius];
    let mut counts = vec![0.0f32; max_radius];
    for y in 0..height {
        for x in 0..width {
            let radius = ((x as f32 + 0.5 - cx).hypot(y as f32 + 0.5 - cy)) as usize;
            if radius < max_radius {
                sums[radius] += luminance(&pixels[y * width + x]);
                counts[radius] += 1.0;
            }
        }
    }
    sums.iter()
        .zip(&counts)
        .filter(|(_, count)| **count > 0.0)
        .map(|(sum, count)| sum / count)
        .collect()
}

/// A moving average over the radial profile. The exact spiral phase cannot
/// match CS6's, but the ring envelope can; smoothing removes the phase noise.
fn smooth(profile: &[f32], window: usize) -> Vec<f32> {
    let half = window / 2;
    (0..profile.len())
        .map(|index| {
            let start = index.saturating_sub(half);
            let end = (index + half + 1).min(profile.len());
            profile[start..end].iter().sum::<f32>() / (end - start) as f32
        })
        .collect()
}

fn correlation(a: &[f32], b: &[f32]) -> f32 {
    let count = a.len().min(b.len()) as f32;
    let mean_a = a.iter().sum::<f32>() / count;
    let mean_b = b.iter().sum::<f32>() / count;
    let mut covariance = 0.0;
    let mut variance_a = 0.0;
    let mut variance_b = 0.0;
    for (left, right) in a.iter().zip(b) {
        let da = left - mean_a;
        let db = right - mean_b;
        covariance += da * db;
        variance_a += da * da;
        variance_b += db * db;
    }
    if variance_a <= f32::EPSILON || variance_b <= f32::EPSILON {
        0.0
    } else {
        covariance / (variance_a * variance_b).sqrt()
    }
}

fn assert_envelope(
    name: &str,
    ours: &[[u8; 4]],
    capture: &Capture,
    mean_tolerance: f32,
    std_tolerance: f32,
) {
    let (ours_mean, ours_std) = stats(ours);
    let (capture_mean, capture_std) = stats(&capture.pixels);
    for channel in 0..3 {
        assert!(
            (ours_mean[channel] - capture_mean[channel]).abs() <= mean_tolerance,
            "{name}: channel {channel} mean {:.1} vs {:.1}",
            ours_mean[channel],
            capture_mean[channel]
        );
        assert!(
            (ours_std[channel] - capture_std[channel]).abs() <= std_tolerance,
            "{name}: channel {channel} std {:.1} vs {:.1}",
            ours_std[channel],
            capture_std[channel]
        );
    }
}

fn assert_lattice(
    name: &str,
    ours: &[[u8; 4]],
    capture: &Capture,
    lags: &[(i32, i32)],
    tolerance: f32,
) {
    for &(dx, dy) in lags {
        let expected = autocorrelation(&capture.pixels, capture.width, capture.height, dx, dy);
        let actual = autocorrelation(ours, capture.width, capture.height, dx, dy);
        assert!(
            (actual - expected).abs() <= tolerance,
            "{name}: autocorrelation ({dx},{dy}) {actual:.2} vs {expected:.2}"
        );
    }
}

#[test]
fn plain_matches_tile_anchor() {
    let tile = tile();
    for (name, width, height) in [("plain_256x256", 256, 256), ("plain_257x193", 257, 193)] {
        let capture = capture(name, width, height);
        let ours = render(&tile, 0, width, height);
        assert_eq!(ours, capture.pixels, "{name}: plain tile anchor");
    }
}

#[test]
fn brick_matches_capture() {
    let tile = tile();
    for (name, width, height) in [("brick_256x256", 256, 256), ("brick_257x193", 257, 193)] {
        let capture = capture(name, width, height);
        let ours = render(&tile, 1, width, height);
        assert_envelope(name, &ours, &capture, 3.0, 12.0);
        assert_lattice(name, &ours, &capture, &[(7, 0), (0, 5), (0, 10)], 0.05);
        assert!(
            blurred_mae(&ours, &capture.pixels, width, height, 1) < 15.0,
            "{name}: blurred difference"
        );
    }
}

#[test]
fn crossweave_matches_capture() {
    let tile = tile();
    for (name, width, height) in [
        ("crossweave_256x256", 256, 256),
        ("crossweave_257x193", 257, 193),
    ] {
        let capture = capture(name, width, height);
        let ours = render(&tile, 2, width, height);
        assert_envelope(name, &ours, &capture, 6.0, 5.0);
        let ours_markers = marker_map(&ours);
        let capture_markers = marker_map(&capture.pixels);
        for (dx, dy) in [(12, 0), (0, 12), (24, 0), (0, 24)] {
            let expected = marker_autocorrelation(&capture_markers, width, height, dx, dy);
            let actual = marker_autocorrelation(&ours_markers, width, height, dx, dy);
            assert!(
                (actual - expected).abs() <= 0.05,
                "{name}: marker lattice ({dx},{dy}) {actual:.2} vs {expected:.2}"
            );
        }
        assert!(
            blurred_mae(&ours, &capture.pixels, width, height, 1) < 40.0,
            "{name}: blurred difference"
        );
    }
}

#[test]
fn random_matches_capture_envelope() {
    let tile = tile();
    for (name, width, height) in [
        ("random_256x256_run1", 256, 256),
        ("random_256x256_run2", 256, 256),
        ("random_257x193", 257, 193),
    ] {
        let capture = capture(name, width, height);
        let ours = render(&tile, 3, width, height);
        assert_envelope(name, &ours, &capture, 9.0, 18.0);
        assert!(
            blurred_mae(&ours, &capture.pixels, width, height, 2) < 22.0,
            "{name}: blurred difference"
        );
    }
}

#[test]
fn spiral_matches_capture() {
    let tile = tile();
    for (name, width, height) in [("spiral_256x256", 256, 256), ("spiral_257x193", 257, 193)] {
        let capture = capture(name, width, height);
        let ours = render(&tile, 4, width, height);
        assert_envelope(name, &ours, &capture, 20.0, 25.0);
        let profile = smooth(&radial_profile(&ours, width, height), 5);
        let expected = smooth(&radial_profile(&capture.pixels, width, height), 5);
        assert!(
            correlation(&profile, &expected) > 0.8,
            "{name}: radial profile correlation {:.2}",
            correlation(&profile, &expected)
        );
        assert!(
            blurred_mae(&ours, &capture.pixels, width, height, 2) < 22.0,
            "{name}: blurred difference"
        );
    }
}

#[test]
fn symmetry_matches_capture() {
    let tile = tile();
    for (name, width, height) in [
        ("symmetry_256x256", 256, 256),
        ("symmetry_257x193", 257, 193),
    ] {
        let capture = capture(name, width, height);
        let ours = render(&tile, 5, width, height);
        assert_envelope(name, &ours, &capture, 9.0, 18.0);
        assert_lattice(name, &ours, &capture, &[(20, 0), (10, 17), (0, 35)], 0.18);
        assert!(
            blurred_mae(&ours, &capture.pixels, width, height, 2) < 60.0,
            "{name}: blurred difference"
        );
    }
}

#[test]
#[ignore = "profiling: scripted layout per-pixel cost"]
fn scripted_layout_cost() {
    let tile = tile();
    for script in 1..=5 {
        let start = std::time::Instant::now();
        let rendered = render(&tile, script, 1024, 1024);
        let elapsed = start.elapsed();
        let pixels = 1024.0 * 1024.0;
        println!(
            "script {script}: {elapsed:?} ({:.1} ns/px, {} pixels)",
            elapsed.as_nanos() as f64 / pixels,
            rendered.len()
        );
    }
}

#[test]
fn scripts_replay_identically() {
    let tile = tile();
    for script in 1..=5 {
        assert_eq!(
            render(&tile, script, 64, 64),
            render(&tile, script, 64, 64),
            "script {script} must be deterministic"
        );
    }
}
