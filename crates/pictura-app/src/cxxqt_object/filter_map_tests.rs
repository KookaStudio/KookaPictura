use super::*;
use pictura_core::shape::CUSTOM_SHAPE_NAMES;
use pictura_filters::catalogue::GALLERY_TAIL;
use pictura_filters::{
    BlurNoise, BlurNoiseKind, BlurPath, BlurPin, BokehParams, ChannelDetail, DisplaceFit, Filter,
    FrameOptions, GlassTexture, IrisPin, IrisShape, LightType, MorphologyPreserve,
    NoiseDistribution, PathMotion, Quality, RadialMethod, ReduceNoiseParams, SharpenRemove,
    ShearFill, SmartBlurMode, SpinPin, SpinStrobe, TextureChannel, TextureOptions, TextureSurface,
    TiltPin, TonalFade, WaveType, WindMethod, MAX_FIELD_PINS, MAX_PATH_POINTS,
};

fn slots(kind: &str) -> usize {
    super::descriptor::arity(kind).unwrap_or_else(|| panic!("{kind} has no descriptor"))
}

#[test]
fn engine_only_kinds_are_not_filter_commands() {
    assert!(crate::cxxqt_object::layer_codec::filter_from_kind("hdr-toning").is_none());
}

#[test]
fn every_kind_defaults_from_empty_and_rejects_wrong_arity() {
    for descriptor in super::descriptor::all() {
        let kind = descriptor.id;
        let n = descriptor.slots();
        assert!(
            filter_from_kind_params(kind, &[]).is_some(),
            "{kind} must default from an empty slot list"
        );
        let defaults = descriptor.defaults();
        assert_eq!(defaults.len(), n, "{kind}'s defaults must cover every slot");
        assert!(
            filter_from_kind_params(kind, &defaults).is_some(),
            "{kind} must accept its descriptor defaults"
        );
        let mut too_many = defaults.clone();
        too_many.push(0.0);
        assert!(
            filter_from_kind_params(kind, &too_many).is_none(),
            "{kind} must refuse {} slots",
            n + 1
        );
        if n > 1 {
            let mut too_few = defaults;
            too_few.pop();
            assert!(
                filter_from_kind_params(kind, &too_few).is_none(),
                "{kind} must refuse {} slots",
                n - 1
            );
        }
    }
    assert!(filter_from_kind_params("bogus", &[]).is_none());
}

#[test]
fn morphology_preserve_maps_from_the_slots() {
    assert_eq!(
        filter_from_kind_params("maximum", &[]),
        Some(Filter::Maximum {
            radius: 2,
            preserve: MorphologyPreserve::Squareness,
        })
    );
    assert_eq!(
        filter_from_kind_params("minimum", &[4.0, 1.0]),
        Some(Filter::Minimum {
            radius: 4,
            preserve: MorphologyPreserve::Roundness,
        })
    );
}

#[test]
fn parameter_values_override_defaults() {
    assert_eq!(
        filter_from_kind_params("gaussian-blur", &[12.5]),
        Some(Filter::GaussianBlur { radius: 12.5 })
    );
    assert_eq!(
        filter_from_kind_params("add-noise", &[50.0, 1.0, 1.0, 7.0]),
        Some(Filter::AddNoise {
            amount: 50.0,
            distribution: NoiseDistribution::Gaussian,
            monochromatic: true,
            seed: 7,
        })
    );
    assert_eq!(
        filter_from_kind_params("radial-blur", &[1.0, 20.0, 2.0, 0.25, 0.75]),
        Some(Filter::RadialBlur {
            method: RadialMethod::Zoom,
            amount: 20.0,
            quality: Quality::Best,
            center: (0.25, 0.75),
        })
    );
    // Wind direction is a Choice index: 0 = "From the Right", 1 = "From the Left".
    assert_eq!(
        filter_from_kind_params("wind", &[2.0, 0.0]),
        Some(Filter::Wind {
            method: WindMethod::Stagger,
            from_right: true,
        })
    );
    assert_eq!(
        filter_from_kind_params("wind", &[2.0, 1.0]),
        Some(Filter::Wind {
            method: WindMethod::Stagger,
            from_right: false,
        })
    );
}

#[test]
fn reduce_noise_defaults_and_per_channel_mapping() {
    // Empty slots: composite Strength 6, everything else off, all channels equal.
    assert_eq!(
        filter_from_kind_params("reduce-noise", &[]),
        Some(Filter::ReduceNoise(ReduceNoiseParams {
            reduce_color_noise: 0.0,
            sharpen_details: 0.0,
            remove_jpeg_artifacts: false,
            channels: [ChannelDetail {
                strength: 6.0,
                preserve_details: 0.0,
            }; 3],
        }))
    );
    // Advanced off: the composite pair stands for every channel.
    let mut slots = vec![0.0f64; 12];
    slots[0] = 8.0;
    slots[1] = 30.0;
    slots[2] = 40.0;
    slots[3] = 20.0;
    slots[4] = 1.0;
    slots[6] = 1.0; // ignored while Advanced is off
    assert_eq!(
        filter_from_kind_params("reduce-noise", &slots),
        Some(Filter::ReduceNoise(ReduceNoiseParams {
            reduce_color_noise: 40.0,
            sharpen_details: 20.0,
            remove_jpeg_artifacts: true,
            channels: [ChannelDetail {
                strength: 8.0,
                preserve_details: 30.0,
            }; 3],
        }))
    );
    // Advanced on: each channel keeps its own pair.
    slots[5] = 1.0;
    slots[6] = 2.0;
    slots[7] = 10.0;
    slots[8] = 4.0;
    slots[9] = 50.0;
    slots[10] = 9.0;
    slots[11] = 90.0;
    assert_eq!(
        filter_from_kind_params("reduce-noise", &slots),
        Some(Filter::ReduceNoise(ReduceNoiseParams {
            reduce_color_noise: 40.0,
            sharpen_details: 20.0,
            remove_jpeg_artifacts: true,
            channels: [
                ChannelDetail {
                    strength: 2.0,
                    preserve_details: 10.0,
                },
                ChannelDetail {
                    strength: 4.0,
                    preserve_details: 50.0,
                },
                ChannelDetail {
                    strength: 9.0,
                    preserve_details: 90.0,
                },
            ],
        }))
    );
}

