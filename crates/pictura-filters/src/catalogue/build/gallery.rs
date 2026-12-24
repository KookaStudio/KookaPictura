//! The Blur Gallery kinds' variable slot lists: a pin count, a fixed-stride
//! record per pin (Path Blur's records carry their own point count, then its
//! six motion slots; Spin Blur's records are followed by its three strobe
//! slots), then the shared 13-slot effects tail (bokeh
//! enabled/light/color/range, noise
//! enabled/amount/size/roughness/color/highlights/kind/seed). The descriptor's
//! canonical list is one pin plus the tail; its all-defaults form
//! (count 0) and an empty list both mean one default pin.

use super::{BuildCtx, BLUR_NOISE_KINDS};
use crate::catalogue::GALLERY_TAIL;
use crate::filter::Filter;
use crate::{
    BlurNoise, BlurPath, BlurPin, BokehParams, IrisPin, PathMotion, SpinPin, SpinStrobe, TiltPin,
    MAX_FIELD_PINS, MAX_PATH_POINTS,
};

/// Field Blur's pin record: `(x, y, blur)`.
const FIELD_PIN_SLOTS: usize = 3;
/// Iris Blur's pin record: `(x, y, radius x, radius y, angle, squareness,
/// feather, blur)`.
const IRIS_PIN_SLOTS: usize = 8;
/// Tilt-Shift's pin record: `(x, y, angle, focus above, focus below, fade
/// above, fade below, distortion, symmetric, blur)`.
const TILT_PIN_SLOTS: usize = 10;
/// Path Blur's canonical path record: `(point count, (x, y)×2, start speed,
/// end speed)`.
const PATH_RECORD_SLOTS: usize = 1 + 2 * 2 + 2;
/// Path Blur's motion section: `(speed, taper, centered, rear sync, strobe
/// strength, strobe flashes)`.
const PATH_MOTION_SLOTS: usize = 6;
/// Spin Blur's record: `(x, y, radius x, radius y, angle, feather, blur
/// angle, pivot x, pivot y)`.
const SPIN_PIN_SLOTS: usize = 9;
/// Spin Blur's strobe section: `(strength, flashes, duration)`.
const SPIN_STROBE_SLOTS: usize = 3;

const FIELD_DEFAULT_PIN: BlurPin = BlurPin {
    x: 0.5,
    y: 0.5,
    blur: 0.0,
};

fn read_field(s: &[f64]) -> BlurPin {
    let &[x, y, blur] = s else {
        unreachable!("validated pin stride")
    };
    BlurPin { x, y, blur }
}

fn read_iris(s: &[f64]) -> IrisPin {
    let &[x, y, radius_x, radius_y, angle, squareness, feather, blur] = s else {
        unreachable!("validated pin stride")
    };
    IrisPin {
        x,
        y,
        radius_x,
        radius_y,
        angle,
        squareness,
        feather,
        blur,
    }
}

fn read_tilt(s: &[f64]) -> TiltPin {
    let &[x, y, angle, focus_above, focus_below, fade_above, fade_below, distortion, symmetric, blur] =
        s
    else {
        unreachable!("validated pin stride")
    };
    TiltPin {
        x,
        y,
        angle,
        focus_above,
        focus_below,
        fade_above,
        fade_below,
        distortion,
        symmetric: symmetric >= 0.5,
        blur,
    }
}

fn read_spin(s: &[f64]) -> SpinPin {
    let &[x, y, radius_x, radius_y, angle, feather, blur_angle, pivot_x, pivot_y] = s else {
        unreachable!("validated pin stride")
    };
    SpinPin {
        x,
        y,
        radius_x,
        radius_y,
        angle,
        feather,
        blur_angle,
        pivot_x,
        pivot_y,
    }
}

pub(super) fn field_blur(ctx: &BuildCtx) -> Option<Filter> {
    let (pins, bokeh, noise) = gallery(ctx, FIELD_PIN_SLOTS, FIELD_DEFAULT_PIN, read_field)?;
    Some(Filter::FieldBlur { pins, bokeh, noise })
}

pub(super) fn iris_blur(ctx: &BuildCtx) -> Option<Filter> {
    let (pins, bokeh, noise) = gallery(ctx, IRIS_PIN_SLOTS, IrisPin::default(), read_iris)?;
    Some(Filter::IrisBlur { pins, bokeh, noise })
}

pub(super) fn tilt_shift(ctx: &BuildCtx) -> Option<Filter> {
    let (pins, bokeh, noise) = gallery(ctx, TILT_PIN_SLOTS, TiltPin::default(), read_tilt)?;
    Some(Filter::TiltShift { pins, bokeh, noise })
}

