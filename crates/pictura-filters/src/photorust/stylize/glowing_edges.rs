use super::*;

/// CS6's ranges for Glowing Edges, which its three sliders run over.
pub const GLOW_WIDTH: std::ops::RangeInclusive<u32> = 1..=14;

pub const GLOW_BRIGHTNESS: std::ops::RangeInclusive<u32> = 0..=20;

pub const GLOW_SMOOTHNESS: std::ops::RangeInclusive<u32> = 1..=15;

/// How much Gaussian each step of Smoothness is worth, in pixels of radius.
pub(crate) const GLOW_SMOOTHING: f32 = 0.3;

/// Glowing Edges: the picture's edges lit up on a black ground.
///
/// It is Find Edges the other way about — the raw gradient kept rather than
/// inverted, so what changes glows and what is flat goes black — with the
/// three controls CS6 gives it:
///
/// * **Smoothness** blurs the picture before the gradient is taken, so grain
///   and fine texture stop registering as edges and only real boundaries
///   light up.
/// * **Edge Width** thickens the line afterwards, by letting each pixel take
///   the brightest gradient within half that width of it.
/// * **Edge Brightness** is the gain on the result, and the reason the lines
///   blow out to white at the top of its range.
///
/// The gradient is taken channel by channel, which is where the colour comes
/// from: a pink petal against dark ground steps furthest in red, so its outline
/// glows magenta, while a boundary all three channels cross comes back white.
/// On brightness alone every edge would be the same grey.
///
/// Note that CS6 keeps this one in the Filter Gallery rather than in the
/// Filter ▸ Stylize submenu. The Gallery is not built (docs/ROADMAP.md), so the
/// submenu is where it is reachable from.
///
/// No GPU path, for the reason the rest of this family has none: it would
/// upload its input and read the result straight back
/// (docs/gpu-migration.md). The blur inside it does go through the backend.
pub fn glowing_edges(pixmap: &mut Pixmap, width: u32, brightness: u32, smoothness: u32) {
    if pixmap.is_empty() {
        return;
    }
    let job = crate::cancel::current();
    let smoothness = smoothness.clamp(*GLOW_SMOOTHNESS.start(), *GLOW_SMOOTHNESS.end());
    let width = width.clamp(*GLOW_WIDTH.start(), *GLOW_WIDTH.end());
    let brightness = brightness.clamp(*GLOW_BRIGHTNESS.start(), *GLOW_BRIGHTNESS.end());

    // Smoothness first: the gradient is taken on the blurred copy, so what
    // the blur removed never becomes an edge in the first place.
    let Some(mut smoothed) = pixmap.clone_cancellable() else {
        return;
    };
    crate::photorust::convolve::gaussian_blur_accelerated(
        &mut smoothed,
        smoothness as f32 * GLOW_SMOOTHING,
    );
    // Premultiplied, as the rest of the convolution family is: on a layer
    // with soft edges, straight-alpha neighbours would read the hidden colour
    // of transparent pixels as a step and ring the subject with a glow it
    // does not have.
    if crate::cancel::cancelled(job.as_ref()) {
        return;
    }
    smoothed.premultiply();
    if crate::cancel::cancelled(job.as_ref()) {
        return;
    }

    let Some(mut edges) = gradient(&smoothed) else {
        return;
    };
    if width / 2 > 0 {
        let Some(dilated) = crate::photorust::convolve::dilate(&edges, (width / 2) as i32) else {
            return;
        };
        edges = dilated;
    }

    // Edge Brightness is a plain gain, and CS6's 6 is about life-size.
    let gain = brightness as f32 / 5.0;
    let completed = std::sync::atomic::AtomicU64::new(0);
    let stride = pixmap.stride();
    let edges = &edges;
    let _: Option<()> = pixmap
        .as_bytes_mut()
        .par_chunks_exact_mut(stride)
        .enumerate()
        .try_for_each(|(row, out)| {
            if crate::cancel::row_start(job.as_ref(), &completed, "glow-output") {
                return None;
            }
            let _completed = crate::cancel::Completed(job.as_ref().map(|_| &completed));
            let y = row as i32;
            for x in 0..edges.width() as i32 {
                if (x as usize).is_multiple_of(64) && crate::cancel::cancelled(job.as_ref()) {
                    return None;
                }
                let lit = edges.get(x, y);
                let i = x as usize * 4;
                for (c, value) in [lit.r, lit.g, lit.b].into_iter().enumerate() {
                    out[i + c] = (value as f32 * gain).min(255.0) as u8;
                }
                // Alpha stands: lighting the edges does not change the
                // layer's shape.
            }
            Some(())
        });
}

/// The raw Sobel magnitude of each channel, as a picture in its own right.
///
/// Shared ground with [`find_edges`], which inverts this and draws it on
/// white; here it is what glows.
pub(crate) fn gradient(source: &Pixmap) -> Option<Pixmap> {
    let job = crate::cancel::current();
    let completed = std::sync::atomic::AtomicU64::new(0);
    let width = source.width() as i32;
    let height = source.height() as i32;
    let mut out = source.clone_cancellable()?;

    let stride = out.stride();
    out.as_bytes_mut()
        .par_chunks_exact_mut(stride)
        .enumerate()
        .try_for_each(|(row, out)| {
            if crate::cancel::row_start(job.as_ref(), &completed, "glow-gradient") {
                return None;
            }
            let _completed = crate::cancel::Completed(job.as_ref().map(|_| &completed));
            let y = row as i32;
            for x in 0..width {
                if (x as usize).is_multiple_of(64) && crate::cancel::cancelled(job.as_ref()) {
                    return None;
                }
                // Clamp-to-edge, so the border does not read as a cliff and
                // light up all the way round the frame.
                let sample = |dx: i32, dy: i32| {
                    source.get((x + dx).clamp(0, width - 1), (y + dy).clamp(0, height - 1))
                };
                let (tl, t, tr) = (sample(-1, -1), sample(0, -1), sample(1, -1));
                let (l, r) = (sample(-1, 0), sample(1, 0));
                let (bl, b, br) = (sample(-1, 1), sample(0, 1), sample(1, 1));

                let i = x as usize * 4;
                for c in 0..3 {
                    let pick = |p: Rgba8| match c {
                        0 => p.r as f32,
                        1 => p.g as f32,
                        _ => p.b as f32,
                    };
                    let gx =
                        -pick(tl) - 2.0 * pick(l) - pick(bl) + pick(tr) + 2.0 * pick(r) + pick(br);
                    let gy =
                        -pick(tl) - 2.0 * pick(t) - pick(tr) + pick(bl) + 2.0 * pick(b) + pick(br);
                    out[i + c] = (gx * gx + gy * gy).sqrt().min(255.0) as u8;
                }
                out[i + 3] = 255;
            }
            Some(())
        })?;
    Some(out)
}
