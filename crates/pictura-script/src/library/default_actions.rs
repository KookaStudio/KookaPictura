//! The project-authored compiled-in default actions: Vignette, Frame Channel,
//! Wood Frame, Cast Shadow, Water Reflection, Custom RGB to Grayscale, Molten
//! Lead, Sepia Toning, Quadrant Colors, Save as Photoshop PDF, Gradient Map,
//! and the four single-step utility actions.

use super::*;

pub(super) fn default_actions() -> Vec<Action> {
    vec![
        vignette_selection_action(),
        frame_channel_action(),
        wood_frame_action(),
        cast_shadow_action(),
        water_reflection_action(),
        custom_rgb_to_grayscale_action(),
        molten_lead_action(),
        sepia_toning_action(),
        quadrant_colors_action(),
        save_as_photoshop_pdf_action(),
        gradient_map_action(),
        default_action(
            "Duplicate Layer",
            ActionColor::RED,
            ActionStep::command("layer.duplicate.layer", CommandParams::new()),
        ),
        default_action(
            "Flatten Image",
            ActionColor::ORANGE,
            ActionStep::command("layer.flatten.image", CommandParams::new()),
        ),
        default_action(
            "Grayscale",
            ActionColor::YELLOW,
            ActionStep::command(
                "image.mode.grayscale",
                CommandParams::new().with("mode", "grayscale"),
            ),
        ),
        default_action(
            "Resize to 1000 px",
            ActionColor::GREEN,
            ActionStep::command(
                "image.image.size",
                CommandParams::new()
                    .with("width", 1000)
                    .with("constrainProportions", true)
                    .with("resample", "bicubic"),
            ),
        ),
    ]
}

fn default_action(name: &str, color: ActionColor, step: ActionStep) -> Action {
    Action {
        name: name.into(),
        function_key: crate::action::FunctionKey::NONE,
        color,
        expanded: true,
        steps: vec![step],
        raw_name: None,
    }
}

fn frame_channel_action() -> Action {
    let select_channel = |name: &str| {
        named_step(
            &format!("Select channel \u{201C}{name}\u{201D}"),
            "panel.channels.select",
            CommandParams::new().with("channel", name),
        )
    };
    let transform = |x: i32, y: i32| {
        named_step(
            "Transform current layer",
            "edit.transform.translate",
            CommandParams::new()
                .with("x", x)
                .with("y", y)
                .with("relative", true),
        )
    };
    let add_channel = |name: &str| {
        named_step(
            &format!("Add channel \u{201C}{name}\u{201D}"),
            "select.addChannel",
            CommandParams::new()
                .with("channel", name)
                .with("to", "selection"),
        )
    };
    let mut stop = ActionStep::new(StepKind::Stop {
        message: "Image size must be a minimum of 100 pixels wide and tall.".into(),
        allow_continue: true,
    });
    stop.display_name = "Stop".into();
    Action {
        name: "Frame Channel - 50 pixel".into(),
        function_key: crate::action::FunctionKey::NONE,
        color: ActionColor::VIOLET,
        expanded: true,
        steps: vec![
            named_step(
                "Make snapshot",
                "panel.history.newSnapshot",
                CommandParams::new()
                    .with("from", "currentHistoryState")
                    .with("using", "fullDocument"),
            ),
            stop,
            named_step(
                "Convert Mode",
                "image.mode.rgb.color",
                CommandParams::new().with("mode", "rgb"),
            ),
            named_step(
                "Reset Swatches",
                "panel.swatches.reset",
                CommandParams::new(),
            ),
            named_step(
                "Set Selection",
                "select.set",
                CommandParams::new().with("to", "all"),
            ),
            named_step(
                "Duplicate Selection",
                "select.duplicateSelection",
                CommandParams::new().with("name", "photo edge"),
            ),
            named_step(
                "Canvas Size",
                "image.canvas.size",
                CommandParams::new()
                    .with("widthPercent", 200)
                    .with("heightPercent", 200)
                    .with("horizontal", "center")
                    .with("vertical", "center")
                    .with("color", 0x00FF_FFFF),
            ),
            select_channel("photo edge"),
            named_step(
                "Duplicate current channel",
                "panel.channels.duplicate",
                CommandParams::new().with("name", "new edge 1"),
            ),
            transform(50, 50),
            select_channel("photo edge"),
            named_step(
                "Duplicate current channel",
                "panel.channels.duplicate",
                CommandParams::new().with("name", "new edge 2"),
            ),
            transform(-50, -50),
            select_channel("photo edge"),
            named_step(
                "Duplicate current channel",
                "panel.channels.duplicate",
                CommandParams::new().with("name", "new edge 3"),
            ),
            transform(-50, 50),
            select_channel("photo edge"),
            named_step(
                "Duplicate current channel",
                "panel.channels.duplicate",
                CommandParams::new().with("name", "new edge 4"),
            ),
            transform(50, -50),
            named_step(
                "Make",
                "panel.channels.new",
                CommandParams::new()
                    .with("new", "channel")
                    .with("name", "Frame Edge")
                    .with("colorIndicates", "maskedAreas")
                    .with("color", "rgb")
                    .with("red", 255)
                    .with("green", 0)
                    .with("blue", 0)
                    .with("opacity", 50),
            ),
            named_step(
                "Set Selection",
                "select.set",
                CommandParams::new()
                    .with("to", "channel")
                    .with("channel", "new edge 4"),
            ),
            add_channel("new edge 3"),
            add_channel("new edge 2"),
            add_channel("new edge 1"),
            named_step(
                "Subtract channel \u{201C}photo edge\u{201D}",
                "select.subtractChannel",
                CommandParams::new()
                    .with("channel", "photo edge")
                    .with("from", "selection"),
            ),
            named_step(
                "Fill",
                "edit.fill",
                CommandParams::new()
                    .with("contents", "white")
                    .with("opacity", 100)
                    .with("mode", "normal"),
            ),
            named_step(
                "Select RGB channel",
                "panel.channels.select",
                CommandParams::new().with("channel", "rgb"),
            ),
        ],
        raw_name: None,
    }
}

