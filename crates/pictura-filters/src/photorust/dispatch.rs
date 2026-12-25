//! Route the ported [`Filter`] variants to the photorust engine: check the
//! parameters against the ranges the filter specs fix, run the filter on an
//! interleaved copy under the variant's seed, and write the colour planes
//! back — plus the alpha plane for a moving kernel (see
//! [`Filter::moves_alpha`]) on a four-channel buffer.

mod validation;

use pictura_core::PixelBuffer;

use self::validation::{
    check_brush, check_f, check_shear_curve, check_slot, check_texture, check_wave,
};
use super::pixmap::{Pixmap, Rgba8};
use super::{
    add_noise, artistic, brush_strokes, convolve, displace, distort, pixelate, sharpen, sketch,
    stylize, texture, with_seed_cancellable,
};
use crate::{Filter, FilterError, LightDirection, NoiseDistribution, PolarKind, ShearFill};

type Run = Box<dyn FnOnce(&mut Pixmap)>;

/// Apply `filter` when it is one the photorust engine runs; `None` leaves it
/// to Kooka's own implementation.
pub(crate) fn apply(filter: &Filter, buf: &mut PixelBuffer) -> Option<Result<(), FilterError>> {
    let (seed, run) = match plan(filter)? {
        Ok(plan) => plan,
        Err(e) => return Some(Err(e)),
    };
    let job = crate::cancel::current();
    if crate::cancel::cancelled(job.as_ref()) {
        return Some(Err(FilterError::Cancelled));
    }
    let Some(mut pixmap) = Pixmap::from_planar_cancellable(buf) else {
        return Some(Err(FilterError::Cancelled));
    };
    if with_seed_cancellable(seed, job.as_ref(), || run(&mut pixmap)).is_none()
        || crate::cancel::cancelled(job.as_ref())
    {
        return Some(Err(FilterError::Cancelled));
    }
    pixmap.write_colour(buf);
    if crate::cancel::cancelled(job.as_ref()) {
        return Some(Err(FilterError::Cancelled));
    }
    if buf.channels == 4 && filter.moves_alpha() {
        pixmap.write_alpha(buf);
    }
    if crate::cancel::cancelled(job.as_ref()) {
        return Some(Err(FilterError::Cancelled));
    }
    Some(Ok(()))
}

/// The dialog's light index (Bottom, Bottom Left, … Bottom Right).
fn light(index: u8) -> LightDirection {
    use LightDirection::*;
    [
        Bottom,
        BottomLeft,
        Left,
        TopLeft,
        Top,
        TopRight,
        Right,
        BottomRight,
    ][index.min(7) as usize]
}

fn u(v: u8) -> u32 {
    u32::from(v)
}

fn rgb(c: [u8; 3]) -> Rgba8 {
    Rgba8::rgb(c)
}

