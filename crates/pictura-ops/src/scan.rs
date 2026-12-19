//! Approximate detection of separated photographs on a uniform scan bed.

use crate::{validate, OpsError};
use pictura_core::PixelBuffer;

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct PhotoRect {
    pub center_x: f64,
    pub center_y: f64,
    pub width: f64,
    pub height: f64,
    /// Clockwise angle in degrees, normalized to [-45, 45).
    pub angle: f64,
}

/// The threshold detector needs a uniform border and a connected contrasting
/// outline around each photograph. It is an approximation, not an Adobe oracle.
pub fn detect_photos(image: &PixelBuffer) -> Result<Vec<PhotoRect>, OpsError> {
    detect_photos_with_refusal_for_test(image, false)
}

#[doc(hidden)]
pub fn detect_photos_with_refusal_for_test(
    image: &PixelBuffer,
    refuse_memory: bool,
) -> Result<Vec<PhotoRect>, OpsError> {
    let n = validate(image)?;
    if image.width < 3 || image.height < 3 {
        return Err(OpsError::Unsupported(
            "scan detection requires an image of at least 3 by 3 pixels".into(),
        ));
    }
    let working = u64::try_from(n)
        .ok()
        .and_then(|n| n.checked_mul(96))
        .ok_or_else(|| OpsError::InvalidParams("scan working memory overflow".into()))?;
    if refuse_memory {
        return Err(pictura_core::memory::MemoryError::Insufficient {
            purpose: "scan detection",
            bytes: working,
        }
        .into());
    }
    let _memory = pictura_core::memory::governor().reserve(working, "scan detection")?;
    let (w, h) = (image.width as usize, image.height as usize);
    let mut background = [0; 3];
    for (channel, component) in background.iter_mut().enumerate() {
        let channel = if image.channels < 3 { 0 } else { channel };
        let mut border = Vec::with_capacity(2 * (w + h));
        for x in 0..w {
            border.push(image.data[channel * n + x]);
            border.push(image.data[channel * n + (h - 1) * w + x]);
        }
        for y in 1..h - 1 {
            border.push(image.data[channel * n + y * w]);
            border.push(image.data[channel * n + y * w + w - 1]);
        }
        let mid = border.len() / 2;
        border.select_nth_unstable(mid);
        *component = border[mid];
    }
    // ponytail: fixed contrast and connected outlines limit detection to well-separated scans.
    let mut foreground = vec![false; n];
    for (i, flag) in foreground.iter_mut().enumerate() {
        *flag = (0..3).any(|c| {
            let plane = if image.channels < 3 { 0 } else { c };
            image.data[plane * n + i].abs_diff(background[c]) >= 30
        });
    }
    let mut result = Vec::new();
    for start in 0..n {
        if !foreground[start] {
            continue;
        }
        foreground[start] = false;
        let mut stack = vec![start];
        let mut points = Vec::new();
        let mut touches_edge = false;
        while let Some(i) = stack.pop() {
            let (x, y) = (i % w, i / w);
            touches_edge |= x == 0 || y == 0 || x + 1 == w || y + 1 == h;
            points.push((x as i32, y as i32));
            for yy in y.saturating_sub(1)..=(y + 1).min(h - 1) {
                for xx in x.saturating_sub(1)..=(x + 1).min(w - 1) {
                    let j = yy * w + xx;
                    if foreground[j] {
                        foreground[j] = false;
                        stack.push(j);
                    }
                }
            }
        }
        if points.len() >= 64 && !touches_edge {
            if let Some(rect) = enclosing_rect(points) {
                if result.len() == 256 {
                    return Err(OpsError::InvalidParams(
                        "too many scan photo candidates".into(),
                    ));
                }
                result.push(rect);
            }
        }
    }
    // Detached detail inside a photo belongs to the enclosing candidate.
    let candidates = result;
    let mut result: Vec<_> = candidates
        .iter()
        .copied()
        .filter(|inner| !candidates.iter().any(|outer| contains_photo(outer, inner)))
        .collect();
    result.sort_by(|a, b| {
        a.center_y
            .total_cmp(&b.center_y)
            .then(a.center_x.total_cmp(&b.center_x))
            .then(a.angle.total_cmp(&b.angle))
    });
    Ok(result)
}

