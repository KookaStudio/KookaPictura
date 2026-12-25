use super::*;
pub(crate) fn build_liquify(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Liquify {
            mesh: ctx.resources.liquify_mesh(ctx.u32v("mesh_id"))?,
        }
    })
}

pub(crate) fn build_vanishing_point(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::VanishingPoint {
            edit: ctx.resources.vanishing_point(ctx.u32v("edit_id"))?,
        }
    })
}

pub(crate) fn build_adaptive_wide_angle(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        for slot in [
            "correction",
            "scale",
            "crop_factor",
            "offset_x",
            "offset_y",
            "distortion_a",
            "distortion_b",
            "distortion_c",
            "distortion_d",
            "distortion_e",
            "distortion_f",
        ] {
            let value = ctx.f(slot);
            let range = ctx.spec.range_for_key(slot)?;
            if !value.is_finite() || !range.contains(&value) {
                return None;
            }
        }
        let crop = ctx.f("crop_factor");
        let (low, high) = focal_range(crop);
        let focal = ctx.f("focal_length");
        if !focal.is_finite() {
            return None;
        }
        Filter::AdaptiveWideAngle {
            params: AwaParams {
                correction: awa_correction(ctx.f("correction")),
                scale: ctx.f("scale") / 100.0,
                focal_length: focal.clamp(low, high),
                crop_factor: crop,
                offset: [ctx.f("offset_x"), ctx.f("offset_y")],
                constraints: ctx.resources.awa_constraints(ctx.u32v("constraints_id"))?,
                distortion: if ctx.f("correction").round() as i64 == 3 {
                    [
                        ctx.f("distortion_a"),
                        ctx.f("distortion_b"),
                        ctx.f("distortion_c"),
                        ctx.f("distortion_d"),
                        ctx.f("distortion_e"),
                        ctx.f("distortion_f"),
                    ]
                } else {
                    [0.0; 6]
                },
            },
        }
    })
}

pub(crate) fn build_lens_correction(ctx: &BuildCtx) -> Option<Filter> {
    ctx.arity()?;
    let slots = if ctx.params.is_empty() {
        ctx.defaults
    } else {
        ctx.params
    };
    Some(Filter::LensCorrection {
        params: LensCorrectionParams::from_slots(slots)?,
    })
}

pub(crate) fn build_colored_pencil(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        let canonical = ctx.spec.slots();
        let rgb = ctx.params.len() == canonical + 3;
        if !ctx.params.is_empty() && ctx.params.len() != canonical && !rgb {
            return None;
        }
        let background = ctx.params.get(ctx.spec.slots()..).unwrap_or_default();
        if rgb
            && background
                .iter()
                .any(|v| !v.is_finite() || !(0.0..=255.0).contains(v))
        {
            return None;
        }
        Filter::ColoredPencil {
            pencil_width: ctx.u8v("pencil_width"),
            stroke_pressure: ctx.u8v("stroke_pressure"),
            paper_brightness: ctx.u8v("paper_brightness"),

            background: if rgb {
                std::array::from_fn(|i| background[i].round() as u8)
            } else {
                [255, 255, 255]
            },
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_cutout(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Cutout {
            levels: ctx.u8v("levels"),
            edge_simplicity: ctx.u8v("edge_simplicity"),
            edge_fidelity: ctx.u8v("edge_fidelity"),
        }
    })
}

pub(crate) fn build_dry_brush(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::DryBrush {
            brush_size: ctx.u8v("brush_size"),
            brush_detail: ctx.u8v("brush_detail"),
            texture: ctx.u8v("texture"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_film_grain(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::FilmGrain {
            grain: ctx.u8v("grain"),
            highlight_area: ctx.u8v("highlight_area"),
            intensity: ctx.u8v("intensity"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_fresco(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Fresco {
            brush_size: ctx.u8v("brush_size"),
            brush_detail: ctx.u8v("brush_detail"),
            texture: ctx.u8v("texture"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_neon_glow(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::NeonGlow {
            glow_size: ctx.i32v("glow_size"),
            glow_brightness: ctx.u8v("glow_brightness"),
            glow_color: ctx.rgb("glow_color"),
        }
    })
}

pub(crate) fn build_paint_daubs(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::PaintDaubs {
            brush_size: ctx.u8v("brush_size"),
            sharpness: ctx.u8v("sharpness"),
            brush_type: pick(
                &BRUSH_TYPES,
                ctx,
                "brush_type",
                ctx.d("brush_type").round().max(0.0) as usize,
            ),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_palette_knife(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::PaletteKnife {
            stroke_size: ctx.u8v("stroke_size"),
            stroke_detail: ctx.u8v("stroke_detail"),
            softness: ctx.u8v("softness"),
        }
    })
}

pub(crate) fn build_plastic_wrap(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::PlasticWrap {
            highlight_strength: ctx.u8v("highlight_strength"),
            detail: ctx.u8v("detail"),
            smoothness: ctx.u8v("smoothness"),
        }
    })
}

pub(crate) fn build_poster_edges(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::PosterEdges {
            edge_thickness: ctx.u8v("edge_thickness"),
            edge_intensity: ctx.u8v("edge_intensity"),
            posterization: ctx.u8v("posterization"),
        }
    })
}

pub(crate) fn build_rough_pastels(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::RoughPastels {
            stroke_length: ctx.u8v("stroke_length"),
            stroke_detail: ctx.u8v("stroke_detail"),
            texture: TextureOptions {
                relief: ctx.u8v("relief"),
                ..texture(ctx)
            },
            seed: 1,
        }
    })
}

pub(crate) fn build_smudge_stick(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::SmudgeStick {
            stroke_length: ctx.u8v("stroke_length"),
            highlight_area: ctx.u8v("highlight_area"),
            intensity: ctx.u8v("intensity"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_sponge(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Sponge {
            brush_size: ctx.u8v("brush_size"),
            definition: ctx.u8v("definition"),
            smoothness: ctx.u8v("smoothness"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_underpainting(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Underpainting {
            brush_size: ctx.u8v("brush_size"),
            texture_coverage: ctx.u8v("texture_coverage"),
            texture: TextureOptions {
                light_direction: ctx.u8v("light_direction"),
                ..texture(ctx)
            },
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_watercolor(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Watercolor {
            brush_detail: ctx.u8v("brush_detail"),
            shadow_intensity: ctx.u8v("shadow_intensity"),
            texture: ctx.u8v("texture"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_oil_paint(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::OilPaint {
            stylization: ctx.f("stylization"),
            cleanliness: ctx.f("cleanliness"),
            scale: ctx.f("scale"),
            bristle_detail: ctx.f("bristle_detail"),
            angular_direction: ctx.f("lighting_angle"),
            shine: ctx.f("shine"),
        }
    })
}