fn wood_frame_action() -> Action {
    let mut play = ActionStep::new(StepKind::Play {
        action: "Frame Channel - 50 pixel".into(),
    });
    play.display_name = "Play action \u{201C}Frame Channel - 50 pixel\u{201D} of set \u{201C}Default Actions\u{201D}".into();
    let delete_channel = |name: &str| {
        named_step(
            &format!("Delete channel \u{201C}{name}\u{201D}"),
            "panel.channels.delete",
            CommandParams::new().with("channel", name),
        )
    };
    Action {
        name: "Wood Frame - 50 pixel".into(),
        function_key: crate::action::FunctionKey::NONE,
        color: ActionColor::GRAY,
        expanded: true,
        steps: vec![
            play,
            named_step(
                "Make layer",
                "layer.new.layer",
                CommandParams::new()
                    .with("using", "layer")
                    .with("name", "Frame"),
            ),
            named_step(
                "Set Foreground Color",
                "panel.color.foreground",
                CommandParams::new()
                    .with("space", "cmyk")
                    .with("cyan", 18.82)
                    .with("magenta", 27.84)
                    .with("yellow", 37.65)
                    .with("black", 31.369),
            ),
            named_step(
                "Fill",
                "edit.fill",
                CommandParams::new()
                    .with("contents", "foreground")
                    .with("opacity", 100)
                    .with("mode", "normal"),
            ),
            named_step(
                "Add Noise",
                "filter.noise.add.noise",
                CommandParams::new()
                    .with("kind", "add-noise")
                    .with("params", serde_json::json!([30, 1, 1, 1]))
                    .with("amount", 30)
                    .with("distribution", "gaussian")
                    .with("monochromatic", true),
            ),
            named_step(
                "Motion Blur",
                "filter.blur.motion.blur",
                CommandParams::new()
                    .with("kind", "motion-blur")
                    .with("params", serde_json::json!([0, 10]))
                    .with("angle", 0)
                    .with("distance", 10),
            ),
            named_step(
                "Set Layer Styles of current layer",
                "layer.style.set",
                CommandParams::new()
                    .with("to", "layerStyles")
                    .with("globalAngle", -55)
                    .with("bevel", true)
                    .with("bevelHighlightOpacity", 55)
                    .with("bevelShadowOpacity", 40)
                    .with("bevelStyle", "innerBevel")
                    .with("bevelDepth", 15)
                    .with("bevelSize", 8),
            ),
            named_step(
                "Set Selection",
                "select.set",
                CommandParams::new()
                    .with("to", "channel")
                    .with("channel", "photo edge"),
            ),
            named_step(
                "Select forward layer",
                "layer.select.forward",
                CommandParams::new(),
            ),
            named_step(
                "Fill",
                "edit.fill",
                CommandParams::new()
                    .with("contents", "gray")
                    .with("opacity", 1)
                    .with("mode", "normal"),
            ),
            named_step(
                "Layer Via Copy",
                "layer.new.layerViaCopy",
                CommandParams::new(),
            ),
            named_step(
                "Set Layer Styles of current layer",
                "layer.style.set",
                CommandParams::new()
                    .with("to", "layerStyles")
                    .with("innerShadow", true)
                    .with("innerShadowDistance", 10)
                    .with("innerShadowSize", 40),
            ),
            named_step(
                "Set Selection",
                "select.set",
                CommandParams::new()
                    .with("to", "channel")
                    .with("channel", "Frame Edge"),
            ),
            named_step(
                "Add channel \u{201C}photo edge\u{201D}",
                "select.addChannel",
                CommandParams::new()
                    .with("channel", "photo edge")
                    .with("to", "selection"),
            ),
            named_step("Crop", "image.crop", CommandParams::new()),
            delete_channel("Frame Edge"),
            delete_channel("new edge 4"),
            delete_channel("new edge 3"),
            delete_channel("new edge 2"),
            delete_channel("new edge 1"),
            delete_channel("photo edge"),
            named_step(
                "Set Selection",
                "select.set",
                CommandParams::new().with("to", "none"),
            ),
        ],
        raw_name: None,
    }
}

