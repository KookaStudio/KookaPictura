use super::*;

/// How long a smudge is, in pixels: a floor and a step of Stroke Length.
pub(crate) const SMUDGE_STROKE: f32 = 8.0;

pub(crate) const SMUDGE_STROKE_PER_STEP: f32 = 2.0;

/// How big a smudged patch is, in pixels either side: a floor and a step of
/// Stroke Length. CS6's smudging is soft paint with crisp edges between
/// patches, not a streak — a long streak reads as motion blur.
pub(crate) const SMUDGE_PATCH: f32 = 1.0;

pub(crate) const SMUDGE_PATCH_PER_STEP: f32 = 0.35;

/// The fine streaks: how much of the picture's own detail, dragged along the
/// stroke, goes back on, and how long the drag is as a fraction of the stroke;
/// and a light grain along the strokes in the darks, in levels. This is what
/// CS6's smudging is made of close up — dense, thin diagonal streaks over
/// crisp patches. Without them the smear reads as a blur.
pub(crate) const SMUDGE_STREAK: f32 = 0.8;

pub(crate) const SMUDGE_STREAK_LENGTH: f32 = 0.5;

pub(crate) const SMUDGE_GRAIN: f32 = 7.0;

/// Which way the smudges run, in degrees anticlockwise from the horizontal.
pub(crate) const SMUDGE_ANGLE: f32 = 45.0;

/// How much the smudge favours the darker of the picture and its streak —
/// the stick drags dark into light, not light into dark — and how far the
/// smudging is confined to the dark: a power on darkness, so the lights are
/// barely touched.
pub(crate) const SMUDGE_DARK_DRAG: f32 = 0.8;

pub(crate) const SMUDGE_DARK_ONLY: f32 = 0.4;

/// How much of the smear goes over the patches at most. Short of all of it,
/// so a bridle or an eye still reads through the strokes.
pub(crate) const SMUDGE_MIX: f32 = 0.5;

/// How much the tones below the highlights are deepened, most in the
/// midtones and fading to nothing at black and at the highlights. The stick lays dark as well as
/// lifting light: CS6's shadows and midtones come back heavier than the
/// photograph's at any Intensity.
pub(crate) const SMUDGE_DEEPEN: f32 = 0.4;

/// Where the highlights start, as a fraction of white: at Highlight Area 0,
/// and how far down each step takes it. And how soft the start is.
pub(crate) const SMUDGE_HIGHLIGHT_FROM: f32 = 0.9;

pub(crate) const SMUDGE_HIGHLIGHT_PER_STEP: f32 = 0.02;

pub(crate) const SMUDGE_HIGHLIGHT_SOFT: f32 = 0.15;

/// At Intensity 10: how far the highlights are carried towards white, and how
/// much the contrast is raised.
pub(crate) const SMUDGE_LIFT: f32 = 0.9;

pub(crate) const SMUDGE_CONTRAST: f32 = 0.2;

