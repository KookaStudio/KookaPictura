use super::*;
pub(crate) fn build_gaussian_blur(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::GaussianBlur {
            radius: ctx.f("radius"),
        }
    })
}

pub(crate) fn build_box_blur(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::BoxBlur {
            radius: ctx.u32v("radius"),
        }
    })
}

pub(crate) fn build_shape_blur(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::ShapeBlur {
            radius: ctx.u32v("radius"),
            shape: (ctx.u32v("shape") as usize).min(CUSTOM_SHAPE_NAMES.len() - 1),
        }
    })
}

pub(crate) fn build_surface_blur(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::SurfaceBlur {
            radius: ctx.u32v("radius"),
            threshold: ctx.u8v("threshold"),
        }
    })
}

pub(crate) fn build_smart_blur(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::SmartBlur {
            radius: ctx.f("radius"),
            threshold: ctx.f("threshold"),
            quality: pick(
                &QUALITIES,
                ctx,
                "quality",
                ctx.d("quality").round().max(0.0) as usize,
            ),
            mode: pick(
                &SMART_BLUR_MODES,
                ctx,
                "mode",
                ctx.d("mode").round().max(0.0) as usize,
            ),
        }
    })
}

pub(crate) fn build_motion_blur(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::MotionBlur {
            angle: ctx.f("angle"),
            distance: ctx.u32v("distance"),
        }
    })
}

pub(crate) fn build_lens_blur(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::LensBlur {
            depth: match ctx.u32v("source") {
                0 => None,
                _ => ctx
                    .resources
                    .depth_map(ctx.u32v("depth_map_id"))
                    .map(Some)?,
            },
            focal: ctx.u8v("blur_focal_distance"),
            invert: ctx.flag("invert"),
            shape: pick(
                &IRIS_SHAPES,
                ctx,
                "shape",
                ctx.d("shape").round().max(0.0) as usize,
            ),
            radius: ctx.u32v("radius"),
            curvature: ctx.u8v("blade_curvature"),
            rotation: ctx.f("rotation"),
            specular_brightness: ctx.u8v("specular_brightness"),
            specular_threshold: ctx.u8v("specular_threshold"),
            noise_amount: ctx.u8v("noise_amount"),
            noise_distribution: pick(
                &NOISE_DISTRIBUTIONS,
                ctx,
                "distribution",
                ctx.d("distribution").round().max(0.0) as usize,
            ),
            monochromatic: ctx.flag("monochromatic"),
            faster: ctx.u32v("preview") == 0,
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_field_blur(ctx: &BuildCtx) -> Option<Filter> {
    gallery::field_blur(ctx)
}

pub(crate) fn build_iris_blur(ctx: &BuildCtx) -> Option<Filter> {
    gallery::iris_blur(ctx)
}

pub(crate) fn build_tilt_shift(ctx: &BuildCtx) -> Option<Filter> {
    gallery::tilt_shift(ctx)
}

pub(crate) fn build_path_blur(ctx: &BuildCtx) -> Option<Filter> {
    gallery::path_blur(ctx)
}

pub(crate) fn build_spin_blur(ctx: &BuildCtx) -> Option<Filter> {
    gallery::spin_blur(ctx)
}

pub(crate) fn build_blur_gallery(ctx: &BuildCtx) -> Option<Filter> {
    gallery::blur_gallery(ctx)
}

pub(crate) fn build_radial_blur(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::RadialBlur {
            method: pick(
                &RADIAL_METHODS,
                ctx,
                "blur_method",
                ctx.d("blur_method").round().max(0.0) as usize,
            ),
            amount: ctx.f("amount"),
            quality: pick(
                &QUALITIES,
                ctx,
                "quality",
                ctx.d("quality").round().max(0.0) as usize,
            ),
            center: ctx.point("blur_center"),
        }
    })
}

pub(crate) fn build_average(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Average
    })
}

pub(crate) fn build_blur(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Blur
    })
}

pub(crate) fn build_blur_more(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::BlurMore
    })
}