#[test]
fn multi_slot_offsets_decode_correctly() {
    // rgb group at base 1.
    assert_eq!(
        filter_from_kind_params("pointillize", &[3.0, 10.0, 20.0, 30.0, 9.0]),
        Some(Filter::Pointillize {
            cell_size: 3,
            background: [10, 20, 30],
            seed: 9,
        })
    );
    // A 5-slot TextureOptions block.
    assert_eq!(
        filter_from_kind_params("texturizer", &[1.0, 55.0, 7.0, 3.0, 1.0]),
        Some(Filter::Texturizer {
            texture: TextureOptions {
                surface: TextureSurface::Burlap,
                scaling: 55,
                relief: 7,
                light_direction: 3,
                invert: true,
            },
        })
    );
    // The count + control-point pairs + fill shear encoding.
    let mut shear = vec![0.0; SHEAR_SLOTS];
    shear[0] = 3.0;
    shear[1] = -1.0;
    shear[2] = -0.5;
    shear[3] = 0.25;
    shear[4] = 0.75;
    shear[5] = 1.0;
    shear[6] = 0.5;
    shear[SHEAR_SLOTS - 1] = 1.0;
    assert_eq!(
        filter_from_kind_params("shear", &shear),
        Some(Filter::Shear {
            curve: vec![(-1.0, -0.5), (0.25, 0.75), (1.0, 0.5)],
            fill: ShearFill::RepeatEdgePixels,
        })
    );
    // Wave wavelength/amplitude/scale pairs.
    assert_eq!(
        filter_from_kind_params("wave", &[4.0, 6.0, 8.0, 2.0, 3.0, 1.0, 50.0, 75.0, 11.0]),
        Some(Filter::Wave {
            generators: 4,
            wavelength: (6.0, 8.0),
            amplitude: (2.0, 3.0),
            kind: WaveType::Triangle,
            scale: (50.0, 75.0),
            seed: 11,
            repeat_edge: true,
        })
    );
    // Smart Sharpen shadow (6..9) and highlight (9..12) TonalFade blocks.
    assert_eq!(
        filter_from_kind_params(
            "smart-sharpen",
            &[50.0, 2.0, 30.0, 1.0, 45.0, 1.0, 10.0, 20.0, 3.0, 40.0, 50.0, 4.0],
        ),
        Some(Filter::SmartSharpen {
            amount: 50.0,
            radius: 2.0,
            reduce_noise: 30.0,
            remove: SharpenRemove::LensBlur,
            angle: 45.0,
            more_accurate: true,
            shadow: TonalFade {
                amount: 10,
                width: 20,
                radius: 3,
            },
            highlight: TonalFade {
                amount: 40,
                width: 50,
                radius: 4,
            },
        })
    );
}

#[test]
fn lighting_maps_a_rig_of_any_size_up_to_the_cap() {
    let rig = [255.0, 200.0, 100.0, 10.0, 20.0, 30.0, 40.0, 2.0, 60.0];
    let spot = [
        0.0, 1.0, 255.0, 0.0, 0.0, 35.0, 69.0, 0.25, 0.75, -35.0, 0.6, 0.3, 50.0,
    ];
    let infinite = [
        2.0, 0.0, 0.0, 0.0, 255.0, -50.0, 0.0, 0.5, 0.5, 90.0, 0.2, 0.2, 30.0,
    ];
    let params: Vec<f64> = [&rig[..], &spot[..], &infinite[..]].concat();
    let Some(Filter::Lighting { lighting }) = filter_from_kind_params("lighting-effects", &params)
    else {
        panic!("a two-light rig must map");
    };
    assert_eq!(lighting.colorize, [255, 200, 100]);
    assert_eq!(lighting.texture, TextureChannel::Green);
    assert_eq!(lighting.height, 60.0);
    assert_eq!(lighting.lights.len(), 2);
    let (first, second) = (lighting.lights[0], lighting.lights[1]);
    assert_eq!(first.kind, LightType::Spot);
    assert_eq!(first.color, [255, 0, 0]);
    assert_eq!((first.center, first.width), ((0.25, 0.75), 0.3));
    assert_eq!(second.kind, LightType::Infinite);
    assert!(!second.on);
    assert_eq!((second.angle, second.elevation), (90.0, 30.0));

    let mut partial = params.clone();
    partial.pop();
    assert!(filter_from_kind_params("lighting-effects", &partial).is_none());
    let full: Vec<f64> = rig
        .iter()
        .chain(
            spot.iter()
                .cycle()
                .take(spot.len() * pictura_filters::MAX_LIGHTS),
        )
        .copied()
        .collect();
    assert!(filter_from_kind_params("lighting-effects", &full).is_some());
    let over: Vec<f64> = full.iter().chain(spot.iter()).copied().collect();
    assert!(filter_from_kind_params("lighting-effects", &over).is_none());
}