/// Filter ▸ Artistic ▸ Smudge Stick: the picture's darks smeared along short
/// diagonal strokes, and its lights brightened towards white.
///
/// **Stroke Length** is how long the smudges are. **Highlight Area** is how
/// far down the tones the brightening reaches — at 20 most of a sunlit
/// picture burns out. **Intensity** is how hard the lights are brightened and
/// the contrast raised.
///
/// Alpha is left alone.
///
/// The streaks are mostly the picture's own detail, dragged; the grain along
/// them is kept light, because a heavy one reads as pencil hatching, which is
/// Rough Pastels' look, not this one.
///
/// No GPU path. The smudge is a streak along a line and the rest one pass per
/// pixel, and each would upload its input and read it straight back.
pub fn smudge_stick(pixmap: &mut Pixmap, length: u32, highlight: u32, intensity: u32) {
    if pixmap.is_empty() {
        return;
    }
    let length = length.clamp(*SMUDGE_LENGTH.start(), *SMUDGE_LENGTH.end()) as f32;
    let highlight = highlight.clamp(*SMUDGE_HIGHLIGHT.start(), *SMUDGE_HIGHLIGHT.end()) as f32;
    let intensity = intensity.clamp(*SMUDGE_INTENSITY.start(), *SMUDGE_INTENSITY.end()) as f32
        / *SMUDGE_INTENSITY.end() as f32;
    let job = crate::cancel::current();
    let width = pixmap.width() as usize;
    let stroke = SMUDGE_STROKE + length * SMUDGE_STROKE_PER_STEP;

    // Patches first — a median keeps their edges and loses the fine detail
    // inside them — then a short drag along the stroke.
    let patch = (SMUDGE_PATCH + length * SMUDGE_PATCH_PER_STEP).round() as u32;
    let Some(patches) = crate::photorust::convolve::median_of(pixmap, patch, patch) else {
        return;
    };
    let Some(mut streak) = patches.clone_cancellable() else {
        return;
    };
    crate::photorust::convolve::motion_blur(&mut streak, SMUDGE_ANGLE, stroke);
    // The picture's detail — what the patches lost — dragged along the
    // stroke, held about mid-grey so it survives in bytes.
    let Some(mut detail) = pixmap.clone_cancellable() else {
        return;
    };
    for (i, (d, p)) in detail
        .as_bytes_mut()
        .chunks_exact_mut(4)
        .zip(patches.as_bytes().chunks_exact(4))
        .enumerate()
    {
        if i.is_multiple_of(1024)
            && (crate::cancel::cancelled(job.as_ref())
                || (i > 0 && crate::cancel::checkpoint(job.as_ref(), "smudge-detail", i as u64)))
        {
            return;
        }
        for c in 0..3 {
            d[c] = (128 + (d[c] as i32 - p[c] as i32) / 2).clamp(0, 255) as u8;
        }
    }
    crate::photorust::convolve::motion_blur(
        &mut detail,
        SMUDGE_ANGLE,
        stroke * SMUDGE_STREAK_LENGTH,
    );
    if crate::cancel::cancelled(job.as_ref()) {
        return;
    }
    let along = {
        let radians = SMUDGE_ANGLE.to_radians();
        (radians.cos(), -radians.sin())
    };
    let Some(grain) = streaked_noise(
        width,
        pixmap.height() as usize,
        stroke * SMUDGE_STREAK_LENGTH + 3.0,
        13,
        along,
    ) else {
        return;
    };
    let Some(mut darkest) = darkest_along(&patches, SMUDGE_ANGLE, stroke) else {
        return;
    };
    crate::photorust::convolve::motion_blur(&mut darkest, SMUDGE_ANGLE, stroke * 0.5);

    let from = (SMUDGE_HIGHLIGHT_FROM - highlight * SMUDGE_HIGHLIGHT_PER_STEP) * 255.0;
    let soft = SMUDGE_HIGHLIGHT_SOFT * 255.0;
    let contrast = 1.0 + intensity * SMUDGE_CONTRAST;
    let lift = intensity * SMUDGE_LIFT;
    let luma = |p: [f32; 3]| pictura_color::rec601::luma_f32(p[0], p[1], p[2]);

    if crate::cancel::cancelled(job.as_ref()) {
        return;
    }
    let stride = pixmap.stride();
    let completed = std::sync::atomic::AtomicU64::new(0);
    let _ = pixmap
        .as_bytes_mut()
        .par_chunks_exact_mut(stride)
        .zip(streak.as_bytes().par_chunks_exact(stride))
        .zip(darkest.as_bytes().par_chunks_exact(stride))
        .zip(patches.as_bytes().par_chunks_exact(stride))
        .zip(detail.as_bytes().par_chunks_exact(stride))
        .enumerate()
        .try_for_each(|(y, ((((out, streak), darkest), patches), detail))| {
            if crate::cancel::row_start(job.as_ref(), &completed, "smudge-output") {
                return Err(());
            }
            for x in 0..width {
                if x.is_multiple_of(64) && crate::cancel::cancelled(job.as_ref()) {
                    return Err(());
                }
                let i = x * 4;
                let picture = [out[i] as f32, out[i + 1] as f32, out[i + 2] as f32];
                let dragged = [
                    darkest[i] as f32,
                    darkest[i + 1] as f32,
                    darkest[i + 2] as f32,
                ];
                // The darker of the pixel and the darkest along its stroke, so
                // dark dragged into a light is smudged there too — the dark
                // streaks CS6 lays through spray next to a dark leg.
                let darkness = 1.0 - luma(picture).min(luma(dragged)) / 255.0;
                let own_darkness = 1.0 - luma(picture) / 255.0;
                let smudged = darkness.powf(SMUDGE_DARK_ONLY) * SMUDGE_MIX;
                let mut paint = [0.0f32; 3];
                for c in 0..3 {
                    let s = streak[i + c] as f32;
                    // The darkest along the stroke, so dark is carried along
                    // it as a mark rather than averaged away — and taken from
                    // the patches, not the picture, whose own darks are sharp
                    // and would come back as speckle.
                    let d = darkest[i + c] as f32;
                    let smear = s + (d.min(s) - s) * SMUDGE_DARK_DRAG;
                    // Over the patches, which keep the shapes readable under
                    // the smear, and not over the picture's own grain.
                    let under = picture[c]
                        + (patches[i + c] as f32 - picture[c])
                            * own_darkness.powf(SMUDGE_DARK_ONLY);
                    let streaks = (detail[i + c] as f32 - 128.0) * 2.0 * SMUDGE_STREAK
                        + grain[y * width + x] * SMUDGE_GRAIN * own_darkness;
                    let v = under + (smear - under) * smudged + streaks;
                    paint[c] = (v - 128.0) * contrast + 128.0;
                }
                let below = (1.0 - luma(paint) / from.max(1.0)).clamp(0.0, 1.0);
                // Heaviest in the midtones: the blacks are black already, and
                // taking them further only loses what is in them.
                let deepen = 1.0 - SMUDGE_DEEPEN * 4.0 * below * (1.0 - below);
                for v in paint.iter_mut() {
                    *v *= deepen;
                }
                let over = ((luma(paint) - from) / soft).clamp(0.0, 1.0);
                let lit = over * over * (3.0 - 2.0 * over) * lift;
                for c in 0..3 {
                    let v = paint[c] + (255.0 - paint[c]) * lit;
                    out[i + c] = v.clamp(0.0, 255.0).round() as u8;
                }
                // Alpha stands: smudging the picture does not change the
                // layer's shape.
            }
            if job.is_some() {
                completed.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
            }
            Ok(())
        });
}
