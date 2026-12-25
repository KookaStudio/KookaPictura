use super::*;
pub(crate) fn build_maximum(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Maximum {
            radius: ctx.u32v("radius"),
            preserve: preserve(ctx),
        }
    })
}

pub(crate) fn build_minimum(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Minimum {
            radius: ctx.u32v("radius"),
            preserve: preserve(ctx),
        }
    })
}

fn preserve(ctx: &BuildCtx) -> crate::MorphologyPreserve {
    ctx.pick(
        &[
            crate::MorphologyPreserve::Squareness,
            crate::MorphologyPreserve::Roundness,
        ],
        "preserve",
        0,
    )
}

pub(crate) fn build_offset(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        let repeat = ctx.flag("repeat_edge_pixels");
        Filter::Offset {
            horizontal: ctx.i32v("horizontal"),
            vertical: ctx.i32v("vertical"),
            wrap: ctx.flag("wrap_around") && !repeat,
            repeat,
            background: ctx.rgb("background"),
            transparent: ctx.flag("set_to_transparent"),
        }
    })
}

pub(crate) fn build_high_pass(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::HighPass {
            radius: ctx.f("radius"),
        }
    })
}

pub(crate) fn build_custom(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        let mut kernel = [[0.0; 5]; 5];
        for (i, k) in kernel.iter_mut().flatten().enumerate() {
            *k = ctx.components("kernel")[i];
        }
        Filter::Custom {
            kernel,
            scale: ctx.f("scale"),
            offset: ctx.f("offset"),
        }
    })
}

pub(crate) fn build_emboss(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Emboss {
            angle: ctx.f("angle"),
            height: ctx.f("height"),
            amount: ctx.f("amount"),
        }
    })
}

pub(crate) fn build_find_edges(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::FindEdges
    })
}

pub(crate) fn build_solarize(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Solarize
    })
}

pub(crate) fn build_diffuse(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Diffuse {
            mode: pick(
                &DIFFUSE_MODES,
                ctx,
                "mode",
                ctx.d("mode").round().max(0.0) as usize,
            ),
        }
    })
}

pub(crate) fn build_glowing_edges(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::GlowingEdges {
            width: ctx.u32v("edge_width"),
            brightness: ctx.u32v("edge_brightness"),
            smoothness: ctx.u32v("smoothness"),
        }
    })
}

pub(crate) fn build_bas_relief(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::BasRelief {
            detail: ctx.u8v("detail"),
            smoothness: ctx.u8v("smoothness"),
            light_direction: pick(
                &LIGHT_DIRECTIONS,
                ctx,
                "light",
                ctx.d("light").round().max(0.0) as usize,
            ),
            foreground: ctx.rgb("foreground"),
            background: ctx.rgb("background"),
        }
    })
}