#[test]
fn gallery_distort_kinds_default_to_cs6() {
    assert_eq!(
        filter_from_kind_params("diffuse-glow", &[]),
        Some(Filter::DiffuseGlow {
            graininess: 6,
            glow_amount: 10,
            clear_amount: 15,
            seed: 1,
        })
    );
    assert_eq!(
        filter_from_kind_params("glass", &[]),
        Some(Filter::Glass {
            distortion: 5,
            smoothness: 3,
            texture: GlassTexture::Frosted,
            scaling: 100,
            invert: false,
        })
    );
    assert_eq!(
        filter_from_kind_params("glass", &[19.0, 15.0, 3.0, 162.0, 1.0]),
        Some(Filter::Glass {
            distortion: 19,
            smoothness: 15,
            texture: GlassTexture::TinyLens,
            scaling: 162,
            invert: true,
        })
    );
}

#[test]
fn displace_reads_its_slots_and_refuses_a_map_it_no_longer_has() {
    // CS6's defaults: 10% both ways, Stretch To Fit, Repeat Edge Pixels, and
    // no map yet, which moves nothing.
    assert_eq!(
        filter_from_kind_params("displace", &[]),
        Some(Filter::Displace {
            map: std::sync::Arc::new(pictura_filters::DisplaceMap::neutral()),
            horizontal_scale: 10.0,
            vertical_scale: 10.0,
            fit: DisplaceFit::StretchToFit,
            wrap: false,
        })
    );
    let Some(Filter::Displace {
        horizontal_scale,
        vertical_scale,
        fit,
        wrap,
        ..
    }) = filter_from_kind_params("displace", &[-40.0, 250.0, 1.0, 0.0, 0.0])
    else {
        panic!("displace did not decode");
    };
    assert_eq!((horizontal_scale, vertical_scale), (-40.0, 250.0));
    assert_eq!((fit, wrap), (DisplaceFit::Tile, true));
    assert!(filter_from_kind_params("displace", &[10.0, 10.0, 0.0, 1.0, 4e9]).is_none());
}

#[test]
fn liquify_names_a_kept_mesh_and_refuses_one_it_no_longer_has() {
    // No mesh yet (a dialog's default slot) moves nothing.
    let Some(Filter::Liquify { mesh }) = filter_from_kind_params("liquify", &[]) else {
        panic!("liquify did not default");
    };
    assert!(mesh.is_identity());
    assert!(filter_from_kind_params("liquify", &[4e9]).is_none());
    assert!(filter_from_kind_params("liquify", &[1.0, 2.0]).is_none());
}

#[test]
fn vanishing_point_names_a_kept_edit_and_refuses_one_it_no_longer_has() {
    let Some(Filter::VanishingPoint { edit }) = filter_from_kind_params("vanishing-point", &[0.0])
    else {
        panic!("vanishing-point did not map");
    };
    assert!(edit.is_empty());
    assert!(filter_from_kind_params("vanishing-point", &[]).is_some());
    assert!(filter_from_kind_params("vanishing-point", &[4e9]).is_none());
    assert!(filter_from_kind_params("vanishing-point", &[1.0, 2.0]).is_none());
}

#[test]
fn adaptive_wide_angle_reads_its_slots_and_refuses_an_unkept_set() {
    let Some(Filter::AdaptiveWideAngle { params }) = filter_from_kind_params(
        "adaptive-wide-angle",
        &[
            1.0, 120.0, 10.0, 1.5, 0.1, -0.2, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
        ],
    ) else {
        panic!("adaptive-wide-angle did not map");
    };
    assert_eq!(
        params.correction,
        pictura_filters::AwaCorrection::Perspective
    );
    assert_eq!(
        (params.scale, params.focal_length, params.crop_factor),
        (1.2, 10.0, 1.5)
    );
    assert_eq!(params.offset, [0.1, -0.2]);
    assert!(params.constraints.is_empty());
    assert!(filter_from_kind_params("adaptive-wide-angle", &[]).is_some());
    let unkept = [
        0.0, 100.0, 10.0, 1.0, 0.0, 0.0, 4e9, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
    ];
    // The kind's seven original slots alone are refused (#891 added Auto's).
    assert!(filter_from_kind_params("adaptive-wide-angle", &unkept[..7]).is_none());
    assert!(filter_from_kind_params("adaptive-wide-angle", &unkept).is_none());
}

#[test]
fn offset_default_is_identity() {
    assert_eq!(
        filter_from_kind_params("offset", &[]),
        Some(Filter::Offset {
            horizontal: 0,
            vertical: 0,
            wrap: true,
            repeat: false,
            background: [0, 0, 0],
            transparent: false,
        })
    );
}

#[test]
fn custom_reads_its_grid_row_by_row_then_scale_and_offset() {
    let mut identity = [[0.0; 5]; 5];
    identity[2][2] = 1.0;
    assert_eq!(
        filter_from_kind_params("custom", &[]),
        Some(Filter::Custom {
            kernel: identity,
            scale: 1.0,
            offset: 0.0,
        })
    );
    let mut params: Vec<f64> = (0..25).map(|i| i as f64 - 12.0).collect();
    params.extend([9.0, 128.0]);
    let Some(Filter::Custom {
        kernel,
        scale,
        offset,
    }) = filter_from_kind_params("custom", &params)
    else {
        panic!("custom did not decode");
    };
    assert_eq!(kernel[0][1], -11.0);
    assert_eq!(kernel[1][0], -7.0);
    assert_eq!(kernel[4][4], 12.0);
    assert_eq!((scale, offset), (9.0, 128.0));
    assert!(filter_from_kind_params("custom", &params[..26]).is_none());
}