fn cast_shadow_action() -> Action {
    Action {
        name: "Cast Shadow (type)".into(),
        function_key: crate::action::FunctionKey::NONE,
        color: ActionColor::NONE,
        expanded: true,
        steps: vec![
            named_step(
                "Make snapshot",
                "panel.history.newSnapshot",
                CommandParams::new()
                    .with("from", "currentHistoryState")
                    .with("using", "fullDocument"),
            ),
            named_step(
                "Convert Mode",
                "image.mode.rgb.color",
                CommandParams::new().with("mode", "rgb"),
            ),
            named_step(
                "Rasterize Type Layer",
                "type.rasterize.type.layer",
                CommandParams::new(),
            ),
            named_step(
                "Duplicate current layer",
                "layer.duplicate.layer",
                CommandParams::new().with("name", "Shadow"),
            ),
            named_step(
                "Transform current layer",
                "edit.transform.current",
                CommandParams::new()
                    .with("center", "side")
                    .with("translateInchesX", 0)
                    .with("translateInchesY", 0)
                    .with("heightPercent", -55.1)
                    .with("distortX", 0)
                    .with("distortY", 0.3),
            ),
            named_step(
                "Fill",
                "edit.fill",
                CommandParams::new()
                    .with("contents", "gray")
                    .with("opacity", 100)
                    .with("mode", "normal")
                    .with("preserveTransparency", true),
            ),
            // ponytail: the engine maps Gaussian radius to σ = radius/3; 8.4
            // replays Photoshop's Radius 2.8 softness while the row keeps 2.8.
            named_step(
                "Gaussian Blur",
                "filter.blur.gaussian.blur",
                CommandParams::new()
                    .with("kind", "gaussian-blur")
                    .with("params", serde_json::json!([8.4]))
                    .with("radius", 2.8),
            ),
            named_step(
                "Set current layer",
                "layer.blend.mode",
                CommandParams::new()
                    .with("to", "layer")
                    .with("blend", "mul "),
            ),
            named_step(
                "Set current layer",
                "layer.opacity",
                CommandParams::new()
                    .with("to", "layer")
                    .with("opacity", 191),
            ),
        ],
        raw_name: None,
    }
}

