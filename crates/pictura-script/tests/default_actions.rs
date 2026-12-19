//! Default Actions structure and upgrade tests for Frame Channel, Wood Frame,
//! Cast Shadow, Water Reflection, Custom RGB to Grayscale, Molten Lead,
//! Sepia Toning, Quadrant Colors, Save as Photoshop PDF, and Gradient Map.

use pictura_script::{command::CommandParams, ActionLibrary, ActionSet, DialogOptions, StepKind};

fn library(set: ActionSet) -> ActionLibrary {
    ActionLibrary::from_sets(vec![set])
}

#[test]
fn upgrade_default_actions_adds_missing_frame_channel_after_vignette() {
    let mut set = ActionLibrary::default_set();
    set.actions.remove(1);
    let mut library = library(set);
    assert!(library.upgrade_default_actions(3));
    let names: Vec<&str> = library.sets()[0]
        .actions
        .iter()
        .map(|action| action.name.as_str())
        .collect();
    assert_eq!(names[0], "Vignette (selection)");
    assert_eq!(names[1], "Frame Channel - 50 pixel");
    assert_eq!(names[2], "Wood Frame - 50 pixel");
    assert_eq!(names[7], "Sepia Toning (layer)");
    assert_eq!(names[8], "Quadrant Colors");
    assert_eq!(names[9], "Save as Photoshop PDF");
    assert_eq!(names[10], "Gradient Map");
    assert_eq!(names[11], "Duplicate Layer");
    assert_eq!(names.len(), 15);
    assert!(!library.upgrade_default_actions(4));
}