#[test]
fn shape_blur_reads_radius_then_shape() {
    assert_eq!(
        filter_from_kind_params("shape-blur", &[]),
        Some(Filter::ShapeBlur {
            shape: 0,
            radius: 10,
        })
    );
    assert_eq!(
        filter_from_kind_params("shape-blur", &[46.0, 1.0]),
        Some(Filter::ShapeBlur {
            shape: 1,
            radius: 46,
        })
    );
    let Some(Filter::ShapeBlur { shape, .. }) = filter_from_kind_params("shape-blur", &[5.0, 99.0])
    else {
        panic!("shape-blur did not decode");
    };
    assert_eq!(
        shape,
        CUSTOM_SHAPE_NAMES.len() - 1,
        "an unknown shape clamps"
    );
    assert!(filter_from_kind_params("shape-blur", &[5.0]).is_none());
}

#[test]
fn smart_blur_reads_radius_threshold_quality_mode() {
    assert_eq!(
        filter_from_kind_params("smart-blur", &[]),
        Some(Filter::SmartBlur {
            radius: 3.0,
            threshold: 25.0,
            quality: Quality::Draft,
            mode: SmartBlurMode::Normal,
        })
    );
    assert_eq!(
        filter_from_kind_params("smart-blur", &[53.1, 25.0, 1.0, 2.0]),
        Some(Filter::SmartBlur {
            radius: 53.1,
            threshold: 25.0,
            quality: Quality::Good,
            mode: SmartBlurMode::OverlayEdge,
        })
    );
    assert_eq!(
        filter_from_kind_params("smart-blur", &[0.0, 400.0, 2.0, 1.0]),
        Some(Filter::SmartBlur {
            radius: 0.0,
            threshold: 400.0,
            quality: Quality::Best,
            mode: SmartBlurMode::EdgeOnly,
        }),
        "the builder keeps the row's values; apply rejects out-of-range"
    );
    assert!(filter_from_kind_params("smart-blur", &[3.0, 25.0, 0.0]).is_none());
}

#[test]
fn lens_blur_defaults_and_refuses_a_missing_depth_map() {
    let Some(Filter::LensBlur {
        depth,
        focal,
        invert,
        shape,
        radius,
        curvature,
        rotation,
        specular_brightness,
        specular_threshold,
        noise_amount,
        noise_distribution,
        monochromatic,
        faster,
        seed,
    }) = filter_from_kind_params("lens-blur", &[])
    else {
        panic!("lens blur did not decode");
    };
    assert!(depth.is_none(), "Source None carries no map");
    assert_eq!((focal, invert), (126, false));
    assert_eq!(shape, IrisShape::Triangle);
    assert_eq!((radius, curvature, rotation), (50, 33, 191.0));
    assert_eq!((specular_brightness, specular_threshold), (44, 93));
    assert_eq!((noise_amount, monochromatic), (47, false));
    assert_eq!(noise_distribution, NoiseDistribution::Gaussian);
    assert!(faster, "Preview defaults to Faster");
    assert_eq!(seed, 1);

    // A real source whose id names no kept map is refused...
    let mut params = vec![0.0; slots("lens-blur")];
    params[1] = 1.0;
    assert!(filter_from_kind_params("lens-blur", &params).is_none());
    // ...and a registered map resolves, with the accurate commit flag.
    let id = crate::cxxqt_object::filter_tools::lens_blur_depths::register(
        pictura_filters::DepthMap::new(1, 1, vec![128]).unwrap(),
    );
    params[0] = 1.0;
    params[13] = f64::from(id);
    let Some(Filter::LensBlur {
        depth: Some(map),
        faster,
        ..
    }) = filter_from_kind_params("lens-blur", &params)
    else {
        panic!("a registered depth map did not resolve");
    };
    assert_eq!(map.width(), 1);
    assert!(!faster, "More Accurate decodes to faster = false");
}