fn water_reflection_action() -> Action {
    Action {
        name: "Water Reflection (type)".into(),
        function_key: crate::action::FunctionKey::NONE,
        color: ActionColor::BLUE,
        expanded: true,
        steps: vec![
            named_step(
                "Make snapshot",
                "panel.history.newSnapshot",
                CommandParams::new()
                    .with("from", "currentHistoryState")
                    .with("using", "fullDocument"),
            ),
            named_step(
                "Convert Mode",
                "image.mode.rgb.color",
                CommandParams::new()
                    .with("mode", "rgb")
                    .with("rasterizeTypeLayer", true),
            ),
            named_step(
                "Duplicate current layer",
                "layer.duplicate.layer",
                CommandParams::new().with("name", "reflection"),
            ),
            named_step(
                "Transform current layer",
                "edit.transform.current",
                CommandParams::new()
                    .with("center", "side")
                    .with("translateInchesX", 0)
                    .with("translateInchesY", 0)
                    .with("heightPercent", -59.1)
                    .with("distortX", 0)
                    .with("distortY", 0.2),
            ),
            named_step(
                "Ripple",
                "filter.distort.ripple",
                CommandParams::new()
                    .with("kind", "ripple")
                    .with("params", serde_json::json!([351, 0]))
                    .with("amount", 351)
                    .with("size", "Small"),
            ),
            named_step(
                "Motion Blur",
                "filter.blur.motion.blur",
                CommandParams::new()
                    .with("kind", "motion-blur")
                    .with("params", serde_json::json!([0, 15]))
                    .with("angle", 0)
                    .with("distance", 15),
            ),
            named_step(
                "Hue/Saturation",
                "image.adjustments.huesaturation",
                CommandParams::new()
                    .with("colorize", false)
                    .with("adjustmentList", "hue/saturation adjustment list")
                    .with("adjustmentItem", "hue/saturation adjustment")
                    .with("hue", 0)
                    .with("saturation", -20)
                    .with("lightness", 0),
            ),
            named_step(
                "Set current layer",
                "layer.opacity",
                CommandParams::new()
                    .with("to", "layer")
                    .with("opacity", 166),
            ),
        ],
        raw_name: None,
    }
}

fn custom_rgb_to_grayscale_action() -> Action {
    Action {
        name: "Custom RGB to Grayscale".into(),
        function_key: crate::action::FunctionKey::NONE,
        color: ActionColor::GRAY,
        expanded: true,
        steps: vec![
            named_step(
                "Make snapshot",
                "panel.history.newSnapshot",
                CommandParams::new()
                    .with("from", "currentHistoryState")
                    .with("using", "fullDocument"),
            ),
            named_step(
                "Channel Mixer",
                "image.adjustments.channel.mixer",
                CommandParams::new()
                    .with("monochrome", true)
                    .with("output", "black")
                    .with("red", 24)
                    .with("green", 68)
                    .with("blue", 8),
            ),
            named_step(
                "Convert Mode",
                "image.mode.grayscale",
                CommandParams::new().with("mode", "grayscale"),
            ),
        ],
        raw_name: None,
    }
}

fn molten_lead_action() -> Action {
    Action {
        name: "Molten Lead".into(),
        function_key: crate::action::FunctionKey::NONE,
        color: ActionColor::ORANGE,
        expanded: true,
        steps: vec![
            named_step(
                "Make snapshot",
                "panel.history.newSnapshot",
                CommandParams::new()
                    .with("from", "currentHistoryState")
                    .with("using", "fullDocument"),
            ),
            named_step(
                "Convert Mode",
                "image.mode.rgb.color",
                CommandParams::new().with("mode", "rgb"),
            ),
            named_step(
                "Reset Swatches",
                "panel.swatches.reset",
                CommandParams::new(),
            ),
            named_step("Make layer", "layer.new.layer", CommandParams::new()),
            named_step(
                "Fill",
                "edit.fill",
                CommandParams::new()
                    .with("contents", "gray")
                    .with("opacity", 100)
                    .with("mode", "normal"),
            ),
            named_step(
                "Clouds",
                "filter.render.clouds",
                CommandParams::new()
                    .with("kind", "clouds")
                    .with("params", serde_json::json!([0, 0, 0, 255, 255, 255, 0, 1])),
            ),
            named_step(
                "Find Edges",
                "filter.stylize.find.edges",
                CommandParams::new()
                    .with("kind", "find-edges")
                    .with("params", serde_json::json!([])),
            ),
            named_step(
                "Levels",
                "image.adjustments.levels",
                CommandParams::new()
                    .with("adjustmentList", "levels adjustment list")
                    .with("adjustmentItem", "levels adjustment")
                    .with("channel", "composite")
                    .with("inputBlack", 223)
                    .with("inputWhite", 255),
            ),
            named_step(
                "Curves",
                "image.adjustments.curves",
                CommandParams::new()
                    .with("adjustmentList", "curves adjustment list")
                    .with("adjustmentItem", "curves adjustment")
                    .with("channel", "composite")
                    .with("curve", "point list")
                    .with("points", "0,0 173,233 255,255"),
            ),
            named_step("Invert", "image.adjustments.invert", CommandParams::new()),
            named_step(
                "Plaster",
                "filter.sketch.plaster",
                CommandParams::new()
                    .with("kind", "plaster")
                    .with(
                        "params",
                        serde_json::json!([8, 8, 2, 0, 0, 0, 255, 255, 255]),
                    )
                    .with("imageBalance", 8)
                    .with("smoothness", 8)
                    .with("lightDirection", "Left"),
            ),
            named_step(
                "Unsharp Mask",
                "filter.sharpen.unsharp.mask",
                CommandParams::new()
                    .with("kind", "unsharp-mask")
                    .with("params", serde_json::json!([450, 1, 21]))
                    .with("radius", 1)
                    .with("amount", 450)
                    .with("threshold", 21),
            ),
        ],
        raw_name: None,
    }
}