fn contains_photo(outer: &PhotoRect, inner: &PhotoRect) -> bool {
    if outer.width * outer.height <= inner.width * inner.height {
        return false;
    }
    let (outer_sin, outer_cos) = outer.angle.to_radians().sin_cos();
    let (inner_sin, inner_cos) = inner.angle.to_radians().sin_cos();
    [-0.5, 0.5].into_iter().all(|x| {
        [-0.5, 0.5].into_iter().all(|y| {
            let (u, v) = (x * inner.width, y * inner.height);
            let dx = inner.center_x + u * inner_cos - v * inner_sin - outer.center_x;
            let dy = inner.center_y + u * inner_sin + v * inner_cos - outer.center_y;
            (dx * outer_cos + dy * outer_sin).abs() <= outer.width / 2.0
                && (-dx * outer_sin + dy * outer_cos).abs() <= outer.height / 2.0
        })
    })
}

fn cross(a: (i32, i32), b: (i32, i32), c: (i32, i32)) -> i64 {
    i64::from(b.0 - a.0) * i64::from(c.1 - a.1) - i64::from(b.1 - a.1) * i64::from(c.0 - a.0)
}

fn enclosing_rect(mut points: Vec<(i32, i32)>) -> Option<PhotoRect> {
    points.sort_unstable();
    points.dedup();
    if points.len() < 3 {
        return None;
    }
    let mut hull = Vec::new();
    for &p in &points {
        while hull.len() >= 2 && cross(hull[hull.len() - 2], hull[hull.len() - 1], p) <= 0 {
            hull.pop();
        }
        hull.push(p);
    }
    let lower = hull.len();
    for &p in points.iter().rev().skip(1) {
        while hull.len() > lower && cross(hull[hull.len() - 2], hull[hull.len() - 1], p) <= 0 {
            hull.pop();
        }
        hull.push(p);
    }
    hull.pop();
    if hull.len() < 3 {
        return None;
    }
    let mut best: Option<(f64, PhotoRect)> = None;
    for i in 0..hull.len() {
        let (a, b) = (hull[i], hull[(i + 1) % hull.len()]);
        let mut angle = f64::from(b.1 - a.1)
            .atan2(f64::from(b.0 - a.0))
            .to_degrees();
        while angle < -45.0 {
            angle += 90.0;
        }
        while angle >= 45.0 {
            angle -= 90.0;
        }
        let (sin, cos) = angle.to_radians().sin_cos();
        let (mut min_x, mut max_x, mut min_y, mut max_y) = (
            f64::INFINITY,
            f64::NEG_INFINITY,
            f64::INFINITY,
            f64::NEG_INFINITY,
        );
        for &(x, y) in &hull {
            let (x, y) = (f64::from(x), f64::from(y));
            let (u, v) = (x * cos + y * sin, -x * sin + y * cos);
            min_x = min_x.min(u);
            max_x = max_x.max(u);
            min_y = min_y.min(v);
            max_y = max_y.max(v);
        }
        let (u, v) = ((min_x + max_x) / 2.0, (min_y + max_y) / 2.0);
        let rect = PhotoRect {
            center_x: u * cos - v * sin,
            center_y: u * sin + v * cos,
            width: max_x - min_x + 1.0,
            height: max_y - min_y + 1.0,
            angle,
        };
        let area = rect.width * rect.height;
        if best.as_ref().is_none_or(|(old_area, old)| {
            area < *old_area - 1e-8 || ((area - *old_area).abs() <= 1e-8 && angle < old.angle)
        }) {
            best = Some((area, rect));
        }
    }
    best.map(|(_, rect)| rect)
}