#[test]
fn field_blur_defaults_and_accepts_a_variable_pin_list() {
    let default_pin = vec![BlurPin {
        x: 0.5,
        y: 0.5,
        blur: 0.0,
    }];
    assert_eq!(
        filter_from_kind_params("field-blur", &[]),
        Some(Filter::FieldBlur {
            pins: default_pin.clone(),
            bokeh: BokehParams::default(),
            noise: BlurNoise::default(),
        }),
        "an empty list is one centred pin with the default effects"
    );
    assert_eq!(
        filter_from_kind_params("field-blur", &vec![0.0; slots("field-blur")]),
        Some(Filter::FieldBlur {
            pins: default_pin,
            bokeh: BokehParams {
                enabled: false,
                light_bokeh: 0.0,
                bokeh_color: 0.0,
                light_range: (0, 0),
            },
            noise: BlurNoise {
                enabled: false,
                amount: 0.0,
                size: 0.0,
                roughness: 0.0,
                color: 0.0,
                highlights: 0.0,
                kind: BlurNoiseKind::Gaussian,
                seed: 0,
            },
        }),
        "the canonical all-defaults list is one centred pin"
    );

    // One pin with the whole effects tail set.
    let mut one = vec![0.0; slots("field-blur")];
    one[..17].copy_from_slice(&[
        1.0, 0.25, 0.75, 12.0, // pin
        1.0, 30.0, 50.0, 40.0, 200.0, // bokeh
        1.0, 20.0, 40.0, 30.0, 25.0, 10.0, 1.0, 7.0, // noise
    ]);
    assert_eq!(
        filter_from_kind_params("field-blur", &one),
        Some(Filter::FieldBlur {
            pins: vec![BlurPin {
                x: 0.25,
                y: 0.75,
                blur: 12.0
            }],
            bokeh: BokehParams {
                enabled: true,
                light_bokeh: 30.0,
                bokeh_color: 50.0,
                light_range: (40, 200),
            },
            noise: BlurNoise {
                enabled: true,
                amount: 20.0,
                size: 40.0,
                roughness: 30.0,
                color: 25.0,
                highlights: 10.0,
                kind: BlurNoiseKind::Uniform,
                seed: 7,
            },
        })
    );

    // Two pins move the tail behind their six slots.
    let mut two = vec![0.0; 1 + 6 + GALLERY_TAIL];
    two[..7].copy_from_slice(&[2.0, 0.1, 0.2, 0.0, 0.9, 0.8, 40.0]);
    two[7..].copy_from_slice(&one[4..]);
    assert_eq!(
        filter_from_kind_params("field-blur", &two),
        Some(Filter::FieldBlur {
            pins: vec![
                BlurPin {
                    x: 0.1,
                    y: 0.2,
                    blur: 0.0
                },
                BlurPin {
                    x: 0.9,
                    y: 0.8,
                    blur: 40.0
                },
            ],
            bokeh: BokehParams {
                enabled: true,
                light_bokeh: 30.0,
                bokeh_color: 50.0,
                light_range: (40, 200),
            },
            noise: BlurNoise {
                enabled: true,
                amount: 20.0,
                size: 40.0,
                roughness: 30.0,
                color: 25.0,
                highlights: 10.0,
                kind: BlurNoiseKind::Uniform,
                seed: 7,
            },
        })
    );

    // A count that does not match the list length (including the old
    // no-tail layout), a list with no count, and more pins than the cap are
    // all refused.
    assert!(filter_from_kind_params("field-blur", &[2.0, 0.1, 0.2, 0.0]).is_none());
    assert!(filter_from_kind_params("field-blur", &[1.0, 0.5, 0.5, 10.0]).is_none());
    assert!(filter_from_kind_params("field-blur", &[1.0, 0.5, 0.5]).is_none());
    let mut too_many = vec![0.0f64; 1 + 3 * (MAX_FIELD_PINS + 1) + GALLERY_TAIL];
    too_many[0] = (MAX_FIELD_PINS + 1) as f64;
    assert!(filter_from_kind_params("field-blur", &too_many).is_none());
}

#[test]
fn iris_blur_defaults_and_accepts_a_variable_pin_list() {
    let iris = |params: &[f64]| match filter_from_kind_params("iris-blur", params) {
        Some(Filter::IrisBlur { pins, bokeh, noise }) => Some((pins, bokeh, noise)),
        Some(other) => panic!("iris-blur mapped to {other:?}"),
        None => None,
    };
    let (pins, bokeh, noise) = iris(&[]).unwrap();
    assert_eq!(pins, vec![IrisPin::default()]);
    assert_eq!(bokeh, BokehParams::default());
    assert_eq!(noise, BlurNoise::default());
    let (pins, bokeh, _) = iris(&vec![0.0; slots("iris-blur")]).unwrap();
    assert_eq!(
        pins,
        vec![IrisPin::default()],
        "the canonical list is one default pin"
    );
    assert!(!bokeh.enabled);

    // Two pins, then the tail.
    let mut two = vec![2.0];
    two.extend([0.3, 0.4, 0.2, 0.1, 30.0, 60.0, 0.5, 12.0]);
    two.extend([0.8, 0.7, 0.1, 0.1, 0.0, 0.0, 0.3, 40.0]);
    two.extend([1.0, 30.0, 50.0, 200.0, 40.0]);
    two.extend([1.0, 20.0, 40.0, 30.0, 25.0, 10.0, 2.0, 7.0]);
    assert_eq!(two.len(), 1 + 16 + GALLERY_TAIL);
    let (pins, bokeh, noise) = iris(&two).unwrap();
    assert_eq!(
        pins,
        vec![
            IrisPin {
                x: 0.3,
                y: 0.4,
                radius_x: 0.2,
                radius_y: 0.1,
                angle: 30.0,
                squareness: 60.0,
                feather: 0.5,
                blur: 12.0,
            },
            IrisPin {
                x: 0.8,
                y: 0.7,
                radius_x: 0.1,
                radius_y: 0.1,
                angle: 0.0,
                squareness: 0.0,
                feather: 0.3,
                blur: 40.0,
            },
        ]
    );
    assert_eq!(bokeh.light_range, (40, 200), "a reversed range is ordered");
    assert_eq!(noise.kind, BlurNoiseKind::Grain);
    assert_eq!(noise.seed, 7);

    // A Field Blur stride, a short list, and more pins than the cap are
    // refused.
    let mut field_stride = vec![1.0, 0.5, 0.5, 10.0];
    field_stride.extend([0.0; GALLERY_TAIL]);
    assert!(iris(&field_stride).is_none());
    assert!(iris(&two[..two.len() - 1]).is_none());
    let mut too_many = vec![0.0f64; 1 + 8 * (MAX_FIELD_PINS + 1) + GALLERY_TAIL];
    too_many[0] = (MAX_FIELD_PINS + 1) as f64;
    assert!(iris(&too_many).is_none());
}

