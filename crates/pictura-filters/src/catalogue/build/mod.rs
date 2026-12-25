//! Slot-to-filter builders. Each catalogue row points at the builder for its
//! kind; the shared helpers here decode scalar slots and nested records.

pub(crate) use crate::catalogue::{BuildCtx, LIGHTING_LIGHT_SLOTS, LIGHTING_RIG_SLOTS};
pub(crate) use crate::filter::Filter;
pub(crate) use crate::{
    AwaCorrection, AwaParams, ChannelDetail, FrameOptions, LensCorrectionParams, Light, Lighting,
    ReduceNoiseParams, ShearFill, TextureOptions, TextureSurface, TonalFade, MAX_LIGHTS,
    SHEAR_MAX_POINTS,
};
pub(crate) use choices::*;
pub(crate) use pictura_core::shape::CUSTOM_SHAPE_NAMES;

pub(crate) mod blur;
mod choices;
pub(crate) mod digimarc;
pub(crate) mod distort;
pub(crate) mod engine_only;
pub(crate) mod gallery;
pub(crate) mod paint;
pub(crate) mod render;
pub(crate) mod stylize;
pub(crate) mod video;

const TEXTURE_SURFACES: [TextureSurface; 4] = [
    TextureSurface::Brick,
    TextureSurface::Burlap,
    TextureSurface::Canvas,
    TextureSurface::Sandstone,
];

pub(crate) const CROP_RANGE: (f64, f64) = (0.1, 10.0);
const EQUIVALENT_RANGE: (f64, f64) = (4.05 * 0.57, 121.41 * 0.57);

pub(crate) fn focal_range(crop: f64) -> (f64, f64) {
    let crop = crop.clamp(CROP_RANGE.0, CROP_RANGE.1);
    (EQUIVALENT_RANGE.0 / crop, EQUIVALENT_RANGE.1 / crop)
}

/// The correction a slot value names; 3 is Auto, a Perspective lens with the
/// profile's distortion.
pub(crate) fn awa_correction(value: f64) -> AwaCorrection {
    match value.round() as i64 {
        1 | 3 => AwaCorrection::Perspective,
        2 => AwaCorrection::FullSpherical,
        _ => AwaCorrection::Fisheye,
    }
}

pub(crate) fn pick<T: Copy>(all: &[T], ctx: &BuildCtx, i: &str, d: usize) -> T {
    ctx.pick(all, i, d)
}

pub(crate) fn texture(ctx: &BuildCtx) -> TextureOptions {
    TextureOptions {
        surface: ctx.pick(
            &TEXTURE_SURFACES,
            "texture",
            ctx.d("texture").round().max(0.0) as usize,
        ),
        scaling: ctx.u8v("scaling"),
        relief: ctx.u8v("relief"),
        light_direction: ctx.u8v("light_direction"),
        invert: ctx.flag("invert"),
    }
}

pub(crate) fn tonal_fade(ctx: &BuildCtx, amount: &str, width: &str, radius: &str) -> TonalFade {
    TonalFade {
        amount: ctx.u8v(amount),
        width: ctx.u8v(width),
        radius: ctx.u32v(radius),
    }
}

pub(crate) fn lighting(ctx: &BuildCtx) -> Option<Lighting> {
    let params = ctx.params;
    if params.is_empty() {
        return Some(Lighting::default());
    }
    let light_slots = params.len().checked_sub(LIGHTING_RIG_SLOTS)?;
    let count = light_slots / LIGHTING_LIGHT_SLOTS;
    if count == 0 || count > MAX_LIGHTS || light_slots % LIGHTING_LIGHT_SLOTS != 0 {
        return None;
    }
    let light = |index: usize| {
        let value = |key: &str| {
            ctx.spec
                .value(&params[index * LIGHTING_LIGHT_SLOTS..], key)
                .expect("validated light")
        };
        let component = |key: &str, i: usize| {
            params[index * LIGHTING_LIGHT_SLOTS + ctx.spec.span(key).unwrap().start + i]
        };
        Light {
            kind: *LIGHT_TYPES
                .get(value("light_type").round().max(0.0) as usize)
                .unwrap_or(&LIGHT_TYPES[ctx.d("light_type") as usize]),
            on: value("visible") >= 0.5,
            color: std::array::from_fn(|i| component("color", i).clamp(0.0, 255.0).round() as u8),
            intensity: value("intensity") as f32,
            hotspot: value("hotspot") as f32,
            center: (
                value("light_center") as f32,
                component("light_center", 1) as f32,
            ),
            angle: value("angle") as f32,
            size: value("size") as f32,
            width: value("width") as f32,
            elevation: value("elevation") as f32,
        }
    };
    Some(Lighting {
        colorize: ctx.rgb("colorize"),
        exposure: ctx.f("exposure") as f32,
        gloss: ctx.f("gloss") as f32,
        metallic: ctx.f("metallic") as f32,
        ambience: ctx.f("ambience") as f32,
        texture: ctx.pick(
            &TEXTURE_CHANNELS,
            "texture",
            ctx.d("texture").round().max(0.0) as usize,
        ),
        height: ctx.f("height") as f32,
        lights: (0..count).map(light).collect(),
    })
}
