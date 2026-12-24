use super::*;

/// For each pixel, the colour of the neighbour whose brightness is the median
/// of those in a square window `reach` either side.
///
/// A whole pixel, not a median per channel: taking each channel's own median
/// mixes colours that were never next to each other and turns the spray to
/// mush. Choosing one of the sprayed pixels keeps the picture's own palette,
/// which is what gives each droplet a hard edge.
pub(crate) fn median_pixel(source: &Pixmap, reach: i32) -> Option<Pixmap> {
    let (w, h) = (source.width() as i32, source.height() as i32);
    let mut out = source.clone_cancellable()?;
    let job = crate::cancel::current();
    let completed = std::sync::atomic::AtomicU64::new(0);
    let stride = out.stride();
    out.as_bytes_mut()
        .par_chunks_exact_mut(stride)
        .enumerate()
        .try_for_each(|(y, row)| {
            if crate::cancel::row_start(job.as_ref(), &completed, "brush-pixel-median") {
                return None;
            }
            let y = y as i32;
            let (top, bottom) = ((y - reach).max(0), (y + reach).min(h - 1));
            let mut samples: Vec<(u32, usize)> =
                Vec::with_capacity(((2 * reach + 1) * (2 * reach + 1)) as usize);
            for x in 0..w {
                if crate::cancel::cancelled(job.as_ref()) {
                    return None;
                }
                samples.clear();
                let (left, right) = ((x - reach).max(0), (x + reach).min(w - 1));
                for sy in top..=bottom {
                    for sx in left..=right {
                        let i = (sy * w + sx) as usize * 4;
                        let p = &source.as_bytes()[i..i + 3];
                        let luma = 299 * p[0] as u32 + 587 * p[1] as u32 + 114 * p[2] as u32;
                        samples.push((luma, i));
                    }
                }
                let mid = samples.len() / 2;
                let (_, i) = *samples.select_nth_unstable_by_key(mid, |s| s.0).1;
                let o = x as usize * 4;
                row[o..o + 3].copy_from_slice(&source.as_bytes()[i..i + 3]);
            }
            completed.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
            Some(())
        })?;
    Some(out)
}

/// Average a field along a straight line at `angle`, `length` long.
pub(crate) fn streak_field(
    field: &[f32],
    w: usize,
    h: usize,
    angle: f32,
    length: f32,
) -> Option<Vec<f32>> {
    let radians = angle.to_radians();
    let (dx, dy) = (radians.cos(), -radians.sin());
    let steps = (length.round() as i32).max(1) / 2;
    brush_field(w * h, |i| {
        let (x, y) = (i % w, i / w);
        let (mut total, mut count) = (0.0f32, 0.0f32);
        for step in -steps..=steps {
            let sx = (x as f32 + dx * step as f32).round() as i32;
            let sy = (y as f32 + dy * step as f32).round() as i32;
            if sx < 0 || sy < 0 || sx >= w as i32 || sy >= h as i32 {
                continue;
            }
            total += field[sy as usize * w + sx as usize];
            count += 1.0;
        }
        total / count.max(1.0)
    })
}

/// For each pixel, the colour of the sample whose brightness is the median of
/// those along a line through it, `length` long.
pub(crate) fn median_along(source: &Pixmap, along: (f32, f32), length: f32) -> Option<Pixmap> {
    let (w, h) = (source.width() as i32, source.height() as i32);
    let steps = (length.round() as i32).max(1) / 2;
    let offsets: Vec<(i32, i32)> = (-steps..=steps)
        .map(|s| {
            (
                (along.0 * s as f32).round() as i32,
                (along.1 * s as f32).round() as i32,
            )
        })
        .collect();
    let job = crate::cancel::current();
    let completed = std::sync::atomic::AtomicU64::new(0);
    let mut out = source.clone_cancellable()?;
    let stride = out.stride();
    out.as_bytes_mut()
        .par_chunks_exact_mut(stride)
        .enumerate()
        .try_for_each(|(y, row)| {
            if crate::cancel::row_start(job.as_ref(), &completed, "stroke-median") {
                return None;
            }
            let _completed = crate::cancel::Completed(job.as_ref().map(|_| &completed));
            let mut samples: Vec<(u32, usize)> = Vec::with_capacity(offsets.len());
            for x in 0..w {
                if (x as usize).is_multiple_of(64) && crate::cancel::cancelled(job.as_ref()) {
                    return None;
                }
                samples.clear();
                for &(dx, dy) in &offsets {
                    let (sx, sy) = (x + dx, y as i32 + dy);
                    if sx < 0 || sy < 0 || sx >= w || sy >= h {
                        continue;
                    }
                    let i = (sy * w + sx) as usize * 4;
                    let p = &source.as_bytes()[i..i + 3];
                    let luma = 299 * p[0] as u32 + 587 * p[1] as u32 + 114 * p[2] as u32;
                    samples.push((luma, i));
                }
                let mid = samples.len() / 2;
                let (_, i) = *samples.select_nth_unstable_by_key(mid, |s| s.0).1;
                let o = x as usize * 4;
                row[o..o + 3].copy_from_slice(&source.as_bytes()[i..i + 3]);
            }
            Some(())
        })?;
    if crate::cancel::cancelled(job.as_ref()) {
        None
    } else {
        Some(out)
    }
}