pub(crate) fn build_chalk_charcoal(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::ChalkCharcoal {
            charcoal_area: ctx.u8v("charcoal_area"),
            chalk_area: ctx.u8v("chalk_area"),
            stroke_pressure: ctx.u8v("stroke_pressure"),
            foreground: ctx.rgb("foreground"),
            background: ctx.rgb("background"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_charcoal(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Charcoal {
            thickness: ctx.u8v("thickness"),
            detail: ctx.u8v("detail"),
            light_dark_balance: ctx.u8v("light_dark_balance"),
            foreground: ctx.rgb("foreground"),
            background: ctx.rgb("background"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_chrome(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Chrome {
            detail: ctx.u8v("detail"),
            smoothness: ctx.u8v("smoothness"),
        }
    })
}

pub(crate) fn build_conte_crayon(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::ConteCrayon {
            foreground_level: ctx.u8v("foreground_level"),
            background_level: ctx.u8v("background_level"),
            texture: texture(ctx),
            foreground: ctx.rgb("foreground"),
            background: ctx.rgb("background"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_graphic_pen(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::GraphicPen {
            stroke_length: ctx.u8v("stroke_length"),
            light_dark_balance: ctx.u8v("light_dark_balance"),
            direction: pick(
                &STROKE_DIRECTIONS,
                ctx,
                "stroke_direction",
                ctx.d("stroke_direction").round().max(0.0) as usize,
            ),
            foreground: ctx.rgb("foreground"),
            background: ctx.rgb("background"),
        }
    })
}

pub(crate) fn build_halftone_pattern(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::HalftonePattern {
            size: ctx.u8v("size"),
            contrast: ctx.u8v("contrast"),
            pattern: pick(
                &HALFTONE_TYPES,
                ctx,
                "pattern_type",
                ctx.d("pattern_type").round().max(0.0) as usize,
            ),
        }
    })
}

pub(crate) fn build_note_paper(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::NotePaper {
            image_balance: ctx.u8v("image_balance"),
            graininess: ctx.u8v("graininess"),
            relief: ctx.u8v("relief"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_photocopy(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Photocopy {
            detail: ctx.u8v("detail"),
            darkness: ctx.u8v("darkness"),
        }
    })
}

pub(crate) fn build_plaster(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Plaster {
            image_balance: ctx.u8v("image_balance"),
            smoothness: ctx.u8v("smoothness"),
            light_direction: pick(
                &LIGHT_DIRECTIONS,
                ctx,
                "light",
                ctx.d("light").round().max(0.0) as usize,
            ),
            foreground: ctx.rgb("foreground"),
            background: ctx.rgb("background"),
        }
    })
}

pub(crate) fn build_reticulation(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Reticulation {
            density: ctx.u8v("density"),
            black_level: ctx.u8v("black_level"),
            white_level: ctx.u8v("white_level"),
            foreground: ctx.rgb("foreground"),
            background: ctx.rgb("background"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_stamp(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Stamp {
            light_dark_balance: ctx.u8v("light_dark_balance"),
            smoothness: ctx.u8v("smoothness"),
            foreground: ctx.rgb("foreground"),
            background: ctx.rgb("background"),
        }
    })
}

pub(crate) fn build_torn_edges(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::TornEdges {
            image_balance: ctx.u8v("image_balance"),
            smoothness: ctx.u8v("smoothness"),
            contrast: ctx.u8v("contrast"),
            foreground: ctx.rgb("foreground"),
            background: ctx.rgb("background"),
        }
    })
}

pub(crate) fn build_water_paper(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::WaterPaper {
            fiber_length: ctx.u8v("fiber_length"),
            brightness: ctx.u8v("brightness"),
            contrast: ctx.u8v("contrast"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_craquelure(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Craquelure {
            crack_spacing: ctx.u8v("crack_spacing"),
            crack_depth: ctx.u8v("crack_depth"),
            crack_brightness: ctx.u8v("crack_brightness"),
        }
    })
}

pub(crate) fn build_grain(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Grain {
            intensity: ctx.u8v("intensity"),
            contrast: ctx.u8v("contrast"),
            grain_type: pick(
                &GRAIN_TYPES,
                ctx,
                "grain_type",
                ctx.d("grain_type").round().max(0.0) as usize,
            ),
            background: ctx.rgb("background"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_mosaic_tiles(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::MosaicTiles {
            tile_size: ctx.u8v("tile_size"),
            grout_width: ctx.u8v("grout_width"),
            lighten_grout: ctx.u8v("lighten_grout"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_patchwork(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Patchwork {
            square_size: ctx.u8v("square_size"),
            relief: ctx.u8v("relief"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_stained_glass(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::StainedGlass {
            cell_size: ctx.u8v("cell_size"),
            border_thickness: ctx.u8v("border_thickness"),
            light_intensity: ctx.u8v("light_intensity"),
            foreground: ctx.rgb("foreground"),
            seed: ctx.u64v("seed"),
        }
    })
}

pub(crate) fn build_texturizer(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Texturizer {
            texture: texture(ctx),
        }
    })
}

pub(crate) fn build_extrude(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Extrude {
            kind: pick(
                &EXTRUDE_TYPES,
                ctx,
                "type",
                ctx.d("type").round().max(0.0) as usize,
            ),
            size: ctx.u32v("size"),
            depth: ctx.f("depth") as f32,
            level_based: ctx.flag("level_based"),
            solid_front: ctx.flag("solid_front_faces"),
            mask_incomplete: ctx.flag("mask_incomplete_blocks"),
        }
    })
}

pub(crate) fn build_tiles(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Tiles {
            count: ctx.u32v("number_of_tiles"),
            offset: ctx.u32v("maximum_offset"),
            fill: pick(
                &TILE_FILLS,
                ctx,
                "fill_empty_area_with",
                ctx.d("fill_empty_area_with").round().max(0.0) as usize,
            ),
            foreground: ctx.rgb("foreground"),
            background: ctx.rgb("background"),
        }
    })
}

pub(crate) fn build_trace_contour(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::TraceContour {
            level: ctx.u8v("level"),
            edge: pick(
                &CONTOUR_EDGES,
                ctx,
                "edge",
                ctx.d("edge").round().max(0.0) as usize,
            ),
        }
    })
}

pub(crate) fn build_wind(ctx: &BuildCtx) -> Option<Filter> {
    Some({
        ctx.arity()?;
        Filter::Wind {
            method: pick(
                &WIND_METHODS,
                ctx,
                "method",
                ctx.d("method").round().max(0.0) as usize,
            ),
            from_right: pick(
                &WIND_FROM_RIGHT,
                ctx,
                "direction",
                ctx.d("direction").round().max(0.0) as usize,
            ),
        }
    })
}