/// The seed and the run for a ported variant; `None` for a variant the native
/// engine owns, `Some(Err)` for parameters out of range.
#[allow(clippy::too_many_lines)]
fn plan(filter: &Filter) -> Option<Result<(u64, Run), FilterError>> {
    // Each arm validates, then boxes the photorust call with its arguments
    // converted to photorust's types.
    let plan: Result<(u64, Run), FilterError> = match *filter {
        // --- Noise / Other ------------------------------------------------
        Filter::AddNoise {
            amount,
            distribution,
            monochromatic,
            seed,
        } => check_slot(filter, "amount", amount).map(|()| {
            let gaussian = distribution == NoiseDistribution::Gaussian;
            let run: Run = Box::new(move |p| add_noise(p, amount as f32, monochromatic, gaussian));
            (seed, run)
        }),
        Filter::DustAndScratches { radius, threshold } => {
            check_slot(filter, "radius", f64::from(radius))
                .and(check_slot(filter, "threshold", f64::from(threshold)))
                .map(|()| unseeded(move |p| convolve::dust_and_scratches(p, radius, threshold)))
        }
        Filter::Average => Ok(unseeded(convolve::average)),
        // --- Render -------------------------------------------------------
        Filter::PictureFrame { options } => options
            .validate()
            .map(|()| unseeded(move |p| crate::render::picture_frame(p, &options))),
        // --- Blur / Sharpen -----------------------------------------------
        Filter::SurfaceBlur { radius, threshold } => {
            check_slot(filter, "radius", f64::from(radius))
                .and(check_slot(filter, "threshold", f64::from(threshold)))
                .map(|()| {
                    unseeded(move |p| convolve::surface_blur(p, radius, u32::from(threshold)))
                })
        }
        Filter::SharpenEdges => Ok(unseeded(sharpen::sharpen_edges)),
        // --- Stylize ------------------------------------------------------
        Filter::Emboss {
            angle,
            height,
            amount,
        } => check_slot(filter, "angle", angle)
            .and(check_slot(filter, "height", height))
            .and(check_slot(filter, "amount", amount))
            .map(|()| {
                unseeded(move |p| stylize::emboss(p, angle as f32, height as f32, amount as f32))
            }),
        Filter::FindEdges => Ok(unseeded(stylize::find_edges)),
        Filter::Diffuse { mode } => Ok(unseeded(move |p| stylize::diffuse(p, mode))),
        Filter::GlowingEdges {
            width,
            brightness,
            smoothness,
        } => check_slot(filter, "edge_width", f64::from(width))
            .and(check_slot(filter, "edge_brightness", f64::from(brightness)))
            .and(check_slot(filter, "smoothness", f64::from(smoothness)))
            .map(|()| unseeded(move |p| stylize::glowing_edges(p, width, brightness, smoothness))),
        Filter::Extrude {
            kind,
            size,
            depth,
            level_based,
            solid_front,
            mask_incomplete,
        } => check_slot(filter, "size", f64::from(size))
            .and(check_slot(filter, "depth", f64::from(depth)))
            .map(|()| {
                let opt = stylize::ExtrudeOptions {
                    kind,
                    size,
                    depth,
                    level_based,
                    solid_front,
                    mask_incomplete,
                };
                unseeded(move |p| stylize::extrude(p, opt))
            }),
        Filter::Tiles {
            count,
            offset,
            fill,
            foreground,
            background,
        } => check_slot(filter, "number_of_tiles", f64::from(count))
            .and(check_slot(filter, "maximum_offset", f64::from(offset)))
            .map(|()| {
                let opt = stylize::TileOptions {
                    count,
                    offset,
                    fill,
                    foreground: rgb(foreground),
                    background: rgb(background),
                };
                unseeded(move |p| stylize::tiles(p, opt))
            }),
        Filter::TraceContour { level, edge } => {
            Ok(unseeded(move |p| stylize::trace_contour(p, level, edge)))
        }
        Filter::Wind { method, from_right } => {
            Ok(unseeded(move |p| stylize::wind(p, method, from_right)))
        }
        // --- Pixelate -----------------------------------------------------
        Filter::Mosaic { cell_size } => check_slot(filter, "cell_size", f64::from(cell_size))
            .map(|()| unseeded(move |p| pixelate::mosaic(p, cell_size))),
        Filter::Crystallize { cell_size, seed } => {
            check_slot(filter, "cell_size", f64::from(cell_size))
                .map(|()| seeded(seed, move |p| pixelate::crystallize(p, cell_size)))
        }
        Filter::Pointillize {
            cell_size,
            background,
            seed,
        } => check_slot(filter, "cell_size", f64::from(cell_size)).map(|()| {
            seeded(seed, move |p| {
                pixelate::pointillize(p, cell_size, rgb(background))
            })
        }),
        Filter::Facet => Ok(unseeded(pixelate::facet)),
        Filter::Fragment => Ok(unseeded(pixelate::fragment)),
        Filter::Mezzotint { kind, seed } => Ok(seeded(seed, move |p| pixelate::mezzotint(p, kind))),
        Filter::ColorHalftone { max_radius, angles } => {
            check_slot(filter, "max_radius", f64::from(max_radius))
                .and(
                    angles
                        .iter()
                        .try_for_each(|a| check_f("color halftone angle", *a, -360.0..=360.0)),
                )
                .map(|()| {
                    let angles = angles.map(|a| a as f32);
                    unseeded(move |p| pixelate::color_halftone(p, max_radius as f32, angles))
                })
        }
        // --- Distort ------------------------------------------------------
        Filter::Twirl { angle } => check_slot(filter, "angle", angle)
            .map(|()| unseeded(move |p| distort::twirl(p, angle as f32))),
        Filter::Pinch { amount } => check_slot(filter, "amount", amount)
            .map(|()| unseeded(move |p| distort::pinch(p, amount as f32))),
        Filter::Spherize { amount, mode } => check_slot(filter, "amount", amount)
            .map(|()| unseeded(move |p| distort::spherize(p, amount as f32, mode))),
        Filter::Ripple { amount, size } => check_slot(filter, "amount", amount)
            .map(|()| unseeded(move |p| distort::ripple(p, amount as f32, size))),
        Filter::PolarCoordinates { kind } => {
            let to_polar = kind == PolarKind::RectangularToPolar;
            Ok(unseeded(move |p| distort::polar_coordinates(p, to_polar)))
        }
        Filter::Shear { ref curve, fill } => check_shear_curve(curve).map(|()| {
            let curve = curve.clone();
            unseeded(move |p| distort::shear(p, &curve, fill == ShearFill::WrapAround))
        }),
        Filter::Displace {
            ref map,
            horizontal_scale,
            vertical_scale,
            fit,
            wrap,
        } => check_f(
            "displace horizontal scale",
            horizontal_scale,
            -999.0..=999.0,
        )
        .and(check_f(
            "displace vertical scale",
            vertical_scale,
            -999.0..=999.0,
        ))
        .map(|()| {
            let map = map.clone();
            unseeded(move |p| {
                displace::displace(
                    p,
                    &map,
                    horizontal_scale as f32,
                    vertical_scale as f32,
                    fit,
                    wrap,
                )
            })
        }),
        Filter::ZigZag {
            amount,
            ridges,
            style,
        } => check_slot(filter, "amount", amount)
            .and(check_slot(filter, "ridges", f64::from(ridges)))
            .map(|()| unseeded(move |p| distort::zigzag(p, amount as f32, ridges, style))),
        Filter::Wave {
            generators,
            wavelength,
            amplitude,
            kind,
            scale,
            seed,
            repeat_edge,
        } => check_wave(generators, wavelength, amplitude, scale).map(|()| {
            let pair = |(a, b): (f64, f64)| (a as f32, b as f32);
            let (wl, amp, sc) = (pair(wavelength), pair(amplitude), pair(scale));
            // Wave rolls its own generators from an explicit seed.
            let wave_seed = (seed ^ (seed >> 32)) as u32;
            unseeded(move |p| {
                distort::wave(p, generators, wl, amp, sc, kind, !repeat_edge, wave_seed)
            })
        }),

        Filter::ColoredPencil {
            pencil_width,
            stroke_pressure,
            paper_brightness,
            background,
            seed,
        } => check_slot(filter, "pencil_width", f64::from(pencil_width))
            .and(check_slot(
                filter,
                "stroke_pressure",
                f64::from(stroke_pressure),
            ))
            .and(check_slot(
                filter,
                "paper_brightness",
                f64::from(paper_brightness),
            ))
            .map(|()| {
                seeded(seed, move |p| {
                    artistic::colored_pencil(
                        p,
                        u(pencil_width),
                        u(stroke_pressure),
                        u(paper_brightness),
                        rgb(background),
                    )
                })
            }),
        Filter::Cutout {
            levels,
            edge_simplicity,
            edge_fidelity,
        } => check_slot(filter, "levels", f64::from(levels))
            .and(check_slot(
                filter,
                "edge_simplicity",
                f64::from(edge_simplicity),
            ))
            .and(check_slot(
                filter,
                "edge_fidelity",
                f64::from(edge_fidelity),
            ))
            .map(|()| {
                unseeded(move |p| {
                    artistic::cutout(p, u(levels), u(edge_simplicity), u(edge_fidelity))
                })
            }),
        Filter::DryBrush {
            brush_size,
            brush_detail,
            texture,
            seed,
        } => check_brush(brush_size, brush_detail, texture).map(|()| {
            seeded(seed, move |p| {
                artistic::dry_brush(p, u(brush_size), u(brush_detail), u(texture))
            })
        }),
        Filter::Fresco {
            brush_size,
            brush_detail,
            texture,
            seed,
        } => check_brush(brush_size, brush_detail, texture).map(|()| {
            seeded(seed, move |p| {
                artistic::fresco(p, u(brush_size), u(brush_detail), u(texture))
            })
        }),
        Filter::FilmGrain {
            grain,
            highlight_area,
            intensity,
            seed,
        } => check_slot(filter, "grain", f64::from(grain))
            .and(check_slot(
                filter,
                "highlight_area",
                f64::from(highlight_area),
            ))
            .and(check_slot(filter, "intensity", f64::from(intensity)))
            .map(|()| {
                seeded(seed, move |p| {
                    artistic::film_grain(p, u(grain), u(highlight_area), u(intensity))
                })
            }),
        Filter::NeonGlow {
            glow_size,
            glow_brightness,
            glow_color,
        } => check_slot(filter, "glow_size", f64::from(glow_size))
            .and(check_slot(
                filter,
                "glow_brightness",
                f64::from(glow_brightness),
            ))
            .map(|()| {
                // ponytail: CS6 tints with the document foreground and
                // background; the variant carries no colours yet, so the
                // defaults stand in.
                unseeded(move |p| {
                    artistic::neon_glow(
                        p,
                        glow_size,
                        u(glow_brightness),
                        rgb(glow_color),
                        Rgba8::BLACK,
                        Rgba8::WHITE,
                    )
                })
            }),
        Filter::PaintDaubs {
            brush_size,
            sharpness,
            brush_type,
            seed,
        } => check_slot(filter, "brush_size", f64::from(brush_size))
            .and(check_slot(filter, "sharpness", f64::from(sharpness)))
            .map(|()| {
                seeded(seed, move |p| {
                    artistic::paint_daubs(p, u(brush_size), u(sharpness), brush_type)
                })
            }),
        Filter::PaletteKnife {
            stroke_size,
            stroke_detail,
            softness,
        } => check_slot(filter, "stroke_size", f64::from(stroke_size))
            .and(check_slot(
                filter,
                "stroke_detail",
                f64::from(stroke_detail),
            ))
            .and(check_slot(filter, "softness", f64::from(softness)))
            .map(|()| {
                unseeded(move |p| {
                    artistic::palette_knife(p, u(stroke_size), u(stroke_detail), u(softness))
                })
            }),
        Filter::PlasticWrap {
            highlight_strength,
            detail,
            smoothness,
        } => check_slot(filter, "highlight_strength", f64::from(highlight_strength))
            .and(check_slot(filter, "detail", f64::from(detail)))
            .and(check_slot(filter, "smoothness", f64::from(smoothness)))
            .map(|()| {
                unseeded(move |p| {
                    artistic::plastic_wrap(p, u(highlight_strength), u(detail), u(smoothness))
                })
            }),
        Filter::PosterEdges {
            edge_thickness,
            edge_intensity,
            posterization,
        } => check_slot(filter, "edge_thickness", f64::from(edge_thickness))
            .and(check_slot(
                filter,
                "edge_intensity",
                f64::from(edge_intensity),
            ))
            .and(check_slot(
                filter,
                "posterization",
                f64::from(posterization),
            ))
            .map(|()| {
                unseeded(move |p| {
                    artistic::poster_edges(
                        p,
                        u(edge_thickness),
                        u(edge_intensity),
                        u(posterization),
                    )
                })
            }),
        Filter::RoughPastels {
            stroke_length,
            stroke_detail,
            texture,
            seed,
        } => check_slot(filter, "stroke_length", f64::from(stroke_length))
            .and(check_slot(
                filter,
                "stroke_detail",
                f64::from(stroke_detail),
            ))
            .and(check_texture(&texture))
            .map(|()| {
                seeded(seed, move |p| {
                    artistic::rough_pastels(
                        p,
                        u(stroke_length),
                        u(stroke_detail),
                        texture.surface,
                        u(texture.scaling),
                        u(texture.relief),
                        light(texture.light_direction),
                        texture.invert,
                    )
                })
            }),
        Filter::SmudgeStick {
            stroke_length,
            highlight_area,
            intensity,
            seed,
        } => check_slot(filter, "stroke_length", f64::from(stroke_length))
            .and(check_slot(
                filter,
                "highlight_area",
                f64::from(highlight_area),
            ))
            .and(check_slot(filter, "intensity", f64::from(intensity)))
            .map(|()| {
                seeded(seed, move |p| {
                    artistic::smudge_stick(p, u(stroke_length), u(highlight_area), u(intensity))
                })
            }),
        Filter::Sponge {
            brush_size,
            definition,
            smoothness,
            seed,
        } => check_slot(filter, "brush_size", f64::from(brush_size))
            .and(check_slot(filter, "definition", f64::from(definition)))
            .and(check_slot(filter, "smoothness", f64::from(smoothness)))
            .map(|()| {
                seeded(seed, move |p| {
                    artistic::sponge(p, u(brush_size), u(definition), u(smoothness))
                })
            }),
        Filter::Underpainting {
            brush_size,
            texture_coverage,
            texture,
            seed,
        } => check_slot(filter, "brush_size", f64::from(brush_size))
            .and(check_slot(
                filter,
                "texture_coverage",
                f64::from(texture_coverage),
            ))
            .and(check_texture(&texture))
            .map(|()| {
                seeded(seed, move |p| {
                    artistic::underpainting(
                        p,
                        u(brush_size),
                        u(texture_coverage),
                        texture.surface,
                        u(texture.scaling),
                        u(texture.relief),
                        light(texture.light_direction),
                        texture.invert,
                    )
                })
            }),
        Filter::Watercolor {
            brush_detail,
            shadow_intensity,
            texture,
            seed,
        } => check_slot(filter, "brush_detail", f64::from(brush_detail))
            .and(check_slot(
                filter,
                "shadow_intensity",
                f64::from(shadow_intensity),
            ))
            .and(check_slot(filter, "texture", f64::from(texture)))
            .map(|()| {
                seeded(seed, move |p| {
                    artistic::watercolor(p, u(brush_detail), u(shadow_intensity), u(texture))
                })
            }),
        Filter::AccentedEdges {
            edge_width,
            edge_brightness,
            smoothness,
        } => check_slot(filter, "edge_width", f64::from(edge_width))
            .and(check_slot(
                filter,
                "edge_brightness",
                f64::from(edge_brightness),
            ))
            .and(check_slot(filter, "smoothness", f64::from(smoothness)))
            .map(|()| {
                unseeded(move |p| {
                    brush_strokes::accented_edges(
                        p,
                        u(edge_width),
                        u(edge_brightness),
                        u(smoothness),
                    )
                })
            }),
        Filter::AngledStrokes {
            direction_balance,
            stroke_length,
            sharpness,
        } => check_slot(filter, "direction_balance", f64::from(direction_balance))
            .and(check_slot(
                filter,
                "stroke_length",
                f64::from(stroke_length),
            ))
            .and(check_slot(filter, "sharpness", f64::from(sharpness)))
            .map(|()| {
                unseeded(move |p| {
                    brush_strokes::angled_strokes(
                        p,
                        u(direction_balance),
                        u(stroke_length),
                        u(sharpness),
                    )
                })
            }),
        Filter::Crosshatch {
            stroke_length,
            sharpness,
            strength,
        } => check_slot(filter, "stroke_length", f64::from(stroke_length))
            .and(check_slot(filter, "sharpness", f64::from(sharpness)))
            .and(check_slot(filter, "strength", f64::from(strength)))
            .map(|()| {
                unseeded(move |p| {
                    brush_strokes::crosshatch(p, u(stroke_length), u(sharpness), u(strength))
                })
            }),
        Filter::DarkStrokes {
            balance,
            black_intensity,
            white_intensity,
        } => check_slot(filter, "balance", f64::from(balance))
            .and(check_slot(
                filter,
                "black_intensity",
                f64::from(black_intensity),
            ))
            .and(check_slot(
                filter,
                "white_intensity",
                f64::from(white_intensity),
            ))
            .map(|()| {
                unseeded(move |p| {
                    brush_strokes::dark_strokes(
                        p,
                        u(balance),
                        u(black_intensity),
                        u(white_intensity),
                    )
                })
            }),
        Filter::InkOutlines {
            stroke_length,
            dark_intensity,
            light_intensity,
        } => check_slot(filter, "stroke_length", f64::from(stroke_length))
            .and(check_slot(
                filter,
                "dark_intensity",
                f64::from(dark_intensity),
            ))
            .and(check_slot(
                filter,
                "light_intensity",
                f64::from(light_intensity),
            ))
            .map(|()| {
                unseeded(move |p| {
                    brush_strokes::ink_outlines(
                        p,
                        u(stroke_length),
                        u(dark_intensity),
                        u(light_intensity),
                    )
                })
            }),
        Filter::Spatter {
            spray_radius,
            smoothness,
            seed,
        } => check_slot(filter, "spray_radius", f64::from(spray_radius))
            .and(check_slot(filter, "smoothness", f64::from(smoothness)))
            .map(|()| {
                seeded(seed, move |p| {
                    brush_strokes::spatter(p, u(spray_radius), u(smoothness))
                })
            }),
        Filter::SprayedStrokes {
            stroke_length,
            spray_radius,
            direction,
            seed,
        } => check_slot(filter, "stroke_length", f64::from(stroke_length))
            .and(check_slot(filter, "spray_radius", f64::from(spray_radius)))
            .map(|()| {
                seeded(seed, move |p| {
                    brush_strokes::sprayed_strokes(p, u(stroke_length), u(spray_radius), direction)
                })
            }),
        Filter::SumiE {
            stroke_width,
            stroke_pressure,
            contrast,
        } => check_slot(filter, "stroke_width", f64::from(stroke_width))
            .and(check_slot(
                filter,
                "stroke_pressure",
                f64::from(stroke_pressure),
            ))
            .and(check_slot(filter, "contrast", f64::from(contrast)))
            .map(|()| {
                unseeded(move |p| {
                    brush_strokes::sumi_e(p, u(stroke_width), u(stroke_pressure), u(contrast))
                })
            }),

        Filter::BasRelief {
            detail,
            smoothness,
            light_direction,
            foreground,
            background,
        } => check_slot(filter, "detail", f64::from(detail))
            .and(check_slot(filter, "smoothness", f64::from(smoothness)))
            .map(|()| {
                unseeded(move |p| {
                    sketch::bas_relief(
                        p,
                        u(detail),
                        u(smoothness),
                        light_direction,
                        rgb(foreground),
                        rgb(background),
                    )
                })
            }),
        Filter::ChalkCharcoal {
            charcoal_area,
            chalk_area,
            stroke_pressure,
            foreground,
            background,
            seed,
        } => check_slot(filter, "charcoal_area", f64::from(charcoal_area))
            .and(check_slot(filter, "chalk_area", f64::from(chalk_area)))
            .and(check_slot(
                filter,
                "stroke_pressure",
                f64::from(stroke_pressure),
            ))
            .map(|()| {
                seeded(seed, move |p| {
                    sketch::chalk_and_charcoal(
                        p,
                        u(charcoal_area),
                        u(chalk_area),
                        u(stroke_pressure),
                        rgb(foreground),
                        rgb(background),
                    )
                })
            }),
        Filter::Charcoal {
            thickness,
            detail,
            light_dark_balance,
            foreground,
            background,
            seed,
        } => check_slot(filter, "thickness", f64::from(thickness))
            .and(check_slot(filter, "detail", f64::from(detail)))
            .and(check_slot(
                filter,
                "light_dark_balance",
                f64::from(light_dark_balance),
            ))
            .map(|()| {
                seeded(seed, move |p| {
                    sketch::charcoal(
                        p,
                        u(thickness),
                        u(detail),
                        u(light_dark_balance),
                        rgb(foreground),
                        rgb(background),
                    )
                })
            }),
        Filter::Chrome { detail, smoothness } => check_slot(filter, "detail", f64::from(detail))
            .and(check_slot(filter, "smoothness", f64::from(smoothness)))
            .map(|()| unseeded(move |p| sketch::chrome(p, u(detail), u(smoothness)))),
        Filter::ConteCrayon {
            foreground_level,
            background_level,
            texture,
            foreground,
            background,
            seed,
        } => check_slot(filter, "foreground_level", f64::from(foreground_level))
            .and(check_slot(
                filter,
                "background_level",
                f64::from(background_level),
            ))
            .and(check_texture(&texture))
            .map(|()| {
                seeded(seed, move |p| {
                    sketch::conte_crayon(
                        p,
                        u(foreground_level),
                        u(background_level),
                        texture.surface,
                        u(texture.scaling),
                        u(texture.relief),
                        light(texture.light_direction),
                        texture.invert,
                        rgb(foreground),
                        rgb(background),
                    )
                })
            }),
        Filter::GraphicPen {
            stroke_length,
            light_dark_balance,
            direction,
            foreground,
            background,
        } => check_slot(filter, "stroke_length", f64::from(stroke_length))
            .and(check_slot(
                filter,
                "light_dark_balance",
                f64::from(light_dark_balance),
            ))
            .map(|()| {
                unseeded(move |p| {
                    sketch::graphic_pen(
                        p,
                        u(stroke_length),
                        u(light_dark_balance),
                        direction,
                        rgb(foreground),
                        rgb(background),
                    )
                })
            }),
        Filter::HalftonePattern {
            size,
            contrast,
            pattern,
        } => check_slot(filter, "size", f64::from(size))
            .and(check_slot(filter, "contrast", f64::from(contrast)))
            .map(|()| {
                // ponytail: CS6 draws with the document foreground and
                // background; the variant carries no colours yet, so CS6's
                // default black and white stand in.
                unseeded(move |p| {
                    sketch::halftone_pattern(
                        p,
                        u(size),
                        u(contrast),
                        pattern,
                        Rgba8::BLACK,
                        Rgba8::WHITE,
                    )
                })
            }),
        Filter::NotePaper {
            image_balance,
            graininess,
            relief,
            seed,
        } => check_slot(filter, "image_balance", f64::from(image_balance))
            .and(check_slot(filter, "graininess", f64::from(graininess)))
            .and(check_slot(filter, "relief", f64::from(relief)))
            .map(|()| {
                // ponytail: CS6 draws with the document foreground and
                // background; the variant carries no colours yet, so CS6's
                // default black and white stand in.
                seeded(seed, move |p| {
                    sketch::note_paper(
                        p,
                        u(image_balance),
                        u(graininess),
                        u(relief),
                        Rgba8::BLACK,
                        Rgba8::WHITE,
                    )
                })
            }),
        Filter::Photocopy { detail, darkness } => check_slot(filter, "detail", f64::from(detail))
            .and(check_slot(filter, "darkness", f64::from(darkness)))
            .map(|()| {
                // ponytail: CS6 draws with the document foreground and
                // background; the variant carries no colours yet, so CS6's
                // default black and white stand in.
                unseeded(move |p| {
                    sketch::photocopy(p, u(detail), u(darkness), Rgba8::BLACK, Rgba8::WHITE)
                })
            }),
        Filter::Plaster {
            image_balance,
            smoothness,
            light_direction,
            foreground,
            background,
        } => check_slot(filter, "image_balance", f64::from(image_balance))
            .and(check_slot(filter, "smoothness", f64::from(smoothness)))
            .map(|()| {
                unseeded(move |p| {
                    sketch::plaster(
                        p,
                        u(image_balance),
                        u(smoothness),
                        light_direction,
                        rgb(foreground),
                        rgb(background),
                    )
                })
            }),
        Filter::Reticulation {
            density,
            black_level,
            white_level,
            foreground,
            background,
            seed,
        } => check_slot(filter, "density", f64::from(density))
            .and(check_slot(filter, "black_level", f64::from(black_level)))
            .and(check_slot(filter, "white_level", f64::from(white_level)))
            .map(|()| {
                seeded(seed, move |p| {
                    sketch::reticulation(
                        p,
                        u(density),
                        u(black_level),
                        u(white_level),
                        rgb(foreground),
                        rgb(background),
                    )
                })
            }),
        Filter::Stamp {
            light_dark_balance,
            smoothness,
            foreground,
            background,
        } => check_slot(filter, "light_dark_balance", f64::from(light_dark_balance))
            .and(check_slot(filter, "smoothness", f64::from(smoothness)))
            .map(|()| {
                unseeded(move |p| {
                    sketch::stamp(
                        p,
                        u(light_dark_balance),
                        u(smoothness),
                        rgb(foreground),
                        rgb(background),
                    )
                })
            }),
        Filter::TornEdges {
            image_balance,
            smoothness,
            contrast,
            foreground,
            background,
        } => check_slot(filter, "image_balance", f64::from(image_balance))
            .and(check_slot(filter, "smoothness", f64::from(smoothness)))
            .and(check_slot(filter, "contrast", f64::from(contrast)))
            .map(|()| {
                unseeded(move |p| {
                    sketch::torn_edges(
                        p,
                        u(image_balance),
                        u(smoothness),
                        u(contrast),
                        rgb(foreground),
                        rgb(background),
                    )
                })
            }),
        Filter::WaterPaper {
            fiber_length,
            brightness,
            contrast,
            seed,
        } => check_slot(filter, "fiber_length", f64::from(fiber_length))
            .and(check_slot(filter, "brightness", f64::from(brightness)))
            .and(check_slot(filter, "contrast", f64::from(contrast)))
            .map(|()| {
                seeded(seed, move |p| {
                    sketch::water_paper(p, u(fiber_length), u(brightness), u(contrast))
                })
            }),
        Filter::Craquelure {
            crack_spacing,
            crack_depth,
            crack_brightness,
        } => check_slot(filter, "crack_spacing", f64::from(crack_spacing))
            .and(check_slot(filter, "crack_depth", f64::from(crack_depth)))
            .and(check_slot(
                filter,
                "crack_brightness",
                f64::from(crack_brightness),
            ))
            .map(|()| {
                unseeded(move |p| {
                    texture::craquelure(p, u(crack_spacing), u(crack_depth), u(crack_brightness))
                })
            }),
        Filter::Grain {
            intensity,
            contrast,
            grain_type,
            background,
            seed,
        } => check_slot(filter, "intensity", f64::from(intensity))
            .and(check_slot(filter, "contrast", f64::from(contrast)))
            .map(|()| {
                seeded(seed, move |p| {
                    texture::grain(
                        p,
                        u(intensity),
                        u(contrast),
                        grain_type,
                        Rgba8::BLACK,
                        rgb(background),
                    )
                })
            }),
        Filter::MosaicTiles {
            tile_size,
            grout_width,
            lighten_grout,
            seed,
        } => check_slot(filter, "tile_size", f64::from(tile_size))
            .and(check_slot(filter, "grout_width", f64::from(grout_width)))
            .and(check_slot(
                filter,
                "lighten_grout",
                f64::from(lighten_grout),
            ))
            .map(|()| {
                seeded(seed, move |p| {
                    texture::mosaic_tiles(p, u(tile_size), u(grout_width), u(lighten_grout))
                })
            }),
        Filter::Patchwork {
            square_size,
            relief,
            seed,
        } => check_slot(filter, "square_size", f64::from(square_size))
            .and(check_slot(filter, "relief", f64::from(relief)))
            .map(|()| {
                seeded(seed, move |p| {
                    texture::patchwork(p, u(square_size), u(relief))
                })
            }),
        Filter::StainedGlass {
            cell_size,
            border_thickness,
            light_intensity,
            foreground,
            seed,
        } => check_slot(filter, "cell_size", f64::from(cell_size))
            .and(check_slot(
                filter,
                "border_thickness",
                f64::from(border_thickness),
            ))
            .and(check_slot(
                filter,
                "light_intensity",
                f64::from(light_intensity),
            ))
            .map(|()| {
                seeded(seed, move |p| {
                    texture::stained_glass(
                        p,
                        u(cell_size),
                        u(border_thickness),
                        u(light_intensity),
                        rgb(foreground),
                    )
                })
            }),
        Filter::Texturizer { texture } => check_texture(&texture).map(|()| {
            unseeded(move |p| {
                texture::texturizer(
                    p,
                    texture.surface,
                    u(texture.scaling),
                    u(texture.relief),
                    light(texture.light_direction),
                    texture.invert,
                )
            })
        }),
        Filter::GaussianBlur { .. }
        | Filter::BoxBlur { .. }
        | Filter::ShapeBlur { .. }
        | Filter::MotionBlur { .. }
        | Filter::RadialBlur { .. }
        | Filter::Blur
        | Filter::BlurMore
        | Filter::SmartBlur { .. }
        | Filter::LensBlur { .. }
        | Filter::FieldBlur { .. }
        | Filter::IrisBlur { .. }
        | Filter::TiltShift { .. }
        | Filter::PathBlur { .. }
        | Filter::SpinBlur { .. }
        | Filter::BlurGallery { .. }
        | Filter::Sharpen
        | Filter::SharpenMore
        | Filter::UnsharpMask { .. }
        | Filter::Median { .. }
        | Filter::Despeckle
        | Filter::ReduceNoise(..)
        | Filter::Maximum { .. }
        | Filter::Minimum { .. }
        | Filter::Offset { .. }
        | Filter::HighPass { .. }
        | Filter::Custom { .. }
        | Filter::Solarize
        | Filter::NtscColors
        | Filter::DeInterlace { .. }
        | Filter::Liquify { .. }
        | Filter::AdaptiveWideAngle { .. }
        | Filter::LensCorrection { .. }
        | Filter::VanishingPoint { .. }
        | Filter::OceanRipple { .. }
        | Filter::Glass { .. }
        | Filter::DiffuseGlow { .. }
        | Filter::Clouds { .. }
        | Filter::DifferenceClouds { .. }
        | Filter::Fibers { .. }
        | Filter::LensFlare { .. }
        | Filter::Lighting { .. }
        | Filter::OilPaint { .. }
        | Filter::SmartSharpen { .. }
        | Filter::HdrToning(..)
        | Filter::EmbedWatermark { .. } => return None,
    };
    Some(plan)
}