/// Sobel magnitude of a field, clamped at the edges.
pub(crate) fn sobel(field: &[f32], w: usize, h: usize) -> Option<Vec<f32>> {
    let job = crate::cancel::current();
    let len = w * h;
    let mut out = Vec::with_capacity(len);
    while out.len() < len {
        if (!out.is_empty()
            && crate::cancel::checkpoint(job.as_ref(), "sobel-allocate", out.len() as u64))
            || crate::cancel::cancelled(job.as_ref())
        {
            return None;
        }
        out.resize(out.len().saturating_add(4096).min(len), 0.0f32);
    }
    let completed = std::sync::atomic::AtomicU64::new(0);
    out.par_chunks_exact_mut(w)
        .enumerate()
        .try_for_each(|(y, row)| {
            if crate::cancel::row_start(job.as_ref(), &completed, "sobel-row") {
                return None;
            }
            let _completed = crate::cancel::Completed(job.as_ref().map(|_| &completed));
            let (up, down) = (y.saturating_sub(1), (y + 1).min(h - 1));
            for (x, slot) in row.iter_mut().enumerate() {
                if x.is_multiple_of(256) && crate::cancel::cancelled(job.as_ref()) {
                    return None;
                }
                let (left, right) = (x.saturating_sub(1), (x + 1).min(w - 1));
                let at = |xx: usize, yy: usize| field[yy * w + xx];
                let gx = at(right, up) + 2.0 * at(right, y) + at(right, down)
                    - at(left, up)
                    - 2.0 * at(left, y)
                    - at(left, down);
                let gy = at(left, down) + 2.0 * at(x, down) + at(right, down)
                    - at(left, up)
                    - 2.0 * at(x, up)
                    - at(right, up);
                *slot = (gx * gx + gy * gy).sqrt();
            }
            Some(())
        })?;
    Some(out)
}

/// Fill whatever the mask encloses: everything outside it that cannot be
/// reached from the edge of the frame is inside it.
pub(crate) fn fill_holes(field: &[f32], w: usize, h: usize) -> Option<Vec<f32>> {
    let inside = |v: f32| v > 0.5;
    let mut ground = brush_field(w * h, |_| false)?;
    let job = crate::cancel::current();
    let mut queue: Vec<usize> = Vec::new();
    let open = |i: usize, ground: &mut Vec<bool>, queue: &mut Vec<usize>| {
        if !ground[i] && !inside(field[i]) {
            ground[i] = true;
            queue.push(i);
        }
    };
    for x in 0..w {
        if x % 256 == 0 && crate::cancel::cancelled(job.as_ref()) {
            return None;
        }
        open(x, &mut ground, &mut queue);
        open((h - 1) * w + x, &mut ground, &mut queue);
    }
    for y in 0..h {
        if y % 256 == 0 && crate::cancel::cancelled(job.as_ref()) {
            return None;
        }
        open(y * w, &mut ground, &mut queue);
        open(y * w + w - 1, &mut ground, &mut queue);
    }
    let mut visited = 0u64;
    while let Some(i) = queue.pop() {
        if visited.is_multiple_of(256)
            && (crate::cancel::cancelled(job.as_ref())
                || (visited > 0 && crate::cancel::checkpoint(job.as_ref(), "brush-flood", visited)))
        {
            return None;
        }
        visited += 1;
        let (x, y) = (i % w, i / w);
        if x > 0 {
            open(i - 1, &mut ground, &mut queue);
        }
        if x + 1 < w {
            open(i + 1, &mut ground, &mut queue);
        }
        if y > 0 {
            open(i - w, &mut ground, &mut queue);
        }
        if y + 1 < h {
            open(i + w, &mut ground, &mut queue);
        }
    }
    brush_field(field.len(), |i| {
        if ground[i] {
            field[i]
        } else {
            field[i].max(1.0)
        }
    })
}