fn sepia_toning_action() -> Action {
    Action {
        name: "Sepia Toning (layer)".into(),
        function_key: crate::action::FunctionKey::NONE,
        color: ActionColor::YELLOW,
        expanded: true,
        steps: vec![
            named_step(
                "Make snapshot",
                "panel.history.newSnapshot",
                CommandParams::new()
                    .with("from", "currentHistoryState")
                    .with("using", "fullDocument"),
            ),
            named_step("Make layer", "layer.new.layer", CommandParams::new()),
            named_step(
                "Merge Visible",
                "layer.merge.visible",
                CommandParams::new().with("duplicate", true),
            ),
            named_step(
                "Desaturate",
                "image.adjustments.desaturate",
                CommandParams::new(),
            ),
            named_step(
                "Make",
                "layer.new.adjustment",
                CommandParams::new()
                    .with("new", "adjustment layer")
                    .with("clipping", true)
                    .with("kind", "hue-saturation")
                    .with("colorize", true)
                    .with("adjustmentList", "hue/saturation adjustment list")
                    .with("adjustmentItem", "hue/saturation adjustment")
                    .with("hue", 30)
                    .with("saturation", 25)
                    .with("lightness", 0),
            ),
        ],
        raw_name: None,
    }
}

fn quadrant_colors_action() -> Action {
    let rectangle = |top: f64, left: f64, bottom: f64, right: f64| {
        named_step(
            "Set Selection",
            "select.set",
            CommandParams::new()
                .with("to", "rectangle")
                .with("top", top)
                .with("left", left)
                .with("bottom", bottom)
                .with("right", right),
        )
    };
    let color_balance = |midtones: [i64; 3]| {
        named_step(
            "Color Balance",
            "image.adjustments.color.balance",
            CommandParams::new()
                .with("shadowLevels", serde_json::json!([0, 0, 0]))
                .with("midtoneLevels", serde_json::json!(midtones))
                .with("highlightLevels", serde_json::json!([0, 0, 0]))
                .with("preserveLuminosity", true),
        )
    };
    Action {
        name: "Quadrant Colors".into(),
        function_key: crate::action::FunctionKey::NONE,
        color: ActionColor::VIOLET,
        expanded: true,
        steps: vec![
            named_step(
                "Make snapshot",
                "panel.history.newSnapshot",
                CommandParams::new()
                    .with("from", "currentHistoryState")
                    .with("using", "fullDocument"),
            ),
            named_step(
                "Convert Mode",
                "image.mode.rgb.color",
                CommandParams::new().with("mode", "rgb"),
            ),
            named_step(
                "Duplicate current layer",
                "layer.duplicate.layer",
                CommandParams::new(),
            ),
            named_step(
                "Desaturate",
                "image.adjustments.desaturate",
                CommandParams::new(),
            ),
            named_step(
                "Levels",
                "image.adjustments.levels",
                CommandParams::new()
                    .with("adjustmentList", "levels adjustment list")
                    .with("adjustmentItem", "levels adjustment")
                    .with("channel", "composite")
                    .with("gamma", 1.1),
            ),
            named_step(
                "Curves",
                "image.adjustments.curves",
                CommandParams::new()
                    .with("adjustmentList", "curves adjustment list")
                    .with("adjustmentItem", "curves adjustment")
                    .with("channel", "composite")
                    .with("curve", "point list")
                    .with("points", "0,0 37,30 223,230 255,255"),
            ),
            rectangle(0.0, 0.0, 50.2, 50.1),
            color_balance([35, -35, -35]),
            rectangle(0.0, 50.1, 50.2, 100.0),
            color_balance([-30, 20, -30]),
            rectangle(50.2, 0.0, 100.0, 50.1),
            color_balance([-35, 0, 20]),
            rectangle(50.2, 50.1, 100.0, 100.0),
            color_balance([3, 0, -65]),
            named_step(
                "Set Selection",
                "select.set",
                CommandParams::new().with("to", "none"),
            ),
        ],
        raw_name: None,
    }
}