#[test]
fn tilt_shift_defaults_and_accepts_a_variable_pin_list() {
    let tilt = |params: &[f64]| match filter_from_kind_params("tilt-shift", params) {
        Some(Filter::TiltShift { pins, bokeh, noise }) => Some((pins, bokeh, noise)),
        Some(other) => panic!("tilt-shift mapped to {other:?}"),
        None => None,
    };
    let (pins, bokeh, noise) = tilt(&[]).unwrap();
    assert_eq!(pins, vec![TiltPin::default()]);
    assert_eq!(bokeh, BokehParams::default());
    assert_eq!(noise, BlurNoise::default());
    let (pins, _, _) = tilt(&vec![0.0; slots("tilt-shift")]).unwrap();
    assert_eq!(
        pins,
        vec![TiltPin::default()],
        "the canonical list is one default band"
    );

    // Two bands, then the tail.
    let mut two = vec![2.0];
    two.extend([0.5, 0.4, 15.0, 0.1, 0.05, 0.2, 0.3, 40.0, 1.0, 20.0]);
    two.extend([0.2, 0.8, -30.0, 0.0, 0.0, 0.1, 0.1, -60.0, 0.0, 8.0]);
    two.extend([1.0, 30.0, 50.0, 40.0, 200.0]);
    two.extend([1.0, 20.0, 40.0, 30.0, 25.0, 10.0, 1.0, 9.0]);
    assert_eq!(two.len(), 1 + 20 + GALLERY_TAIL);
    let (pins, bokeh, noise) = tilt(&two).unwrap();
    assert_eq!(
        pins,
        vec![
            TiltPin {
                x: 0.5,
                y: 0.4,
                angle: 15.0,
                focus_above: 0.1,
                focus_below: 0.05,
                fade_above: 0.2,
                fade_below: 0.3,
                distortion: 40.0,
                symmetric: true,
                blur: 20.0,
            },
            TiltPin {
                x: 0.2,
                y: 0.8,
                angle: -30.0,
                focus_above: 0.0,
                focus_below: 0.0,
                fade_above: 0.1,
                fade_below: 0.1,
                distortion: -60.0,
                symmetric: false,
                blur: 8.0,
            },
        ]
    );
    assert!(bokeh.enabled);
    assert_eq!(noise.kind, BlurNoiseKind::Uniform);
    assert_eq!(noise.seed, 9);

    // An Iris stride, a short list, and more bands than the cap are refused.
    let mut iris_stride = vec![1.0];
    iris_stride.extend([0.5; 8]);
    iris_stride.extend([0.0; GALLERY_TAIL]);
    assert!(tilt(&iris_stride).is_none());
    assert!(tilt(&two[..two.len() - 1]).is_none());
    let mut too_many = vec![0.0f64; 1 + 10 * (MAX_FIELD_PINS + 1) + GALLERY_TAIL];
    too_many[0] = (MAX_FIELD_PINS + 1) as f64;
    assert!(tilt(&too_many).is_none());
}

#[test]
fn blur_gallery_combines_each_effects_records() {
    let gallery = |params: &[f64]| match filter_from_kind_params("blur-gallery", params) {
        Some(Filter::BlurGallery {
            field,
            iris,
            tilt,
            path,
            motion,
            spin,
            bokeh,
            noise,
            ..
        }) => {
            assert!(path.is_empty(), "these lists carry no paths");
            assert!(spin.is_empty(), "these lists carry no spins");
            assert_eq!(motion, PathMotion::default());
            Some((field, iris, tilt, bokeh, noise))
        }
        Some(other) => panic!("blur-gallery mapped to {other:?}"),
        None => None,
    };
    let default_field = vec![BlurPin {
        x: 0.5,
        y: 0.5,
        blur: 0.0,
    }];
    let (field, iris, tilt, bokeh, _) = gallery(&[]).unwrap();
    assert_eq!(
        (field, iris.len(), tilt.len()),
        (default_field.clone(), 0, 0)
    );
    assert_eq!(bokeh, BokehParams::default());
    let (field, iris, tilt, _, _) = gallery(&vec![0.0; slots("blur-gallery")]).unwrap();
    assert_eq!((field, iris.len(), tilt.len()), (default_field, 0, 0));

    // No Field pins, one iris, two bands, then the tail.
    let mut list = vec![0.0, 1.0];
    list.extend([0.3, 0.4, 0.2, 0.1, 30.0, 60.0, 0.5, 12.0]);
    list.push(2.0);
    list.extend([0.5, 0.4, 15.0, 0.1, 0.05, 0.2, 0.3, 40.0, 1.0, 20.0]);
    list.extend([0.2, 0.8, -30.0, 0.0, 0.0, 0.1, 0.1, -60.0, 0.0, 8.0]);
    list.push(0.0); // no paths
    list.push(0.0); // no spins
    list.extend([50.0, 0.0, 1.0, 0.0, 0.0, 4.0]);
    list.push(1.0); // flash duration
    list.extend([1.0, 30.0, 50.0, 40.0, 200.0]);
    list.extend([1.0, 20.0, 40.0, 30.0, 25.0, 10.0, 2.0, 7.0]);
    let (field, iris, tilt, bokeh, noise) = gallery(&list).unwrap();
    assert!(field.is_empty());
    assert_eq!(iris.len(), 1);
    assert_eq!(iris[0].angle, 30.0);
    assert_eq!(tilt.len(), 2);
    assert!(tilt[0].symmetric && !tilt[1].symmetric);
    assert_eq!(tilt[1].distortion, -60.0);
    assert!(bokeh.enabled);
    assert_eq!(noise.kind, BlurNoiseKind::Grain);

    // A short list, a fractional or over-cap count are refused.
    assert!(gallery(&list[..list.len() - 1]).is_none());
    let mut fractional = list.clone();
    fractional[1] = 1.5;
    assert!(gallery(&fractional).is_none());
    let mut too_many = vec![(MAX_FIELD_PINS + 1) as f64];
    too_many.extend(vec![0.5; 3 * (MAX_FIELD_PINS + 1)]);
    too_many.extend([0.0, 0.0, 0.0]);
    too_many.extend([50.0, 0.0, 1.0, 0.0, 0.0, 4.0]);
    too_many.extend([0.0; GALLERY_TAIL]);
    assert!(gallery(&too_many).is_none());
}

