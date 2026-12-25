use super::*;
pub(crate) fn build_twirl(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Twirl {
            angle: ctx.f("angle"),
        }
    })
}

pub(crate) fn build_pinch(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Pinch {
            amount: ctx.f("amount"),
        }
    })
}

pub(crate) fn build_spherize(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Spherize {
            amount: ctx.f("amount"),
            mode: pick(
                &SPHERIZE_MODES,
                ctx,
                "mode",
                ctx.d("mode").round().max(0.0) as usize,
            ),
        }
    })
}

pub(crate) fn build_ripple(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Ripple {
            amount: ctx.f("amount"),
            size: pick(
                &RIPPLE_SIZES,
                ctx,
                "size",
                ctx.d("size").round().max(0.0) as usize,
            ),
        }
    })
}

pub(crate) fn build_wave(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Wave {
            generators: ctx.u32v("number_of_generators"),
            wavelength: (ctx.f("wavelength_min"), ctx.f("wavelength_max")),
            amplitude: (ctx.f("amplitude_min"), ctx.f("amplitude_max")),
            kind: pick(
                &WAVE_TYPES,
                ctx,
                "type",
                ctx.d("type").round().max(0.0) as usize,
            ),
            scale: (ctx.f("scale_x"), ctx.f("scale_y")),
            seed: ctx.u64v("seed"),
            repeat_edge: true,
        }
    })
}

pub(crate) fn build_polar_coordinates(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::PolarCoordinates {
            kind: pick(
                &POLAR_KINDS,
                ctx,
                "type",
                ctx.d("type").round().max(0.0) as usize,
            ),
        }
    })
}

pub(crate) fn build_shear(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;

        let count = ctx.i32v("curve");
        let curve = if count == 0 {
            vec![(-1.0, 0.0), (1.0, 0.0)]
        } else if (2..=SHEAR_MAX_POINTS as i32).contains(&count) {
            ctx.components("curve")
                .split_first()?
                .1
                .as_chunks::<2>()
                .0
                .iter()
                .take(count as usize)
                .map(|&[x, y]| (x, y))
                .collect()
        } else {
            return None;
        };
        Filter::Shear {
            curve,
            fill: pick(
                &SHEAR_FILLS,
                ctx,
                "undefined_areas",
                ctx.d("undefined_areas").round().max(0.0) as usize,
            ),
        }
    })
}

pub(crate) fn build_displace(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Displace {
            map: ctx.resources.displace_map(ctx.u32v("map_id"))?,
            horizontal_scale: ctx.f("horizontal_scale"),
            vertical_scale: ctx.f("vertical_scale"),
            fit: pick(
                &DISPLACE_FITS,
                ctx,
                "displacement_map",
                ctx.d("displacement_map").round().max(0.0) as usize,
            ),
            wrap: pick(
                &SHEAR_FILLS,
                ctx,
                "undefined_areas",
                ctx.d("undefined_areas").round().max(0.0) as usize,
            ) == ShearFill::WrapAround,
        }
    })
}

pub(crate) fn build_zigzag(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::ZigZag {
            amount: ctx.f("amount"),
            ridges: ctx.u32v("ridges"),
            style: pick(
                &ZIGZAG_STYLES,
                ctx,
                "style",
                ctx.d("style").round().max(0.0) as usize,
            ),
        }
    })
}

pub(crate) fn build_ocean_ripple(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::OceanRipple {
            size: ctx.u32v("ripple_size"),
            magnitude: ctx.u32v("ripple_magnitude"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_glass(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Glass {
            distortion: ctx.u32v("distortion"),
            smoothness: ctx.u32v("smoothness"),
            texture: pick(
                &GLASS_TEXTURES,
                ctx,
                "texture",
                ctx.d("texture").round().max(0.0) as usize,
            ),
            scaling: ctx.u32v("scaling"),
            invert: ctx.flag("invert"),
        }
    })
}

pub(crate) fn build_diffuse_glow(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::DiffuseGlow {
            graininess: ctx.u32v("graininess"),
            glow_amount: ctx.u32v("glow_amount"),
            clear_amount: ctx.u32v("clear_amount"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_accented_edges(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::AccentedEdges {
            edge_width: ctx.u8v("edge_width"),
            edge_brightness: ctx.u8v("edge_brightness"),
            smoothness: ctx.u8v("smoothness"),
        }
    })
}

pub(crate) fn build_angled_strokes(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::AngledStrokes {
            direction_balance: ctx.u8v("direction_balance"),
            stroke_length: ctx.u8v("stroke_length"),
            sharpness: ctx.u8v("sharpness"),
        }
    })
}

pub(crate) fn build_crosshatch(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Crosshatch {
            stroke_length: ctx.u8v("stroke_length"),
            sharpness: ctx.u8v("sharpness"),
            strength: ctx.u8v("strength"),
        }
    })
}

pub(crate) fn build_dark_strokes(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::DarkStrokes {
            balance: ctx.u8v("balance"),
            black_intensity: ctx.u8v("black_intensity"),
            white_intensity: ctx.u8v("white_intensity"),
        }
    })
}

pub(crate) fn build_ink_outlines(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::InkOutlines {
            stroke_length: ctx.u8v("stroke_length"),
            dark_intensity: ctx.u8v("dark_intensity"),
            light_intensity: ctx.u8v("light_intensity"),
        }
    })
}

pub(crate) fn build_spatter(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Spatter {
            spray_radius: ctx.u8v("spray_radius"),
            smoothness: ctx.u8v("smoothness"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_sprayed_strokes(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::SprayedStrokes {
            stroke_length: ctx.u8v("stroke_length"),
            spray_radius: ctx.u8v("spray_radius"),
            direction: pick(
                &STROKE_DIRECTIONS,
                ctx,
                "direction",
                ctx.d("direction").round().max(0.0) as usize,
            ),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_sumi_e(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::SumiE {
            stroke_width: ctx.u8v("stroke_width"),
            stroke_pressure: ctx.u8v("stroke_pressure"),
            contrast: ctx.u8v("contrast"),
        }
    })
}