/// Stop up the gaps in a mask that are narrower than `reach`, leaving its
/// outside edge where it was.
///
/// By blurring and cutting rather than by spreading and pulling back over a
/// square window: the square leaves square corners, and they show as
/// rectangular blocks wherever a shape has a hole in it. What is left is
/// taken together with the mask it started from, so the edge stays crisp.
pub(crate) fn close_gaps(field: &[f32], w: usize, h: usize, reach: f32) -> Option<Vec<f32>> {
    let mut spread = copy_field(field)?;
    blur_field(&mut spread, w, h, reach * 0.5);
    if brush_stopped() {
        return None;
    }
    brush_field(field.len(), |i| {
        field[i].max(if spread[i] > CLOSE_CUT { 1.0 } else { 0.0 })
    })
}

/// How much of a neighbourhood must be inside the mask for a gap in it to
/// count as stopped up.
const CLOSE_CUT: f32 = 0.5;

/// [`widest_nearby`] over a plain field.
pub(crate) fn widest_nearby_field(
    field: &[f32],
    w: usize,
    h: usize,
    radius: usize,
) -> Option<Vec<f32>> {
    let mut out = copy_field(field)?;
    widest_nearby(&mut out, w, h, radius);
    if brush_stopped() {
        None
    } else {
        Some(out)
    }
}

/// Replace each value with the largest within `radius` of it, across then
/// down.
pub(crate) fn widest_nearby(field: &mut [f32], w: usize, h: usize, radius: usize) {
    if radius == 0 {
        return;
    }
    let job = crate::cancel::current();
    let completed = std::sync::atomic::AtomicU64::new(0);
    let Some(scratch) = copy_field(field) else {
        return;
    };
    let _: Option<()> = field
        .par_chunks_exact_mut(w)
        .enumerate()
        .try_for_each(|(y, row)| {
            if crate::cancel::row_start(job.as_ref(), &completed, "widest-horizontal") {
                return None;
            }
            let _completed = crate::cancel::Completed(job.as_ref().map(|_| &completed));
            let line = &scratch[y * w..(y + 1) * w];
            for (x, slot) in row.iter_mut().enumerate() {
                if x.is_multiple_of(256) && crate::cancel::cancelled(job.as_ref()) {
                    return None;
                }
                let (from, to) = (x.saturating_sub(radius), (x + radius + 1).min(w));
                // Seeded at negative infinity, not zero: a field with negative
                // values in it — an inverted mask, say — would otherwise come
                // back as all zeroes.
                *slot = line[from..to]
                    .iter()
                    .copied()
                    .fold(f32::NEG_INFINITY, f32::max);
            }
            Some(())
        });
    if crate::cancel::cancelled(job.as_ref()) {
        return;
    }
    let Some(scratch) = copy_field(field) else {
        return;
    };
    let completed = std::sync::atomic::AtomicU64::new(0);
    let _: Option<()> = field
        .par_chunks_exact_mut(w)
        .enumerate()
        .try_for_each(|(y, row)| {
            if crate::cancel::row_start(job.as_ref(), &completed, "widest-vertical") {
                return None;
            }
            let _completed = crate::cancel::Completed(job.as_ref().map(|_| &completed));
            let (from, to) = (y.saturating_sub(radius), (y + radius + 1).min(h));
            for (x, slot) in row.iter_mut().enumerate() {
                if x.is_multiple_of(256) && crate::cancel::cancelled(job.as_ref()) {
                    return None;
                }
                *slot = (from..to)
                    .map(|yy| scratch[yy * w + x])
                    .fold(f32::NEG_INFINITY, f32::max);
            }
            Some(())
        });
}

pub(super) fn copy_field(field: &[f32]) -> Option<Vec<f32>> {
    let job = crate::cancel::current();
    let mut out = Vec::with_capacity(field.len());
    for chunk in field.chunks(1024) {
        if (!out.is_empty()
            && crate::cancel::checkpoint(job.as_ref(), "widest-copy", out.len() as u64))
            || crate::cancel::cancelled(job.as_ref())
        {
            return None;
        }
        out.extend_from_slice(chunk);
    }
    Some(out)
}