/// The motion section and tail after the path records.
fn path_tail(list: &mut Vec<f64>) {
    list.extend([120.0, 30.0, 0.0, 1.0, 40.0, 6.0]);
    list.extend([1.0, 30.0, 50.0, 40.0, 200.0]);
    list.extend([1.0, 20.0, 40.0, 30.0, 25.0, 10.0, 1.0, 9.0]);
}

#[test]
fn path_blur_defaults_and_accepts_variable_paths() {
    let path_blur = |params: &[f64]| match filter_from_kind_params("path-blur", params) {
        Some(Filter::PathBlur {
            paths,
            motion,
            noise,
        }) => Some((paths, motion, noise)),
        Some(other) => panic!("path-blur mapped to {other:?}"),
        None => None,
    };
    let default_path = BlurPath {
        points: vec![(0.5, 0.5), (0.58, 0.5)],
        start_speed: 33.0,
        end_speed: 33.0,
    };
    let (paths, motion, noise) = path_blur(&[]).unwrap();
    assert_eq!(paths, vec![default_path.clone()]);
    assert_eq!(motion, PathMotion::default());
    assert_eq!(noise, BlurNoise::default());
    let (paths, _, _) = path_blur(&vec![0.0; slots("path-blur")]).unwrap();
    assert_eq!(
        paths,
        vec![default_path],
        "the canonical list is one default path"
    );

    // A straight path and a three-point curve, then the motion and tail.
    let mut two = vec![2.0];
    two.extend([2.0, 0.1, 0.2, 0.3, 0.4, 5.0, 25.0]);
    two.extend([3.0, 0.5, 0.5, 0.6, 0.4, 0.9, 0.5, 40.0, 0.0]);
    path_tail(&mut two);
    let (paths, motion, noise) = path_blur(&two).unwrap();
    assert_eq!(
        paths,
        vec![
            BlurPath {
                points: vec![(0.1, 0.2), (0.3, 0.4)],
                start_speed: 5.0,
                end_speed: 25.0,
            },
            BlurPath {
                points: vec![(0.5, 0.5), (0.6, 0.4), (0.9, 0.5)],
                start_speed: 40.0,
                end_speed: 0.0,
            },
        ]
    );
    assert_eq!(
        motion,
        PathMotion {
            speed: 120.0,
            taper: 30.0,
            centered: false,
            rear_sync: true,
            strobe_strength: 40.0,
            strobe_flashes: 6,
        }
    );
    assert_eq!(noise.kind, BlurNoiseKind::Uniform);
    assert_eq!(noise.seed, 9);

    // A short list, a one-point path, too many points, and a fractional
    // count are refused.
    assert!(path_blur(&two[..two.len() - 1]).is_none());
    let mut lonely = vec![1.0, 1.0, 0.5, 0.5, 10.0, 10.0];
    path_tail(&mut lonely);
    assert!(path_blur(&lonely).is_none());
    let mut crowded = vec![1.0, (MAX_PATH_POINTS + 1) as f64];
    crowded.extend(vec![0.5; 2 * (MAX_PATH_POINTS + 1) + 2]);
    path_tail(&mut crowded);
    assert!(path_blur(&crowded).is_none());
    let mut fractional = two.clone();
    fractional[0] = 1.5;
    assert!(path_blur(&fractional).is_none());
}

#[test]
fn blur_gallery_carries_the_path_section() {
    let mut list = vec![1.0, 0.2, 0.3, 6.0, 0.0, 0.0];
    list.extend([1.0, 2.0, 0.1, 0.2, 0.3, 0.4, 5.0, 25.0]);
    list.push(0.0); // no spins
    path_tail(&mut list);
    list.insert(list.len() - GALLERY_TAIL, 1.0); // flash duration
    match filter_from_kind_params("blur-gallery", &list) {
        Some(Filter::BlurGallery {
            field,
            iris,
            tilt,
            path,
            motion,
            ..
        }) => {
            assert_eq!((field.len(), iris.len(), tilt.len()), (1, 0, 0));
            assert_eq!(path.len(), 1);
            assert_eq!(path[0].end_speed, 25.0);
            assert!(motion.rear_sync && !motion.centered);
        }
        other => panic!("blur-gallery mapped to {other:?}"),
    }
    assert_eq!(slots("blur-gallery"), 62);
    assert_eq!(slots("path-blur"), 27);
}

/// One spin record: `(x, y, radius x, radius y, angle, feather, blur angle,
/// pivot x, pivot y)`.
const SPIN_RECORD: [f64; 9] = [0.3, 0.6, 0.2, 0.1, 25.0, 0.4, 90.0, 0.05, -0.02];

