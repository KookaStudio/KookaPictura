use super::*;

/// Filter ▸ Pixelate ▸ Color Halftone.
///
/// Reproduces what a printing press does: the picture is separated into cyan,
/// magenta, yellow and black, and each is redrawn as a grid of dots whose size
/// follows how much of that ink the area wants. The four grids are set at
/// different angles so their dots fall between one another rather than on top.
///
/// `max_radius` is the size of a dot at full ink, in pixels, and sets the
/// coarseness of the whole thing — the grid spacing follows from it.
pub fn color_halftone(pixmap: &mut Pixmap, max_radius: f32, angles: ScreenAngles) {
    let max_radius = max_radius.max(1.0);
    if pixmap.is_empty() {
        return;
    }
    let job = crate::cancel::current();
    if crate::cancel::cancelled(job.as_ref()) {
        return;
    }
    let width = pixmap.width() as i32;
    let height = pixmap.height() as i32;

    // Spacing between dots. A dot of this radius on this grid covers rather
    // more than its own cell, so the darkest areas close up into solid ink
    // instead of stopping at a lattice of touching circles.
    let spacing = max_radius * 2.0;

    // What each dot is worth is the ink over the whole cell it stands for, not
    // the one pixel at its middle — a single pixel would let a speck of noise
    // decide the size of a dot covering a hundred of them. A box blur the
    // width of a cell is that average, already computed for every position.
    let Some(mut averaged) = pixmap.clone_cancellable() else {
        return;
    };
    crate::photorust::convolve::box_blur(&mut averaged, max_radius.round().max(1.0) as u32);

    if crate::cancel::cancelled(job.as_ref()) {
        return;
    }
    // Each screen's rotation, worked out once.
    let screens: Vec<(f32, f32)> = angles
        .iter()
        .map(|degrees| {
            let (sin, cos) = degrees.to_radians().sin_cos();
            (sin, cos)
        })
        .collect();

    let Some(source) = pixmap.clone_cancellable() else {
        return;
    };
    let blurred = &averaged;
    let original = &source;
    let stride = pixmap.stride();

    pixmap
        .as_bytes_mut()
        .par_chunks_exact_mut(stride)
        .enumerate()
        .for_each(|(row, out)| {
            let y = row as i32;
            if crate::cancel::cancelled(job.as_ref()) {
                return;
            }
            for x in 0..width {
                let done = row as u64 * width as u64 + x as u64;
                if x % 128 == 0
                    && ((done > 0
                        && (crate::cancel::checkpoint(job.as_ref(), "filter-work", done)
                            || crate::cancel::checkpoint(job.as_ref(), "halftone-row", done)))
                        || crate::cancel::cancelled(job.as_ref()))
                {
                    return;
                }
                let px = x as f32 + 0.5;
                let py = y as f32 + 0.5;
                let mut covered = [false; 4];

                for (channel, &(sin, cos)) in screens.iter().enumerate() {
                    // Into the screen's own frame, where its dots sit on a
                    // plain square lattice.
                    let u = px * cos + py * sin;
                    let v = -px * sin + py * cos;
                    let cell_u = (u / spacing).round();
                    let cell_v = (v / spacing).round();

                    // A dot can reach past its own cell, so the neighbours
                    // have to be asked too or the overlaps that make dark
                    // areas solid would be clipped away.
                    'dots: for du in -1..=1 {
                        for dv in -1..=1 {
                            let centre_u = (cell_u + du as f32) * spacing;
                            let centre_v = (cell_v + dv as f32) * spacing;
                            // Back out of the screen's frame to find which
                            // part of the picture this dot stands for.
                            let cx = centre_u * cos - centre_v * sin;
                            let cy = centre_u * sin + centre_v * cos;

                            let ink = ink_at(blurred, cx, cy, channel, width, height);
                            if ink <= 0.0 {
                                continue;
                            }
                            // Area proportional to the ink, so that half the
                            // ink covers half the paper. Radius is therefore
                            // the square root of it.
                            let radius = spacing * (ink / std::f32::consts::PI).sqrt();
                            let dx = px - cx;
                            let dy = py - cy;
                            if dx * dx + dy * dy <= radius * radius {
                                covered[channel] = true;
                                break 'dots;
                            }
                        }
                    }
                }

                // Ink on paper: each of the three colours takes its own
                // channel out of the white, and black takes all of it.
                let black = if covered[3] { 0.0 } else { 1.0 };
                let value = |c: bool| if c { 0.0 } else { 255.0 * black };
                let i = x as usize * 4;
                out[i] = value(covered[0]) as u8;
                out[i + 1] = value(covered[1]) as u8;
                out[i + 2] = value(covered[2]) as u8;
                // Whatever was see-through stays see-through: a screen is
                // printed on the picture, not on the space around it.
                out[i + 3] = original.get(x, y).a;
            }
        });
}

/// How much of one ink an area wants, from 0 to 1.
///
/// A plain separation — no press profile, no colour management — since what
/// matters here is the pattern of dots. The one judgement in it is how much
/// black to use: the naive answer, black wherever all three colours are
/// wanted, lays down so much of it that a dark area closes up into a solid
/// sheet and the screen disappears. A press does not do that either. This
/// uses a **skeleton black**, squared so that it stays out of the midtones
/// and only comes up in the deepest shadows, leaving the colour to the other
/// three plates where the picture still has some.
pub(crate) fn ink_at(src: &Pixmap, x: f32, y: f32, channel: usize, width: i32, height: i32) -> f32 {
    let px = src.get(
        (x as i32).clamp(0, width - 1),
        (y as i32).clamp(0, height - 1),
    );
    let cyan = 1.0 - px.r as f32 / 255.0;
    let magenta = 1.0 - px.g as f32 / 255.0;
    let yellow = 1.0 - px.b as f32 / 255.0;

    let common = cyan.min(magenta).min(yellow);
    let black = common * common;
    match channel {
        0 => cyan - black,
        1 => magenta - black,
        2 => yellow - black,
        _ => black,
    }
    .clamp(0.0, 1.0)
}
