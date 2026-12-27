use super::*;
use crate::action::{
    Action, ActionStep, Condition, DialogOptions, EventKey, ToolSample, ToolStroke,
};
use crate::command::CommandParams;
use serde_json::json;

fn params(value: Value) -> CommandParams {
    CommandParams::from_value(value)
}

fn command(id: &str, value: Value) -> ActionStep {
    ActionStep::new(StepKind::Command {
        command: id.into(),
        params: params(value),
    })
}

fn play(action: &str) -> ActionStep {
    ActionStep::new(StepKind::Play {
        action: action.into(),
    })
}

fn action(name: &str, steps: Vec<ActionStep>) -> Action {
    let mut action = Action::new(name);
    action.steps = steps;
    action
}

fn library(actions: Vec<Action>) -> ActionLibrary {
    let mut set = ActionSet::new("Set");
    set.actions = actions;
    ActionLibrary::from_sets(vec![set])
}

fn options(name: &str) -> BatchOptions {
    BatchOptions {
        set: "Set".into(),
        action: name.into(),
        destination: BatchDestination::SaveAndClose,
        ..BatchOptions::default()
    }
}

#[test]
fn droplet_round_trips_every_step_kind() {
    let mut flagged = command("image.rotate90cw", json!({"note": "ünï", "amount": 1.5}));
    flagged.flags.enabled = false;
    flagged.dialog_options = DialogOptions::SPECIFIC;
    flagged.display_name = "Rotate".into();
    let steps = vec![
        flagged,
        ActionStep::new(StepKind::Stop {
            message: "Check".into(),
            allow_continue: true,
        }),
        ActionStep::new(StepKind::MenuItem {
            command: "image.image.size".into(),
            params: CommandParams::new(),
        }),
        ActionStep::new(StepKind::InsertPath {
            path: "Path 1".into(),
        }),
        play("Main"),
        ActionStep::new(StepKind::Conditional {
            condition: Condition::DocumentMode("rgb".into()),
            then_action: Some("Main".into()),
            else_action: None,
        }),
        ActionStep::new(StepKind::ConditionalModeChange {
            source_modes: vec!["cmyk".into()],
            target_mode: "rgb".into(),
        }),
        ActionStep::new(StepKind::ToolStroke {
            stroke: ToolStroke::new(
                "brush",
                params(json!({"size": 12})),
                vec![ToolSample {
                    x: 1.0,
                    y: 2.5,
                    pressure: 0.5,
                    time: 0.0,
                }],
            ),
        }),
        ActionStep::new(StepKind::Unknown {
            event: EventKey::Code(*b"Abcd"),
            descriptor: Some(vec![0, 255]),
        }),
    ];
    let mut options = options("Main");
    options.include_subfolders = true;
    options.suppress_open = true;
    let spec =
        DropletSpec::create("Drop", &options, &library(vec![action("Main", steps)])).unwrap();
    let read = DropletSpec::from_json(&spec.to_json()).unwrap();
    assert_eq!(read, spec);
    assert_eq!(read.options, options);
    assert_eq!(read.actions.actions[0].steps.len(), 9);
}

#[test]
fn droplet_embeds_only_reachable_actions() {
    let mut main = action("Main", vec![play("Helper")]);
    main.function_key = FunctionKey::new(3, false, false);
    let library = library(vec![
        action("Unrelated", vec![]),
        action("Helper", vec![play("Main")]),
        main,
    ]);
    let spec = DropletSpec::create("Drop", &options("Main"), &library).unwrap();
    let names: Vec<_> = spec.actions.actions.iter().map(|a| &a.name).collect();
    assert_eq!(names, ["Helper", "Main"]);
    assert!(spec
        .actions
        .actions
        .iter()
        .all(|a| !a.function_key.is_assigned()));
}