fn spin_record() -> SpinPin {
    SpinPin {
        x: 0.3,
        y: 0.6,
        radius_x: 0.2,
        radius_y: 0.1,
        angle: 25.0,
        feather: 0.4,
        blur_angle: 90.0,
        pivot_x: 0.05,
        pivot_y: -0.02,
    }
}

#[test]
fn spin_blur_defaults_and_accepts_spins() {
    let spin_blur = |params: &[f64]| match filter_from_kind_params("spin-blur", params) {
        Some(Filter::SpinBlur {
            spins,
            strobe,
            noise,
        }) => Some((spins, strobe, noise)),
        Some(other) => panic!("spin-blur mapped to {other:?}"),
        None => None,
    };
    assert_eq!(slots("spin-blur"), 26);
    let (spins, strobe, noise) = spin_blur(&[]).unwrap();
    assert_eq!(spins, vec![SpinPin::default()]);
    assert_eq!(strobe, SpinStrobe::default());
    assert_eq!(noise, BlurNoise::default());
    let (spins, _, _) = spin_blur(&vec![0.0; slots("spin-blur")]).unwrap();
    assert_eq!(spins, vec![SpinPin::default()]);

    // Two spins, a custom strobe, the tail.
    let mut two = vec![2.0];
    two.extend(SPIN_RECORD);
    two.extend([0.8, 0.2, 0.1, 0.1, 0.0, 1.0, 300.0, 0.0, 0.0]);
    two.extend([40.0, 6.0, 12.0]);
    two.extend([1.0, 30.0, 50.0, 40.0, 200.0]);
    two.extend([1.0, 20.0, 40.0, 30.0, 25.0, 10.0, 1.0, 9.0]);
    let (spins, strobe, noise) = spin_blur(&two).unwrap();
    assert_eq!(spins.len(), 2);
    assert_eq!(spins[0], spin_record());
    assert_eq!(spins[1].blur_angle, 300.0);
    assert_eq!(
        strobe,
        SpinStrobe {
            strength: 40.0,
            flashes: 6,
            duration: 12.0,
        }
    );
    assert_eq!(noise.amount, 20.0);

    // A short list and an over-cap count are refused.
    assert!(spin_blur(&two[..two.len() - 1]).is_none());
    let mut crowded = two.clone();
    crowded[0] = (MAX_FIELD_PINS + 1) as f64;
    assert!(spin_blur(&crowded).is_none());
}

#[test]
fn blur_gallery_reads_the_spin_section() {
    // One Field pin, no Iris, Tilt-Shift, or paths, one spin.
    let mut list = vec![1.0, 0.2, 0.3, 6.0, 0.0, 0.0, 0.0, 1.0];
    list.extend(SPIN_RECORD);
    list.extend([50.0, 0.0, 1.0, 0.0, 35.0, 7.0]); // motion
    list.push(20.0); // flash duration
    list.extend([0.0; GALLERY_TAIL]);
    match filter_from_kind_params("blur-gallery", &list) {
        Some(Filter::BlurGallery {
            field,
            path,
            spin,
            spin_strobe,
            ..
        }) => {
            assert_eq!(field.len(), 1);
            assert!(path.is_empty());
            assert_eq!(spin, vec![spin_record()]);
            // The spins share the motion section's strength and flashes.
            assert_eq!(
                spin_strobe,
                SpinStrobe {
                    strength: 35.0,
                    flashes: 7,
                    duration: 20.0,
                }
            );
        }
        other => panic!("blur-gallery mapped to {other:?}"),
    }
    // The all-defaults list needs the spin count 0 too.
    let mut defaults = vec![0.0; slots("blur-gallery")];
    match filter_from_kind_params("blur-gallery", &defaults) {
        Some(Filter::BlurGallery { field, spin, .. }) => {
            assert_eq!(field.len(), 1);
            assert!(spin.is_empty());
        }
        other => panic!("blur-gallery mapped to {other:?}"),
    }
    // With a spin counted it is read in sequence instead, and this list is
    // too long for that.
    defaults[32] = 1.0;
    assert!(filter_from_kind_params("blur-gallery", &defaults).is_none());
}

#[test]
fn picture_frame_defaults_and_overrides_every_slot() {
    let defaults = FrameOptions {
        frame: 34,
        vine: [60, 84, 34],
        margin: 14,
        size: 20,
        arrangement: 1,
        flower: 2,
        flower_colour: [0, 88, 218],
        flower_size: 20,
        leaf: 4,
        leaf_colour: [104, 170, 60],
        leaf_size: 20,
        lines: 15,
        thickness: 29,
        angle: 10,
        fade: 0,
        invert: false,
    };
    assert_eq!(
        filter_from_kind_params("picture-frame", &[]),
        Some(Filter::PictureFrame { options: defaults })
    );

    let slots = [
        6.0, 1.0, 2.0, 3.0, 40.0, 50.0, 9.0, 20.0, 4.0, 5.0, 6.0, 70.0, 12.0, 8.0, 9.0, 10.0, 80.0,
        25.0, 120.0, 300.0, 60.0, 1.0,
    ];
    assert_eq!(
        filter_from_kind_params("picture-frame", &slots),
        Some(Filter::PictureFrame {
            options: FrameOptions {
                frame: 7,
                vine: [1, 2, 3],
                margin: 40,
                size: 50,
                arrangement: 9,
                flower: 20,
                flower_colour: [4, 5, 6],
                flower_size: 70,
                leaf: 12,
                leaf_colour: [8, 9, 10],
                leaf_size: 80,
                lines: 25,
                thickness: 120,
                angle: 300,
                fade: 60,
                invert: true,
            }
        })
    );
}