fn save_as_photoshop_pdf_action() -> Action {
    let mut save = named_step(
        "Save",
        "file.saveAs",
        CommandParams::new()
            .with("as", "Photoshop PDF")
            .with("preset", "High Quality Print")
            .with(
                "description",
                "Use these settings to create PDF documents for quality printing.",
            )
            .with("downsamplePpi", 300)
            .with("downsampleAbovePpi", 450)
            .with("compression", 7)
            .with("registryName", "")
            .with("lowerCase", true),
    );
    save.dialog_options = DialogOptions::REQUIRED;
    Action {
        name: "Save as Photoshop PDF".into(),
        function_key: crate::action::FunctionKey::NONE,
        color: ActionColor::GREEN,
        expanded: true,
        steps: vec![save],
        raw_name: None,
    }
}

fn gradient_map_action() -> Action {
    Action {
        name: "Gradient Map".into(),
        function_key: crate::action::FunctionKey::NONE,
        color: ActionColor::BLUE,
        expanded: true,
        steps: vec![
            named_step(
                "Make snapshot",
                "panel.history.newSnapshot",
                CommandParams::new()
                    .with("from", "currentHistoryState")
                    .with("using", "fullDocument"),
            ),
            named_step(
                "Convert Mode",
                "image.mode.rgb.color",
                CommandParams::new().with("mode", "rgb"),
            ),
            named_step(
                "Make adjustment layer",
                "layer.new.adjustment",
                CommandParams::new()
                    .with("using", "adjustment layer")
                    .with("opacity", 179)
                    .with("kind", "gradient-map")
                    .with("with", "gradient")
                    .with("gradientName", "Blue, Red, Yellow")
                    .with("form", "custom stops")
                    .with("interpolation", 4096)
                    .with("colors", "color stop list")
                    .with("stops", "0:0700b2 2048:ff0000 4096:fffc00")
                    .with("transparency", "transparency stop list")
                    .with("opacityStops", "0:100 4096:100"),
            ),
            named_step(
                "Set current layer",
                "layer.blend.mode",
                CommandParams::new()
                    .with("to", "layer")
                    .with("blend", "over"),
            ),
        ],
        raw_name: None,
    }
}

fn vignette_selection_action() -> Action {
    Action {
        name: "Vignette (selection)".into(),
        function_key: crate::action::FunctionKey::NONE,
        color: ActionColor::BLUE,
        expanded: true,
        steps: vec![
            named_step(
                "Make snapshot",
                "panel.history.newSnapshot",
                CommandParams::new()
                    .with("from", "currentHistoryState")
                    .with("using", "fullDocument"),
            ),
            named_step(
                "Feather",
                "select.modify.feather",
                CommandParams::new().with("radius", 5),
            ),
            named_step(
                "Layer Via Copy",
                "layer.new.layerViaCopy",
                CommandParams::new(),
            ),
            named_step(
                "Show current layer",
                "layer.show.layers",
                CommandParams::new().with("toggleOthers", true),
            ),
            named_step("Make layer", "layer.new.layer", CommandParams::new()),
            named_step(
                "Fill",
                "edit.fill",
                CommandParams::new()
                    .with("contents", "white")
                    .with("opacity", 100)
                    .with("mode", "normal")
                    .with("wholeLayer", true),
            ),
            named_step(
                "Move current layer",
                "layer.arrange.backward",
                CommandParams::new().with("to", "previousLayer"),
            ),
        ],
        raw_name: None,
    }
}

fn named_step(display_name: &str, command: &str, params: CommandParams) -> ActionStep {
    let mut step = ActionStep::command(command, params);
    step.display_name = display_name.into();
    step
}