#[test]
fn droplet_reads_the_version_1_fixture() {
    let text = include_str!("../../tests/fixtures/droplet-v1.opd");
    let spec = DropletSpec::from_json(text).unwrap();
    assert_eq!(spec.name, "Rotate and save");
    assert_eq!(spec.options.destination, BatchDestination::SaveAndClose);
    assert!(spec.options.suppress_open);
    assert_eq!(
        spec.actions.actions[0].steps,
        [command("image.rotate90cw", json!({})), play("Finish")]
    );
    assert_eq!(spec.to_json(), text);
    spec.into_library().unwrap();
}

#[test]
fn droplet_refuses_malformed_files() {
    for text in [
        "not json",
        "{}",
        "[]",
        r#"{"format":"kooka-pictura-droplet"}"#,
    ] {
        assert!(
            matches!(DropletSpec::from_json(text), Err(DropletError::NotADroplet)),
            "{text}"
        );
    }
    assert!(matches!(
        DropletSpec::from_json(r#"{"format":"kooka-pictura-droplet","version":2}"#),
        Err(DropletError::UnsupportedVersion(2))
    ));
    assert!(matches!(
        DropletSpec::from_json(r#"{"format":"kooka-pictura-droplet","version":1}"#),
        Err(DropletError::Malformed(_))
    ));
}

#[test]
fn droplet_none_needs_a_save_step() {
    let mut options = options("Main");
    options.destination = BatchDestination::None;
    let without = library(vec![action(
        "Main",
        vec![command("image.rotate90cw", json!({}))],
    )]);
    assert!(matches!(
        validate(&options, &without),
        Err(DropletError::NoSaveStep)
    ));
    for id in ["file.save", "file.saveAs"] {
        let with = library(vec![
            action("Main", vec![play("Helper")]),
            action("Helper", vec![command(id, json!({}))]),
        ]);
        assert!(validate(&options, &with).is_ok(), "{id}");
    }
}

#[test]
fn droplet_applies_the_batch_rules() {
    let library = library(vec![action("Main", vec![])]);
    let mut options = options("Main");
    options.destination = BatchDestination::Folder;
    options.destination_folder = "/no/such/folder".into();
    let error = DropletSpec::create("Drop", &options, &library).unwrap_err();
    assert!(error.to_string().contains("/no/such/folder"), "{error}");
    options.action = "Gone".into();
    assert!(matches!(
        validate(&options, &library),
        Err(DropletError::Batch(BatchError::MissingAction { .. }))
    ));
}

/// Undo the string escape, then split `Exec` by the specification's quoting.
fn decode_exec(entry: &str) -> Vec<String> {
    let line = entry
        .lines()
        .find_map(|line| line.strip_prefix("Exec="))
        .unwrap()
        .replace("\\\\", "\\");
    let mut arguments = Vec::new();
    let mut current = String::new();
    let mut quoted = false;
    let mut chars = line.chars();
    while let Some(c) = chars.next() {
        match c {
            '"' => quoted = !quoted,
            '\\' if quoted => current.push(chars.next().unwrap()),
            ' ' if !quoted => arguments.push(std::mem::take(&mut current)),
            _ => current.push(c),
        }
    }
    arguments.push(current);
    arguments
}

#[test]
fn launcher_exec_round_trips_special_paths() {
    let program = "/opt/Kooka Pictura/pictura";
    let path = "/home/ü/a b/100% \"x\" $HOME `c` \\d.opd";
    let entry = desktop_entry("Drop \\ it", program, path).unwrap();
    let arguments = decode_exec(&entry);
    assert_eq!(arguments[0], program);
    assert_eq!(arguments[1], "--droplet");
    assert_eq!(arguments[2].replace("%%", "%"), path);
    assert_eq!(arguments[3], "%F");
    assert!(entry.contains("\nName=Drop \\\\ it\n"));
}

#[test]
fn launcher_refuses_control_characters() {
    assert!(matches!(
        desktop_entry("Drop", "/usr/bin/pictura", "/tmp/a\nExec=evil.opd"),
        Err(DropletError::ControlCharacter)
    ));
    let entry = desktop_entry("a\nExec=evil", "/usr/bin/pictura", "/tmp/a.opd").unwrap();
    assert_eq!(entry.matches("\nExec=").count(), 1);
}