/// The list-level default path: the workspace's opening stroke with the
/// owner's 100 % screenshot's ~33 px blur shapes. The dialog sizes its own
/// opening speeds to the document instead.
fn default_path() -> BlurPath {
    BlurPath {
        points: vec![(0.5, 0.5), (0.58, 0.5)],
        start_speed: 33.0,
        end_speed: 33.0,
    }
}

/// The `path-blur` kind. An empty list and the canonical list with count 0
/// map to one default path.
pub(super) fn path_blur(ctx: &BuildCtx) -> Option<Filter> {
    let params = ctx.params;
    if params.is_empty() {
        return Some(Filter::PathBlur {
            paths: vec![default_path()],
            motion: PathMotion::default(),
            noise: BlurNoise::default(),
        });
    }
    let canonical = params.len() == ctx.spec.slots() && ctx.f("path_count") == 0.0;
    let (paths, at) = if canonical {
        (vec![default_path()], 1 + PATH_RECORD_SLOTS)
    } else {
        let mut at = 0;
        (path_section(params, &mut at)?, at)
    };
    if params.len() != at + PATH_MOTION_SLOTS + GALLERY_TAIL {
        return None;
    }
    let (_, noise) = effects(params, at + PATH_MOTION_SLOTS);
    Some(Filter::PathBlur {
        paths,
        motion: read_motion(params, at),
        noise,
    })
}

/// A path count and its records starting at `*at`, advancing past them.
fn path_section(params: &[f64], at: &mut usize) -> Option<Vec<BlurPath>> {
    let count = whole(*params.get(*at)?, MAX_FIELD_PINS)?;
    *at += 1;
    let mut paths = Vec::with_capacity(count);
    for _ in 0..count {
        let points = whole(*params.get(*at)?, MAX_PATH_POINTS)?;
        if points < 2 {
            return None;
        }
        let record = params.get(*at + 1..*at + 1 + 2 * points + 2)?;
        let [coordinates @ .., start_speed, end_speed] = record else {
            return None;
        };
        paths.push(BlurPath {
            points: coordinates
                .as_chunks::<2>()
                .0
                .iter()
                .map(|&[x, y]| (x, y))
                .collect(),
            start_speed: *start_speed,
            end_speed: *end_speed,
        });
        *at += 1 + 2 * points + 2;
    }
    Some(paths)
}

/// A non-negative integral slot up to `max`.
fn whole(value: f64, max: usize) -> Option<usize> {
    (value >= 0.0 && value.fract() == 0.0 && value <= max as f64).then_some(value as usize)
}

fn read_motion(params: &[f64], at: usize) -> PathMotion {
    let &[speed, taper, centered, rear_sync, strobe_strength, strobe_flashes, ..] = &params[at..]
    else {
        unreachable!("validated motion record")
    };
    PathMotion {
        speed,
        taper,
        centered: centered >= 0.5,
        rear_sync: rear_sync >= 0.5,
        strobe_strength,
        strobe_flashes: strobe_flashes.max(0.0).round() as u32,
    }
}

/// The `spin-blur` kind. An empty list and the canonical list with count 0
/// map to one default spin.
pub(super) fn spin_blur(ctx: &BuildCtx) -> Option<Filter> {
    let params = ctx.params;
    if params.is_empty() {
        return Some(Filter::SpinBlur {
            spins: vec![SpinPin::default()],
            strobe: SpinStrobe::default(),
            noise: BlurNoise::default(),
        });
    }
    let canonical = params.len() == ctx.spec.slots() && ctx.f("pin_count") == 0.0;
    let (spins, at) = if canonical {
        (vec![SpinPin::default()], 1 + SPIN_PIN_SLOTS)
    } else {
        let mut at = 0;
        (section(params, &mut at, SPIN_PIN_SLOTS, read_spin)?, at)
    };
    if params.len() != at + SPIN_STROBE_SLOTS + GALLERY_TAIL {
        return None;
    }
    let &[strength, flashes, duration, ..] = &params[at..] else {
        return None;
    };
    let strobe = SpinStrobe {
        strength,
        flashes: flashes.max(0.0).round() as u32,
        duration,
    };
    let (_, noise) = effects(params, at + SPIN_STROBE_SLOTS);
    Some(Filter::SpinBlur {
        spins,
        strobe,
        noise,
    })
}