#[test]
fn upgrade_default_actions_updates_vignette_fill_scope() {
    let mut set = ActionLibrary::default_set();
    let fill = &mut set.actions[0].steps[5];
    let old = CommandParams::from_json(r#"{"contents":"white","opacity":100,"mode":"normal"}"#)
        .expect("old fill params");
    assert!(fill.set_params(old));
    let mut library = library(set);
    assert!(library.upgrade_default_actions(1));
    let StepKind::Command { params, .. } = library.sets()[0].actions[0].steps[5].kind() else {
        panic!("fill step");
    };
    assert_eq!(
        params
            .get("wholeLayer")
            .and_then(serde_json::Value::as_bool),
        Some(true)
    );
    assert!(!library.upgrade_default_actions(2));
}

#[test]
fn upgrade_default_actions_clears_vignette_dialog_replay() {
    let mut set = ActionLibrary::default_set();
    for step in &mut set.actions[0].steps {
        step.flags.with_dialog = true;
    }
    let mut library = library(set);
    assert!(library.upgrade_default_actions(2));
    for step in &library.sets()[0].actions[0].steps {
        assert!(
            !step.opens_dialog(),
            "legacy Vignette step kept a modal dialog"
        );
        assert_eq!(step.dialog_options, DialogOptions::OPTIONAL);
    }
    assert!(!library.upgrade_default_actions(3));
}

#[test]
fn ae_frame_channel_default_steps() {
    let set = ActionLibrary::default_set();
    let action = &set.actions[1];
    assert_eq!(action.name, "Frame Channel - 50 pixel");
    assert_eq!(action.steps.len(), 27);
    let expected = [
        ("Make snapshot", "panel.history.newSnapshot"),
        ("Stop", ""),
        ("Convert Mode", "image.mode.rgb.color"),
        ("Reset Swatches", "panel.swatches.reset"),
        ("Set Selection", "select.set"),
        ("Duplicate Selection", "select.duplicateSelection"),
        ("Canvas Size", "image.canvas.size"),
        (
            "Select channel \u{201C}photo edge\u{201D}",
            "panel.channels.select",
        ),
        ("Duplicate current channel", "panel.channels.duplicate"),
        ("Transform current layer", "edit.transform.translate"),
        (
            "Select channel \u{201C}photo edge\u{201D}",
            "panel.channels.select",
        ),
        ("Duplicate current channel", "panel.channels.duplicate"),
        ("Transform current layer", "edit.transform.translate"),
        (
            "Select channel \u{201C}photo edge\u{201D}",
            "panel.channels.select",
        ),
        ("Duplicate current channel", "panel.channels.duplicate"),
        ("Transform current layer", "edit.transform.translate"),
        (
            "Select channel \u{201C}photo edge\u{201D}",
            "panel.channels.select",
        ),
        ("Duplicate current channel", "panel.channels.duplicate"),
        ("Transform current layer", "edit.transform.translate"),
        ("Make", "panel.channels.new"),
        ("Set Selection", "select.set"),
        (
            "Add channel \u{201C}new edge 3\u{201D}",
            "select.addChannel",
        ),
        (
            "Add channel \u{201C}new edge 2\u{201D}",
            "select.addChannel",
        ),
        (
            "Add channel \u{201C}new edge 1\u{201D}",
            "select.addChannel",
        ),
        (
            "Subtract channel \u{201C}photo edge\u{201D}",
            "select.subtractChannel",
        ),
        ("Fill", "edit.fill"),
        ("Select RGB channel", "panel.channels.select"),
    ];
    for (step, (name, command)) in action.steps.iter().zip(expected) {
        assert_eq!(step.display_name, name);
        assert!(step.flags.enabled);
        assert!(!step.opens_dialog());
        match step.kind() {
            StepKind::Stop {
                message,
                allow_continue,
            } => {
                assert_eq!(command, "");
                assert_eq!(
                    message.as_str(),
                    "Image size must be a minimum of 100 pixels wide and tall."
                );
                assert!(*allow_continue);
            }
            StepKind::Command {
                command: actual, ..
            } => assert_eq!(actual.as_str(), command),
            other => panic!("unexpected step kind: {other:?}"),
        }
    }
    let params = |index: usize| match action.steps[index].kind() {
        StepKind::Command { params, .. } => params,
        _ => panic!("command step"),
    };
    assert_eq!(params(0).get_str("from"), Some("currentHistoryState"));
    assert_eq!(params(0).get_str("using"), Some("fullDocument"));
    assert_eq!(params(2).get_str("mode"), Some("rgb"));
    assert_eq!(params(4).get_str("to"), Some("all"));
    assert_eq!(params(5).get_str("name"), Some("photo edge"));
    assert_eq!(
        params(6)
            .get("widthPercent")
            .and_then(serde_json::Value::as_i64),
        Some(200)
    );
    assert_eq!(params(6).get_str("horizontal"), Some("center"));
    assert_eq!(params(7).get_str("channel"), Some("photo edge"));
    assert_eq!(params(8).get_str("name"), Some("new edge 1"));
    assert_eq!(
        params(9).get("x").and_then(serde_json::Value::as_i64),
        Some(50)
    );
    assert_eq!(
        params(9).get("y").and_then(serde_json::Value::as_i64),
        Some(50)
    );
    assert_eq!(
        params(9)
            .get("relative")
            .and_then(serde_json::Value::as_bool),
        Some(true)
    );
    assert_eq!(params(19).get_str("new"), Some("channel"));
    assert_eq!(params(19).get_str("name"), Some("Frame Edge"));
    assert_eq!(params(19).get_str("colorIndicates"), Some("maskedAreas"));
    assert_eq!(
        params(19).get("red").and_then(serde_json::Value::as_i64),
        Some(255)
    );
    assert_eq!(
        params(19)
            .get("opacity")
            .and_then(serde_json::Value::as_i64),
        Some(50)
    );
    assert_eq!(params(20).get_str("to"), Some("channel"));
    assert_eq!(params(20).get_str("channel"), Some("new edge 4"));
    assert_eq!(params(24).get_str("channel"), Some("photo edge"));
    assert_eq!(params(24).get_str("from"), Some("selection"));
    assert_eq!(params(25).get_str("contents"), Some("white"));
    assert_eq!(
        params(25)
            .get("opacity")
            .and_then(serde_json::Value::as_i64),
        Some(100)
    );
    assert_eq!(params(25).get_str("mode"), Some("normal"));
    assert_eq!(params(26).get_str("channel"), Some("rgb"));
}

#[test]
fn upgrade_default_actions_adds_missing_wood_frame_after_frame_channel() {
    let mut set = ActionLibrary::default_set();
    set.actions.remove(2);
    let mut library = library(set);
    assert!(library.upgrade_default_actions(4));
    let names: Vec<&str> = library.sets()[0]
        .actions
        .iter()
        .map(|action| action.name.as_str())
        .collect();
    assert_eq!(names[0], "Vignette (selection)");
    assert_eq!(names[1], "Frame Channel - 50 pixel");
    assert_eq!(names[2], "Wood Frame - 50 pixel");
    assert_eq!(names[7], "Sepia Toning (layer)");
    assert_eq!(names[8], "Quadrant Colors");
    assert_eq!(names[9], "Save as Photoshop PDF");
    assert_eq!(names[10], "Gradient Map");
    assert_eq!(names[11], "Duplicate Layer");
    assert_eq!(names.len(), 15);
    assert!(!library.upgrade_default_actions(5));
}

#[test]
fn upgrade_default_actions_adds_missing_cast_shadow_after_wood_frame() {
    let mut set = ActionLibrary::default_set();
    set.actions.remove(3);
    let mut library = library(set);
    assert!(library.upgrade_default_actions(5));
    let names: Vec<&str> = library.sets()[0]
        .actions
        .iter()
        .map(|action| action.name.as_str())
        .collect();
    assert_eq!(names[0], "Vignette (selection)");
    assert_eq!(names[1], "Frame Channel - 50 pixel");
    assert_eq!(names[2], "Wood Frame - 50 pixel");
    assert_eq!(names[3], "Cast Shadow (type)");
    assert_eq!(names[4], "Water Reflection (type)");
    assert_eq!(names[5], "Custom RGB to Grayscale");
    assert_eq!(names[6], "Molten Lead");
    assert_eq!(names[7], "Sepia Toning (layer)");
    assert_eq!(names[8], "Quadrant Colors");
    assert_eq!(names[9], "Save as Photoshop PDF");
    assert_eq!(names[10], "Gradient Map");
    assert_eq!(names[11], "Duplicate Layer");
    assert_eq!(names.len(), 15);
    assert!(!library.upgrade_default_actions(6));
}

#[test]
fn upgrade_default_actions_adds_missing_water_reflection_after_cast_shadow() {
    let mut set = ActionLibrary::default_set();
    set.actions.remove(4);
    let mut library = library(set);
    assert!(library.upgrade_default_actions(6));
    let names: Vec<&str> = library.sets()[0]
        .actions
        .iter()
        .map(|action| action.name.as_str())
        .collect();
    assert_eq!(names[0], "Vignette (selection)");
    assert_eq!(names[1], "Frame Channel - 50 pixel");
    assert_eq!(names[2], "Wood Frame - 50 pixel");
    assert_eq!(names[3], "Cast Shadow (type)");
    assert_eq!(names[4], "Water Reflection (type)");
    assert_eq!(names[5], "Custom RGB to Grayscale");
    assert_eq!(names[6], "Molten Lead");
    assert_eq!(names[7], "Sepia Toning (layer)");
    assert_eq!(names[8], "Quadrant Colors");
    assert_eq!(names[9], "Save as Photoshop PDF");
    assert_eq!(names[10], "Gradient Map");
    assert_eq!(names[11], "Duplicate Layer");
    assert_eq!(names.len(), 15);
    assert!(!library.upgrade_default_actions(7));
}

#[test]
fn upgrade_default_actions_adds_missing_custom_rgb_to_grayscale_after_water_reflection() {
    let mut set = ActionLibrary::default_set();
    set.actions.remove(5);
    let mut library = library(set);
    assert!(library.upgrade_default_actions(7));
    let names: Vec<&str> = library.sets()[0]
        .actions
        .iter()
        .map(|action| action.name.as_str())
        .collect();
    assert_eq!(names[0], "Vignette (selection)");
    assert_eq!(names[1], "Frame Channel - 50 pixel");
    assert_eq!(names[2], "Wood Frame - 50 pixel");
    assert_eq!(names[3], "Cast Shadow (type)");
    assert_eq!(names[4], "Water Reflection (type)");
    assert_eq!(names[5], "Custom RGB to Grayscale");
    assert_eq!(names[6], "Molten Lead");
    assert_eq!(names[7], "Sepia Toning (layer)");
    assert_eq!(names[8], "Quadrant Colors");
    assert_eq!(names[9], "Save as Photoshop PDF");
    assert_eq!(names[10], "Gradient Map");
    assert_eq!(names[11], "Duplicate Layer");
    assert_eq!(names.len(), 15);
    assert!(!library.upgrade_default_actions(8));
}

#[test]
fn upgrade_default_actions_adds_missing_molten_lead_after_custom_rgb_to_grayscale() {
    let mut set = ActionLibrary::default_set();
    set.actions.remove(6);
    let mut library = library(set);
    assert!(library.upgrade_default_actions(8));
    let names: Vec<&str> = library.sets()[0]
        .actions
        .iter()
        .map(|action| action.name.as_str())
        .collect();
    assert_eq!(names[0], "Vignette (selection)");
    assert_eq!(names[1], "Frame Channel - 50 pixel");
    assert_eq!(names[2], "Wood Frame - 50 pixel");
    assert_eq!(names[3], "Cast Shadow (type)");
    assert_eq!(names[4], "Water Reflection (type)");
    assert_eq!(names[5], "Custom RGB to Grayscale");
    assert_eq!(names[6], "Molten Lead");
    assert_eq!(names[7], "Sepia Toning (layer)");
    assert_eq!(names[8], "Quadrant Colors");
    assert_eq!(names[9], "Save as Photoshop PDF");
    assert_eq!(names[10], "Gradient Map");
    assert_eq!(names[11], "Duplicate Layer");
    assert_eq!(names.len(), 15);
    assert!(!library.upgrade_default_actions(9));
}

#[test]
fn upgrade_default_actions_adds_missing_sepia_toning_after_molten_lead() {
    let mut set = ActionLibrary::default_set();
    set.actions.remove(7);
    let mut library = library(set);
    assert!(library.upgrade_default_actions(9));
    let names: Vec<&str> = library.sets()[0]
        .actions
        .iter()
        .map(|action| action.name.as_str())
        .collect();
    assert_eq!(names[0], "Vignette (selection)");
    assert_eq!(names[6], "Molten Lead");
    assert_eq!(names[7], "Sepia Toning (layer)");
    assert_eq!(names[8], "Quadrant Colors");
    assert_eq!(names[9], "Save as Photoshop PDF");
    assert_eq!(names[10], "Gradient Map");
    assert_eq!(names[11], "Duplicate Layer");
    assert_eq!(names.len(), 15);
    assert!(!library.upgrade_default_actions(10));
}

#[test]
fn upgrade_default_actions_adds_missing_quadrant_colors_after_sepia_toning() {
    let mut set = ActionLibrary::default_set();
    set.actions.remove(8);
    let mut library = library(set);
    assert!(library.upgrade_default_actions(10));
    let names: Vec<&str> = library.sets()[0]
        .actions
        .iter()
        .map(|action| action.name.as_str())
        .collect();
    assert_eq!(names[7], "Sepia Toning (layer)");
    assert_eq!(names[8], "Quadrant Colors");
    assert_eq!(names[9], "Save as Photoshop PDF");
    assert_eq!(names[10], "Gradient Map");
    assert_eq!(names[11], "Duplicate Layer");
    assert_eq!(names.len(), 15);
    assert!(!library.upgrade_default_actions(12));
}

#[test]
fn upgrade_default_actions_adds_missing_save_as_photoshop_pdf_after_quadrant_colors() {
    let mut set = ActionLibrary::default_set();
    set.actions.remove(9);
    let mut library = library(set);
    assert!(library.upgrade_default_actions(11));
    let names: Vec<&str> = library.sets()[0]
        .actions
        .iter()
        .map(|action| action.name.as_str())
        .collect();
    assert_eq!(names[7], "Sepia Toning (layer)");
    assert_eq!(names[8], "Quadrant Colors");
    assert_eq!(names[9], "Save as Photoshop PDF");
    assert_eq!(names[10], "Gradient Map");
    assert_eq!(names[11], "Duplicate Layer");
    assert_eq!(names.len(), 15);
    assert!(!library.upgrade_default_actions(12));
}

#[test]
fn upgrade_default_actions_adds_missing_gradient_map_after_save_as_photoshop_pdf() {
    let mut set = ActionLibrary::default_set();
    set.actions.remove(10);
    let mut library = library(set);
    assert!(library.upgrade_default_actions(12));
    let names: Vec<&str> = library.sets()[0]
        .actions
        .iter()
        .map(|action| action.name.as_str())
        .collect();
    assert_eq!(names[9], "Save as Photoshop PDF");
    assert_eq!(names[10], "Gradient Map");
    assert_eq!(names[11], "Duplicate Layer");
    assert_eq!(names.len(), 15);
    assert!(!library.upgrade_default_actions(13));
}

#[test]
fn ae_gradient_map_default_steps() {
    let set = ActionLibrary::default_set();
    let action = &set.actions[10];
    assert_eq!(action.name, "Gradient Map");
    assert_eq!(action.steps.len(), 4);
    let expected = [
        ("Make snapshot", "panel.history.newSnapshot"),
        ("Convert Mode", "image.mode.rgb.color"),
        ("Make adjustment layer", "layer.new.adjustment"),
        ("Set current layer", "layer.blend.mode"),
    ];
    for (step, (name, command)) in action.steps.iter().zip(expected) {
        assert_eq!(step.display_name, name);
        assert!(step.flags.enabled);
        assert!(!step.opens_dialog());
        match step.kind() {
            StepKind::Command {
                command: actual, ..
            } => assert_eq!(actual.as_str(), command),
            other => panic!("unexpected step kind: {other:?}"),
        }
    }
    let params = |index: usize| match action.steps[index].kind() {
        StepKind::Command { params, .. } => params,
        _ => panic!("command step"),
    };
    assert_eq!(params(0).get_str("from"), Some("currentHistoryState"));
    assert_eq!(params(0).get_str("using"), Some("fullDocument"));
    assert_eq!(params(1).get_str("mode"), Some("rgb"));
    assert_eq!(params(2).get_str("using"), Some("adjustment layer"));
    assert_eq!(
        params(2).get("opacity").and_then(serde_json::Value::as_i64),
        Some(179)
    );
    assert_eq!(params(2).get_str("kind"), Some("gradient-map"));
    assert_eq!(params(2).get_str("with"), Some("gradient"));
    assert_eq!(params(2).get_str("gradientName"), Some("Blue, Red, Yellow"));
    assert_eq!(params(2).get_str("form"), Some("custom stops"));
    assert_eq!(
        params(2)
            .get("interpolation")
            .and_then(serde_json::Value::as_i64),
        Some(4096)
    );
    assert_eq!(params(2).get_str("colors"), Some("color stop list"));
    assert_eq!(
        params(2).get_str("stops"),
        Some("0:0700b2 2048:ff0000 4096:fffc00")
    );
    assert_eq!(
        params(2).get_str("transparency"),
        Some("transparency stop list")
    );
    assert_eq!(params(2).get_str("opacityStops"), Some("0:100 4096:100"));
    assert_eq!(params(3).get_str("to"), Some("layer"));
    assert_eq!(params(3).get_str("blend"), Some("over"));
}

#[test]
fn ae_save_as_photoshop_pdf_default_steps() {
    let set = ActionLibrary::default_set();
    let action = &set.actions[9];
    assert_eq!(action.name, "Save as Photoshop PDF");
    assert_eq!(action.steps.len(), 1);
    let step = &action.steps[0];
    assert_eq!(step.display_name, "Save");
    assert!(step.flags.enabled);
    assert_eq!(step.dialog_options, DialogOptions::REQUIRED);
    assert!(step.opens_dialog());
    let StepKind::Command { command, params } = step.kind() else {
        panic!("unexpected step kind: {:?}", step.kind());
    };
    assert_eq!(command.as_str(), "file.saveAs");
    assert_eq!(params.get_str("as"), Some("Photoshop PDF"));
    assert_eq!(params.get_str("preset"), Some("High Quality Print"));
    assert_eq!(
        params.get_str("description"),
        Some("Use these settings to create PDF documents for quality printing.")
    );
    assert_eq!(
        params
            .get("downsamplePpi")
            .and_then(serde_json::Value::as_i64),
        Some(300)
    );
    assert_eq!(
        params
            .get("downsampleAbovePpi")
            .and_then(serde_json::Value::as_i64),
        Some(450)
    );
    assert_eq!(
        params
            .get("compression")
            .and_then(serde_json::Value::as_i64),
        Some(7)
    );
    assert_eq!(params.get_str("registryName"), Some(""));
    assert_eq!(
        params.get("lowerCase").and_then(serde_json::Value::as_bool),
        Some(true)
    );
    assert!(params.get("in").is_none());
}

#[test]
fn ae_sepia_toning_default_steps() {
    let set = ActionLibrary::default_set();
    let action = &set.actions[7];
    assert_eq!(action.name, "Sepia Toning (layer)");
    assert_eq!(action.steps.len(), 5);
    let expected = [
        ("Make snapshot", "panel.history.newSnapshot"),
        ("Make layer", "layer.new.layer"),
        ("Merge Visible", "layer.merge.visible"),
        ("Desaturate", "image.adjustments.desaturate"),
        ("Make", "layer.new.adjustment"),
    ];
    for (step, (name, command)) in action.steps.iter().zip(expected) {
        assert_eq!(step.display_name, name);
        assert!(step.flags.enabled);
        assert!(!step.opens_dialog());
        match step.kind() {
            StepKind::Command {
                command: actual, ..
            } => assert_eq!(actual.as_str(), command),
            other => panic!("unexpected step kind: {other:?}"),
        }
    }
    let params = |index: usize| match action.steps[index].kind() {
        StepKind::Command { params, .. } => params,
        _ => panic!("command step"),
    };
    assert_eq!(params(0).get_str("from"), Some("currentHistoryState"));
    assert_eq!(params(0).get_str("using"), Some("fullDocument"));
    assert!(params(1).is_empty());
    assert_eq!(
        params(2)
            .get("duplicate")
            .and_then(serde_json::Value::as_bool),
        Some(true)
    );
    assert!(params(3).is_empty());
    assert_eq!(params(4).get_str("new"), Some("adjustment layer"));
    assert_eq!(
        params(4)
            .get("clipping")
            .and_then(serde_json::Value::as_bool),
        Some(true)
    );
    assert_eq!(params(4).get_str("kind"), Some("hue-saturation"));
    assert_eq!(
        params(4)
            .get("colorize")
            .and_then(serde_json::Value::as_bool),
        Some(true)
    );
    assert_eq!(
        params(4).get_str("adjustmentList"),
        Some("hue/saturation adjustment list")
    );
    assert_eq!(
        params(4).get_str("adjustmentItem"),
        Some("hue/saturation adjustment")
    );
    assert_eq!(
        params(4).get("hue").and_then(serde_json::Value::as_i64),
        Some(30)
    );
    assert_eq!(
        params(4)
            .get("saturation")
            .and_then(serde_json::Value::as_i64),
        Some(25)
    );
    assert_eq!(
        params(4)
            .get("lightness")
            .and_then(serde_json::Value::as_i64),
        Some(0)
    );
}

#[test]
fn ae_quadrant_colors_default_steps() {
    let set = ActionLibrary::default_set();
    let action = &set.actions[8];
    assert_eq!(action.name, "Quadrant Colors");
    assert_eq!(action.steps.len(), 15);
    let expected = [
        ("Make snapshot", "panel.history.newSnapshot"),
        ("Convert Mode", "image.mode.rgb.color"),
        ("Duplicate current layer", "layer.duplicate.layer"),
        ("Desaturate", "image.adjustments.desaturate"),
        ("Levels", "image.adjustments.levels"),
        ("Curves", "image.adjustments.curves"),
        ("Set Selection", "select.set"),
        ("Color Balance", "image.adjustments.color.balance"),
        ("Set Selection", "select.set"),
        ("Color Balance", "image.adjustments.color.balance"),
        ("Set Selection", "select.set"),
        ("Color Balance", "image.adjustments.color.balance"),
        ("Set Selection", "select.set"),
        ("Color Balance", "image.adjustments.color.balance"),
        ("Set Selection", "select.set"),
    ];
    for (step, (name, command)) in action.steps.iter().zip(expected) {
        assert_eq!(step.display_name, name);
        assert!(step.flags.enabled);
        assert!(!step.opens_dialog());
        match step.kind() {
            StepKind::Command {
                command: actual, ..
            } => assert_eq!(actual.as_str(), command),
            other => panic!("unexpected step kind: {other:?}"),
        }
    }
    let params = |index: usize| match action.steps[index].kind() {
        StepKind::Command { params, .. } => params,
        _ => panic!("command step"),
    };
    assert_eq!(params(0).get_str("from"), Some("currentHistoryState"));
    assert_eq!(params(0).get_str("using"), Some("fullDocument"));
    assert_eq!(params(1).get_str("mode"), Some("rgb"));
    assert!(params(2).is_empty());
    assert!(params(3).is_empty());
    assert_eq!(
        params(4).get_str("adjustmentList"),
        Some("levels adjustment list")
    );
    assert_eq!(
        params(4).get_str("adjustmentItem"),
        Some("levels adjustment")
    );
    assert_eq!(params(4).get_str("channel"), Some("composite"));
    assert_eq!(
        params(4).get("gamma").and_then(serde_json::Value::as_f64),
        Some(1.1)
    );
    assert_eq!(
        params(5).get_str("adjustmentList"),
        Some("curves adjustment list")
    );
    assert_eq!(
        params(5).get_str("adjustmentItem"),
        Some("curves adjustment")
    );
    assert_eq!(params(5).get_str("channel"), Some("composite"));
    assert_eq!(params(5).get_str("curve"), Some("point list"));
    assert_eq!(
        params(5).get_str("points"),
        Some("0,0 37,30 223,230 255,255")
    );
    let rectangle = |index: usize, top: f64, left: f64, bottom: f64, right: f64| {
        assert_eq!(params(index).get_str("to"), Some("rectangle"));
        assert_eq!(
            params(index).get("top").and_then(serde_json::Value::as_f64),
            Some(top)
        );
        assert_eq!(
            params(index)
                .get("left")
                .and_then(serde_json::Value::as_f64),
            Some(left)
        );
        assert_eq!(
            params(index)
                .get("bottom")
                .and_then(serde_json::Value::as_f64),
            Some(bottom)
        );
        assert_eq!(
            params(index)
                .get("right")
                .and_then(serde_json::Value::as_f64),
            Some(right)
        );
    };
    rectangle(6, 0.0, 0.0, 50.2, 50.1);
    rectangle(8, 0.0, 50.1, 50.2, 100.0);
    rectangle(10, 50.2, 0.0, 100.0, 50.1);
    rectangle(12, 50.2, 50.1, 100.0, 100.0);
    let balance = |index: usize, midtones: [i64; 3]| {
        assert_eq!(
            params(index).get("shadowLevels"),
            Some(&serde_json::json!([0, 0, 0]))
        );
        assert_eq!(
            params(index).get("midtoneLevels"),
            Some(&serde_json::json!(midtones))
        );
        assert_eq!(
            params(index).get("highlightLevels"),
            Some(&serde_json::json!([0, 0, 0]))
        );
        assert_eq!(
            params(index)
                .get("preserveLuminosity")
                .and_then(serde_json::Value::as_bool),
            Some(true)
        );
    };
    balance(7, [35, -35, -35]);
    balance(9, [-30, 20, -30]);
    balance(11, [-35, 0, 20]);
    balance(13, [3, 0, -65]);
    assert_eq!(params(14).get_str("to"), Some("none"));
}

#[test]
fn ae_molten_lead_default_steps() {
    let set = ActionLibrary::default_set();
    let action = &set.actions[6];
    assert_eq!(action.name, "Molten Lead");
    assert_eq!(action.steps.len(), 12);
    let expected = [
        ("Make snapshot", "panel.history.newSnapshot"),
        ("Convert Mode", "image.mode.rgb.color"),
        ("Reset Swatches", "panel.swatches.reset"),
        ("Make layer", "layer.new.layer"),
        ("Fill", "edit.fill"),
        ("Clouds", "filter.render.clouds"),
        ("Find Edges", "filter.stylize.find.edges"),
        ("Levels", "image.adjustments.levels"),
        ("Curves", "image.adjustments.curves"),
        ("Invert", "image.adjustments.invert"),
        ("Plaster", "filter.sketch.plaster"),
        ("Unsharp Mask", "filter.sharpen.unsharp.mask"),
    ];
    for (step, (name, command)) in action.steps.iter().zip(expected) {
        assert_eq!(step.display_name, name);
        assert!(step.flags.enabled);
        assert!(!step.opens_dialog());
        match step.kind() {
            StepKind::Command {
                command: actual, ..
            } => assert_eq!(actual.as_str(), command),
            other => panic!("unexpected step kind: {other:?}"),
        }
    }
    let params = |index: usize| match action.steps[index].kind() {
        StepKind::Command { params, .. } => params,
        _ => panic!("command step"),
    };
    assert_eq!(params(0).get_str("from"), Some("currentHistoryState"));
    assert_eq!(params(0).get_str("using"), Some("fullDocument"));
    assert_eq!(params(1).get_str("mode"), Some("rgb"));
    assert!(params(2).is_empty());
    assert!(params(3).is_empty());
    assert_eq!(params(4).get_str("contents"), Some("gray"));
    assert_eq!(
        params(4).get("opacity").and_then(serde_json::Value::as_i64),
        Some(100)
    );
    assert_eq!(params(4).get_str("mode"), Some("normal"));
    assert_eq!(params(5).get_str("kind"), Some("clouds"));
    assert_eq!(
        params(5).get("params"),
        Some(&serde_json::json!([0, 0, 0, 255, 255, 255, 0, 1]))
    );
    assert_eq!(params(6).get_str("kind"), Some("find-edges"));
    assert_eq!(params(6).get("params"), Some(&serde_json::json!([])));
    assert_eq!(
        params(7).get_str("adjustmentList"),
        Some("levels adjustment list")
    );
    assert_eq!(
        params(7).get_str("adjustmentItem"),
        Some("levels adjustment")
    );
    assert_eq!(params(7).get_str("channel"), Some("composite"));
    assert_eq!(
        params(7)
            .get("inputBlack")
            .and_then(serde_json::Value::as_i64),
        Some(223)
    );
    assert_eq!(
        params(7)
            .get("inputWhite")
            .and_then(serde_json::Value::as_i64),
        Some(255)
    );
    assert_eq!(
        params(8).get_str("adjustmentList"),
        Some("curves adjustment list")
    );
    assert_eq!(
        params(8).get_str("adjustmentItem"),
        Some("curves adjustment")
    );
    assert_eq!(params(8).get_str("channel"), Some("composite"));
    assert_eq!(params(8).get_str("curve"), Some("point list"));
    assert_eq!(params(8).get_str("points"), Some("0,0 173,233 255,255"));
    assert!(params(9).is_empty());
    assert_eq!(params(10).get_str("kind"), Some("plaster"));
    assert_eq!(
        params(10).get("params"),
        Some(&serde_json::json!([8, 8, 2, 0, 0, 0, 255, 255, 255]))
    );
    assert_eq!(
        params(10)
            .get("imageBalance")
            .and_then(serde_json::Value::as_i64),
        Some(8)
    );
    assert_eq!(
        params(10)
            .get("smoothness")
            .and_then(serde_json::Value::as_i64),
        Some(8)
    );
    assert_eq!(params(10).get_str("lightDirection"), Some("Left"));
    assert_eq!(params(11).get_str("kind"), Some("unsharp-mask"));
    assert_eq!(
        params(11).get("params"),
        Some(&serde_json::json!([450, 1, 21]))
    );
    assert_eq!(
        params(11).get("radius").and_then(serde_json::Value::as_i64),
        Some(1)
    );
    assert_eq!(
        params(11).get("amount").and_then(serde_json::Value::as_i64),
        Some(450)
    );
    assert_eq!(
        params(11)
            .get("threshold")
            .and_then(serde_json::Value::as_i64),
        Some(21)
    );
}

#[test]
fn ae_custom_rgb_to_grayscale_default_steps() {
    let set = ActionLibrary::default_set();
    let action = &set.actions[5];
    assert_eq!(action.name, "Custom RGB to Grayscale");
    assert_eq!(action.steps.len(), 3);
    let expected = [
        ("Make snapshot", "panel.history.newSnapshot"),
        ("Channel Mixer", "image.adjustments.channel.mixer"),
        ("Convert Mode", "image.mode.grayscale"),
    ];
    for (step, (name, command)) in action.steps.iter().zip(expected) {
        assert_eq!(step.display_name, name);
        assert!(step.flags.enabled);
        assert!(!step.opens_dialog());
        match step.kind() {
            StepKind::Command {
                command: actual, ..
            } => assert_eq!(actual.as_str(), command),
            other => panic!("unexpected step kind: {other:?}"),
        }
    }
    let params = |index: usize| match action.steps[index].kind() {
        StepKind::Command { params, .. } => params,
        _ => panic!("command step"),
    };
    assert_eq!(params(0).get_str("from"), Some("currentHistoryState"));
    assert_eq!(params(0).get_str("using"), Some("fullDocument"));
    assert_eq!(
        params(1)
            .get("monochrome")
            .and_then(serde_json::Value::as_bool),
        Some(true)
    );
    assert_eq!(params(1).get_str("output"), Some("black"));
    assert_eq!(
        params(1).get("red").and_then(serde_json::Value::as_i64),
        Some(24)
    );
    assert_eq!(
        params(1).get("green").and_then(serde_json::Value::as_i64),
        Some(68)
    );
    assert_eq!(
        params(1).get("blue").and_then(serde_json::Value::as_i64),
        Some(8)
    );
    assert_eq!(params(2).get_str("mode"), Some("grayscale"));
}

#[test]
fn ae_water_reflection_default_steps() {
    let set = ActionLibrary::default_set();
    let action = &set.actions[4];
    assert_eq!(action.name, "Water Reflection (type)");
    assert_eq!(action.steps.len(), 8);
    let expected = [
        ("Make snapshot", "panel.history.newSnapshot"),
        ("Convert Mode", "image.mode.rgb.color"),
        ("Duplicate current layer", "layer.duplicate.layer"),
        ("Transform current layer", "edit.transform.current"),
        ("Ripple", "filter.distort.ripple"),
        ("Motion Blur", "filter.blur.motion.blur"),
        ("Hue/Saturation", "image.adjustments.huesaturation"),
        ("Set current layer", "layer.opacity"),
    ];
    for (step, (name, command)) in action.steps.iter().zip(expected) {
        assert_eq!(step.display_name, name);
        assert!(step.flags.enabled);
        assert!(!step.opens_dialog());
        match step.kind() {
            StepKind::Command {
                command: actual, ..
            } => assert_eq!(actual.as_str(), command),
            other => panic!("unexpected step kind: {other:?}"),
        }
    }
    let params = |index: usize| match action.steps[index].kind() {
        StepKind::Command { params, .. } => params,
        _ => panic!("command step"),
    };
    assert_eq!(params(0).get_str("from"), Some("currentHistoryState"));
    assert_eq!(params(0).get_str("using"), Some("fullDocument"));
    assert_eq!(params(1).get_str("mode"), Some("rgb"));
    assert_eq!(
        params(1)
            .get("rasterizeTypeLayer")
            .and_then(serde_json::Value::as_bool),
        Some(true)
    );
    assert_eq!(params(2).get_str("name"), Some("reflection"));
    assert_eq!(params(3).get_str("center"), Some("side"));
    assert_eq!(
        params(3)
            .get("translateInchesX")
            .and_then(serde_json::Value::as_i64),
        Some(0)
    );
    assert_eq!(
        params(3)
            .get("translateInchesY")
            .and_then(serde_json::Value::as_i64),
        Some(0)
    );
    assert_eq!(
        params(3)
            .get("heightPercent")
            .and_then(serde_json::Value::as_f64),
        Some(-59.1)
    );
    assert_eq!(
        params(3)
            .get("distortX")
            .and_then(serde_json::Value::as_i64),
        Some(0)
    );
    assert_eq!(
        params(3)
            .get("distortY")
            .and_then(serde_json::Value::as_f64),
        Some(0.2)
    );
    assert_eq!(params(4).get_str("kind"), Some("ripple"));
    assert_eq!(params(4).get("params"), Some(&serde_json::json!([351, 0])));
    assert_eq!(
        params(4).get("amount").and_then(serde_json::Value::as_i64),
        Some(351)
    );
    assert_eq!(params(4).get_str("size"), Some("Small"));
    assert_eq!(params(5).get_str("kind"), Some("motion-blur"));
    assert_eq!(params(5).get("params"), Some(&serde_json::json!([0, 15])));
    assert_eq!(
        params(5).get("angle").and_then(serde_json::Value::as_i64),
        Some(0)
    );
    assert_eq!(
        params(5)
            .get("distance")
            .and_then(serde_json::Value::as_i64),
        Some(15)
    );
    assert_eq!(
        params(6)
            .get("colorize")
            .and_then(serde_json::Value::as_bool),
        Some(false)
    );
    assert_eq!(
        params(6).get_str("adjustmentList"),
        Some("hue/saturation adjustment list")
    );
    assert_eq!(
        params(6).get_str("adjustmentItem"),
        Some("hue/saturation adjustment")
    );
    assert_eq!(
        params(6).get("hue").and_then(serde_json::Value::as_i64),
        Some(0)
    );
    assert_eq!(
        params(6)
            .get("saturation")
            .and_then(serde_json::Value::as_i64),
        Some(-20)
    );
    assert_eq!(
        params(6)
            .get("lightness")
            .and_then(serde_json::Value::as_i64),
        Some(0)
    );
    assert_eq!(params(7).get_str("to"), Some("layer"));
    assert_eq!(
        params(7).get("opacity").and_then(serde_json::Value::as_i64),
        Some(166)
    );
}

#[test]
fn ae_cast_shadow_default_steps() {
    let set = ActionLibrary::default_set();
    let action = &set.actions[3];
    assert_eq!(action.name, "Cast Shadow (type)");
    assert_eq!(action.steps.len(), 9);
    let expected = [
        ("Make snapshot", "panel.history.newSnapshot"),
        ("Convert Mode", "image.mode.rgb.color"),
        ("Rasterize Type Layer", "type.rasterize.type.layer"),
        ("Duplicate current layer", "layer.duplicate.layer"),
        ("Transform current layer", "edit.transform.current"),
        ("Fill", "edit.fill"),
        ("Gaussian Blur", "filter.blur.gaussian.blur"),
        ("Set current layer", "layer.blend.mode"),
        ("Set current layer", "layer.opacity"),
    ];
    for (step, (name, command)) in action.steps.iter().zip(expected) {
        assert_eq!(step.display_name, name);
        assert!(step.flags.enabled);
        assert!(!step.opens_dialog());
        match step.kind() {
            StepKind::Command {
                command: actual, ..
            } => assert_eq!(actual.as_str(), command),
            other => panic!("unexpected step kind: {other:?}"),
        }
    }
    let params = |index: usize| match action.steps[index].kind() {
        StepKind::Command { params, .. } => params,
        _ => panic!("command step"),
    };
    assert_eq!(params(0).get_str("from"), Some("currentHistoryState"));
    assert_eq!(params(0).get_str("using"), Some("fullDocument"));
    assert_eq!(params(1).get_str("mode"), Some("rgb"));
    assert!(params(2).is_empty());
    assert_eq!(params(3).get_str("name"), Some("Shadow"));
    assert_eq!(params(4).get_str("center"), Some("side"));
    assert_eq!(
        params(4)
            .get("translateInchesX")
            .and_then(serde_json::Value::as_i64),
        Some(0)
    );
    assert_eq!(
        params(4)
            .get("translateInchesY")
            .and_then(serde_json::Value::as_i64),
        Some(0)
    );
    assert_eq!(
        params(4)
            .get("heightPercent")
            .and_then(serde_json::Value::as_f64),
        Some(-55.1)
    );
    assert_eq!(
        params(4)
            .get("distortX")
            .and_then(serde_json::Value::as_i64),
        Some(0)
    );
    assert_eq!(
        params(4)
            .get("distortY")
            .and_then(serde_json::Value::as_f64),
        Some(0.3)
    );
    assert_eq!(params(5).get_str("contents"), Some("gray"));
    assert_eq!(
        params(5).get("opacity").and_then(serde_json::Value::as_i64),
        Some(100)
    );
    assert_eq!(params(5).get_str("mode"), Some("normal"));
    assert_eq!(
        params(5)
            .get("preserveTransparency")
            .and_then(serde_json::Value::as_bool),
        Some(true)
    );
    assert_eq!(params(6).get_str("kind"), Some("gaussian-blur"));
    assert_eq!(params(6).get("params"), Some(&serde_json::json!([8.4])));
    assert_eq!(
        params(6).get("radius").and_then(serde_json::Value::as_f64),
        Some(2.8)
    );
    assert_eq!(params(7).get_str("to"), Some("layer"));
    assert_eq!(params(7).get_str("blend"), Some("mul "));
    assert_eq!(params(8).get_str("to"), Some("layer"));
    assert_eq!(
        params(8).get("opacity").and_then(serde_json::Value::as_i64),
        Some(191)
    );
}

#[test]
fn ae_wood_frame_default_steps() {
    let set = ActionLibrary::default_set();
    let action = &set.actions[2];
    assert_eq!(action.name, "Wood Frame - 50 pixel");
    assert_eq!(action.steps.len(), 22);
    let expected = [
        ("Play action \u{201C}Frame Channel - 50 pixel\u{201D} of set \u{201C}Default Actions\u{201D}", ""),
        ("Make layer", "layer.new.layer"),
        ("Set Foreground Color", "panel.color.foreground"),
        ("Fill", "edit.fill"),
        ("Add Noise", "filter.noise.add.noise"),
        ("Motion Blur", "filter.blur.motion.blur"),
        ("Set Layer Styles of current layer", "layer.style.set"),
        ("Set Selection", "select.set"),
        ("Select forward layer", "layer.select.forward"),
        ("Fill", "edit.fill"),
        ("Layer Via Copy", "layer.new.layerViaCopy"),
        ("Set Layer Styles of current layer", "layer.style.set"),
        ("Set Selection", "select.set"),
        ("Add channel \u{201C}photo edge\u{201D}", "select.addChannel"),
        ("Crop", "image.crop"),
        ("Delete channel \u{201C}Frame Edge\u{201D}", "panel.channels.delete"),
        ("Delete channel \u{201C}new edge 4\u{201D}", "panel.channels.delete"),
        ("Delete channel \u{201C}new edge 3\u{201D}", "panel.channels.delete"),
        ("Delete channel \u{201C}new edge 2\u{201D}", "panel.channels.delete"),
        ("Delete channel \u{201C}new edge 1\u{201D}", "panel.channels.delete"),
        ("Delete channel \u{201C}photo edge\u{201D}", "panel.channels.delete"),
        ("Set Selection", "select.set"),
    ];
    for (step, (name, command)) in action.steps.iter().zip(expected) {
        assert_eq!(step.display_name, name);
        assert!(step.flags.enabled);
        assert!(!step.opens_dialog());
        match step.kind() {
            StepKind::Play { action: nested } => {
                assert_eq!(command, "");
                assert_eq!(nested.as_str(), "Frame Channel - 50 pixel");
            }
            StepKind::Command {
                command: actual, ..
            } => assert_eq!(actual.as_str(), command),
            other => panic!("unexpected step kind: {other:?}"),
        }
    }
    let params = |index: usize| match action.steps[index].kind() {
        StepKind::Command { params, .. } => params,
        _ => panic!("command step"),
    };
    assert_eq!(params(1).get_str("using"), Some("layer"));
    assert_eq!(params(1).get_str("name"), Some("Frame"));
    assert_eq!(params(2).get_str("space"), Some("cmyk"));
    assert_eq!(
        params(2).get("cyan").and_then(serde_json::Value::as_f64),
        Some(18.82)
    );
    assert_eq!(
        params(2).get("magenta").and_then(serde_json::Value::as_f64),
        Some(27.84)
    );
    assert_eq!(
        params(2).get("yellow").and_then(serde_json::Value::as_f64),
        Some(37.65)
    );
    assert_eq!(
        params(2).get("black").and_then(serde_json::Value::as_f64),
        Some(31.369)
    );
    assert_eq!(params(3).get_str("contents"), Some("foreground"));
    assert_eq!(params(3).get_str("mode"), Some("normal"));
    assert_eq!(
        params(3).get("opacity").and_then(serde_json::Value::as_i64),
        Some(100)
    );
    assert_eq!(params(4).get_str("kind"), Some("add-noise"));
    assert_eq!(
        params(4).get("params"),
        Some(&serde_json::json!([30, 1, 1, 1]))
    );
    assert_eq!(params(4).get_str("distribution"), Some("gaussian"));
    assert_eq!(
        params(4)
            .get("monochromatic")
            .and_then(serde_json::Value::as_bool),
        Some(true)
    );
    assert_eq!(params(5).get_str("kind"), Some("motion-blur"));
    assert_eq!(params(5).get("params"), Some(&serde_json::json!([0, 10])));
    assert_eq!(params(6).get_str("to"), Some("layerStyles"));
    assert_eq!(
        params(6)
            .get("globalAngle")
            .and_then(serde_json::Value::as_i64),
        Some(-55)
    );
    assert_eq!(params(6).get_str("bevelStyle"), Some("innerBevel"));
    assert_eq!(
        params(6)
            .get("bevelDepth")
            .and_then(serde_json::Value::as_i64),
        Some(15)
    );
    assert_eq!(
        params(6)
            .get("bevelSize")
            .and_then(serde_json::Value::as_i64),
        Some(8)
    );
    assert_eq!(
        params(6)
            .get("bevelHighlightOpacity")
            .and_then(serde_json::Value::as_i64),
        Some(55)
    );
    assert_eq!(
        params(6)
            .get("bevelShadowOpacity")
            .and_then(serde_json::Value::as_i64),
        Some(40)
    );
    assert_eq!(params(7).get_str("to"), Some("channel"));
    assert_eq!(params(7).get_str("channel"), Some("photo edge"));
    assert_eq!(params(9).get_str("contents"), Some("gray"));
    assert_eq!(
        params(9).get("opacity").and_then(serde_json::Value::as_i64),
        Some(1)
    );
    assert_eq!(params(11).get_str("to"), Some("layerStyles"));
    assert_eq!(
        params(11)
            .get("innerShadowDistance")
            .and_then(serde_json::Value::as_i64),
        Some(10)
    );
    assert_eq!(
        params(11)
            .get("innerShadowSize")
            .and_then(serde_json::Value::as_i64),
        Some(40)
    );
    assert_eq!(params(12).get_str("channel"), Some("Frame Edge"));
    assert_eq!(params(13).get_str("channel"), Some("photo edge"));
    assert_eq!(params(13).get_str("to"), Some("selection"));
    assert_eq!(params(15).get_str("channel"), Some("Frame Edge"));
    assert_eq!(params(21).get_str("to"), Some("none"));
}
