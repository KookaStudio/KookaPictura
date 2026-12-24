use super::*;
pub(crate) fn build_median(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Median {
            radius: ctx.u32v("radius"),
        }
    })
}

pub(crate) fn build_despeckle(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Despeckle
    })
}

pub(crate) fn build_reduce_noise(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        let composite = ChannelDetail {
            strength: ctx.f("strength"),
            preserve_details: ctx.f("preserve_details"),
        };
        let detail = |strength, details| ChannelDetail {
            strength: ctx.f(strength),
            preserve_details: ctx.f(details),
        };
        Filter::ReduceNoise(ReduceNoiseParams {
            reduce_color_noise: ctx.f("reduce_color_noise"),
            sharpen_details: ctx.f("sharpen_details"),
            remove_jpeg_artifacts: ctx.flag("remove_jpeg_artifacts"),
            channels: if ctx.flag("advanced") {
                [
                    detail("red_strength", "red_preserve_details"),
                    detail("green_strength", "green_preserve_details"),
                    detail("blue_strength", "blue_preserve_details"),
                ]
            } else {
                [composite; 3]
            },
        })
    })
}

pub(crate) fn build_sharpen(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Sharpen
    })
}

pub(crate) fn build_sharpen_more(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::SharpenMore
    })
}

pub(crate) fn build_sharpen_edges(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::SharpenEdges
    })
}

pub(crate) fn build_unsharp_mask(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::UnsharpMask {
            amount: ctx.f("amount"),
            radius: ctx.f("radius"),
            threshold: ctx.u8v("threshold"),
        }
    })
}

pub(crate) fn build_add_noise(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::AddNoise {
            amount: ctx.f("amount"),
            distribution: pick(
                &NOISE_DISTRIBUTIONS,
                ctx,
                "distribution",
                ctx.d("distribution").round().max(0.0) as usize,
            ),
            monochromatic: ctx.flag("monochromatic"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_mosaic(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Mosaic {
            cell_size: ctx.u32v("cell_size"),
        }
    })
}

pub(crate) fn build_crystallize(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Crystallize {
            cell_size: ctx.u32v("cell_size"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_facet(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Facet
    })
}

pub(crate) fn build_fragment(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Fragment
    })
}

pub(crate) fn build_mezzotint(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Mezzotint {
            kind: pick(
                &MEZZOTINT_TYPES,
                ctx,
                "type",
                ctx.d("type").round().max(0.0) as usize,
            ),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_pointillize(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Pointillize {
            cell_size: ctx.u32v("cell_size"),
            background: ctx.rgb("background"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_color_halftone(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::ColorHalftone {
            max_radius: ctx.u32v("max_radius"),
            angles: [
                ctx.f("screen_angle_1"),
                ctx.f("screen_angle_2"),
                ctx.f("screen_angle_3"),
                ctx.f("screen_angle_4"),
            ],
        }
    })
}

pub(crate) fn build_clouds(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Clouds {
            color_a: ctx.rgb("color_a"),
            color_b: ctx.rgb("color_b"),
            starker: ctx.flag("starker"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_difference_clouds(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::DifferenceClouds {
            color_a: ctx.rgb("color_a"),
            color_b: ctx.rgb("color_b"),
            starker: ctx.flag("starker"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_fibers(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Fibers {
            variance: ctx.f("variance"),
            strength: ctx.f("strength"),
            color_a: ctx.rgb("color_a"),
            color_b: ctx.rgb("color_b"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_lens_flare(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::LensFlare {
            brightness: ctx.f("brightness"),
            center: ctx.point("flare_center"),
            lens: pick(
                &LENS_TYPES,
                ctx,
                "lens_type",
                ctx.d("lens_type").round().max(0.0) as usize,
            ),
        }
    })
}

pub(crate) fn build_picture_frame(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::PictureFrame {
            options: FrameOptions {
                frame: ctx.u32v("frame") + 1,
                vine: ctx.rgb("vines"),
                margin: ctx.u32v("margin"),
                size: ctx.u32v("size"),
                arrangement: ctx.u32v("arrangement"),
                flower: ctx.u32v("flower"),
                flower_colour: ctx.rgb("flower_color"),
                flower_size: ctx.u32v("flower_size"),
                leaf: ctx.u32v("leaf"),
                leaf_colour: ctx.rgb("leaf_color"),
                leaf_size: ctx.u32v("leaf_size"),
                lines: ctx.u32v("number_of_lines"),
                thickness: ctx.u32v("thickness"),
                angle: ctx.u32v("angle"),
                fade: ctx.u32v("fade"),
                invert: ctx.flag("invert"),
            },
        }
    })
}

pub(crate) fn build_lighting_effects(ctx: &BuildCtx) -> Option<Filter> {
    Some(Filter::Lighting {
        lighting: lighting(ctx)?,
    })
}

pub(crate) fn build_dust_and_scratches(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::DustAndScratches {
            radius: ctx.u32v("radius"),
            threshold: ctx.u32v("threshold"),
        }
    })
}

pub(crate) fn build_smart_sharpen(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::SmartSharpen {
            amount: ctx.f("amount"),
            radius: ctx.f("radius"),
            reduce_noise: ctx.f("reduce_noise"),
            remove: pick(
                &SHARPEN_REMOVES,
                ctx,
                "remove",
                ctx.d("remove").round().max(0.0) as usize,
            ),
            angle: ctx.f("angle"),
            more_accurate: ctx.flag("more_accurate"),
            shadow: tonal_fade(ctx, "shadow_amount", "shadow_width", "shadow_radius"),
            highlight: tonal_fade(
                ctx,
                "highlight_amount",
                "highlight_width",
                "highlight_radius",
            ),
        }
    })
}