fn unseeded(f: impl FnOnce(&mut Pixmap) + 'static) -> (u64, Run) {
    (0, Box::new(f))
}

fn seeded(seed: u64, f: impl FnOnce(&mut Pixmap) + 'static) -> (u64, Run) {
    (seed, Box::new(f))
}

#[cfg(test)]
mod tests {
    use super::*;

    fn ramp() -> PixelBuffer {
        let mut buffer = PixelBuffer::new(8, 8, 3);
        for (i, v) in buffer.data.iter_mut().enumerate() {
            *v = (i * 7) as u8;
        }
        buffer
    }

    #[test]
    fn shear_validation_rejects_bad_curves_without_touching_the_buffer() {
        // The rejected shapes the spec fixes: fewer than two points, a
        // non-finite coordinate, a position that does not strictly increase,
        // and a coordinate outside -1..=1.
        let cases: &[&[(f64, f64)]] = &[
            &[(0.0, 0.0)],
            &[(0.0, 0.0), (0.0, 1.0)],
            &[(0.5, 0.0), (0.2, 1.0)],
            &[(0.0, 0.0), (f64::NAN, 1.0)],
            &[(0.0, 0.0), (1.0, f64::INFINITY)],
            &[(-1.5, 0.0), (1.0, 0.0)],
            &[(0.0, 0.0), (1.0, 1.5)],
        ];
        for curve in cases {
            let mut buffer = ramp();
            let before = buffer.data.clone();
            let filter = Filter::Shear {
                curve: curve.to_vec(),
                fill: ShearFill::WrapAround,
            };
            let applied = apply(&filter, &mut buffer);
            assert!(
                matches!(applied, Some(Err(FilterError::InvalidParams(_)))),
                "curve {curve:?} was not rejected: {applied:?}"
            );
            assert_eq!(buffer.data, before, "curve {curve:?} mutated the buffer");
        }
    }
}