/// The combined `blur-gallery` kind: each effect's count and records in
/// turn (Field, Iris, Tilt-Shift, Path, Spin; a count of 0 turns it off),
/// the motion section, the spin flash duration, then the tail. Spins take
/// the motion section's strobe strength and flashes. An empty list and the
/// canonical all-defaults list (every count 0) map to one default Field pin.
pub(super) fn blur_gallery(ctx: &BuildCtx) -> Option<Filter> {
    let params = ctx.params;
    let total = ctx.spec.slots();
    let canonical_counts = [
        "field_count",
        "iris_count",
        "tilt_count",
        "path_count",
        "spin_count",
    ];
    let defaults = params.is_empty()
        || (params.len() == total && canonical_counts.iter().all(|&key| ctx.f(key) == 0.0));
    if defaults {
        let (bokeh, noise) = effects(params, total - GALLERY_TAIL);
        return Some(Filter::BlurGallery {
            field: vec![FIELD_DEFAULT_PIN],
            iris: Vec::new(),
            tilt: Vec::new(),
            path: Vec::new(),
            motion: PathMotion::default(),
            spin: Vec::new(),
            spin_strobe: SpinStrobe::default(),
            bokeh,
            noise,
        });
    }
    let mut at = 0;
    let field = section(params, &mut at, FIELD_PIN_SLOTS, read_field)?;
    let iris = section(params, &mut at, IRIS_PIN_SLOTS, read_iris)?;
    let tilt = section(params, &mut at, TILT_PIN_SLOTS, read_tilt)?;
    let path = path_section(params, &mut at)?;
    let spin = section(params, &mut at, SPIN_PIN_SLOTS, read_spin)?;
    if params.len() != at + PATH_MOTION_SLOTS + 1 + GALLERY_TAIL {
        return None;
    }
    let motion = read_motion(params, at);
    let spin_strobe = SpinStrobe {
        strength: motion.strobe_strength,
        flashes: motion.strobe_flashes,
        duration: *params.get(at + PATH_MOTION_SLOTS)?,
    };
    let (bokeh, noise) = effects(params, at + PATH_MOTION_SLOTS + 1);
    Some(Filter::BlurGallery {
        field,
        iris,
        tilt,
        path,
        motion,
        spin,
        spin_strobe,
        bokeh,
        noise,
    })
}

/// One effect's count and records starting at `*at`, advancing past them.
fn section<P>(
    params: &[f64],
    at: &mut usize,
    stride: usize,
    read: impl Fn(&[f64]) -> P,
) -> Option<Vec<P>> {
    let count = *params.get(*at)?;
    if count < 0.0 || count.fract() != 0.0 || count > MAX_FIELD_PINS as f64 {
        return None;
    }
    let start = *at + 1;
    let end = start + stride * count as usize;
    let records = params.get(start..end)?;
    *at = end;
    Some(records.chunks_exact(stride).map(read).collect())
}

/// Split a gallery slot list into its pins and effects; `None` for a list
/// whose length does not match its count, or more pins than the cap.
fn gallery<P>(
    ctx: &BuildCtx,
    stride: usize,
    default_pin: P,
    read: impl Fn(&[f64]) -> P,
) -> Option<(Vec<P>, BokehParams, BlurNoise)> {
    let params = ctx.params;
    if params.is_empty() {
        return Some((
            vec![default_pin],
            BokehParams::default(),
            BlurNoise::default(),
        ));
    }
    let count = ctx.u32v("pin_count") as usize;
    if count > MAX_FIELD_PINS {
        return None;
    }
    let canonical = params.len() == ctx.spec.slots() && count == 0;
    let tail = if canonical {
        1 + stride
    } else {
        1 + stride * count
    };
    if !canonical && params.len() != tail + GALLERY_TAIL {
        return None;
    }
    let pins = if canonical {
        vec![default_pin]
    } else {
        params[ctx.spec.span("pin_count")?.end..tail]
            .chunks_exact(stride)
            .map(read)
            .collect()
    };
    let (bokeh, noise) = effects(params, tail);
    Some((pins, bokeh, noise))
}

/// The shared 13-slot effects tail starting at `tail`.
fn effects(params: &[f64], tail: usize) -> (BokehParams, BlurNoise) {
    let Some(
        &[enabled, light_bokeh, bokeh_color, low, high, noise_on, amount, size, roughness, color, highlights, kind, seed],
    ) = params.get(tail..)
    else {
        return (BokehParams::default(), BlurNoise::default());
    };
    let channel = |v: f64| v.clamp(0.0, 255.0).round() as u8;
    let (low, high) = (channel(low), channel(high));
    let bokeh = BokehParams {
        enabled: enabled >= 0.5,
        light_bokeh,
        bokeh_color,
        light_range: (low.min(high), low.max(high)),
    };
    let noise = BlurNoise {
        enabled: noise_on >= 0.5,
        amount,
        size,
        roughness,
        color,
        highlights,
        kind: *BLUR_NOISE_KINDS
            .get(kind.round().max(0.0) as usize)
            .unwrap_or(&BLUR_NOISE_KINDS[0]),
        seed: seed.max(0.0).round() as u64,
    };
    (bokeh, noise)
}
