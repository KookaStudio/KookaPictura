use super::preflight_action;
use crate::{
    Action, ActionLibrary, ActionSet, ActionStep, CommandParams, Condition, EventKey, StepKind,
};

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

fn command(id: &str) -> ActionStep {
    ActionStep::command(id, CommandParams::new())
}

fn play(name: &str) -> ActionStep {
    ActionStep::new(StepKind::Play {
        action: name.into(),
    })
}

#[test]
fn preflight_checks_both_conditional_branches() {
    for unsafe_then in [true, false] {
        let branch = ActionStep::new(StepKind::Conditional {
            condition: Condition::DocumentIsSquare,
            then_action: Some(if unsafe_then { "Unsafe" } else { "Safe" }.into()),
            else_action: Some(if unsafe_then { "Safe" } else { "Unsafe" }.into()),
        });
        let lib = library(vec![
            action("Main", vec![branch]),
            action("Safe", vec![command("image.rotate90cw")]),
            action("Unsafe", vec![command("file.saveAs")]),
        ]);
        let error = preflight_action(&lib, "Set", "Main").unwrap_err();
        assert!(error.to_string().contains("file.saveAs"));
    }
}

#[test]
fn preflight_ignores_disabled_steps() {
    let mut unsafe_step = command("file.open");
    unsafe_step.flags.enabled = false;
    let lib = library(vec![action(
        "Main",
        vec![unsafe_step, command("image.rotate90cw")],
    )]);
    assert!(preflight_action(&lib, "Set", "Main").is_ok());
}

#[test]
fn preflight_rejects_cycles_and_unknown_steps() {
    let cyclic = library(vec![
        action("Main", vec![play("Other")]),
        action("Other", vec![play("Main")]),
    ]);
    assert!(preflight_action(&cyclic, "Set", "Main")
        .unwrap_err()
        .to_string()
        .contains("cycle"));
    let unknown = ActionStep::new(StepKind::Unknown {
        event: EventKey::text("mystery"),
        descriptor: None,
    });
    let lib = library(vec![action("Main", vec![unknown])]);
    assert!(preflight_action(&lib, "Set", "Main")
        .unwrap_err()
        .to_string()
        .contains("mystery"));
    let lib = library(vec![action("Main", vec![command("unknown.command")])]);
    assert!(preflight_action(&lib, "Set", "Main")
        .unwrap_err()
        .to_string()
        .contains("unknown.command"));
}

#[test]
fn preflight_shared_branch_dag_and_depth_limit() {
    let mut actions = Vec::new();
    for index in 0..32 {
        let next = format!("A{}", index + 1);
        actions.push(action(
            &format!("A{index}"),
            vec![ActionStep::new(StepKind::Conditional {
                condition: Condition::DocumentIsSquare,
                then_action: Some(next.clone()),
                else_action: Some(next),
            })],
        ));
    }
    actions.push(action("A32", vec![command("image.rotate90cw")]));
    assert!(preflight_action(&library(actions), "Set", "A0").is_ok());

    let mut actions = vec![action("Main", vec![play("Tail"), play("A0")])];
    for index in 0..64 {
        let next = if index == 63 {
            "Tail".to_string()
        } else {
            format!("A{}", index + 1)
        };
        actions.push(action(&format!("A{index}"), vec![play(&next)]));
    }
    actions.push(action("Tail", vec![command("image.rotate90cw")]));
    let lib = library(actions);
    assert!(preflight_action(&lib, "Set", "A0").is_ok());
    assert!(preflight_action(&lib, "Set", "Main")
        .unwrap_err()
        .to_string()
        .contains("depth"));
}

#[test]
fn preflight_refuses_excessive_expanded_play() {
    let mut actions = Vec::new();
    for index in 0..15 {
        let next = format!("A{}", index + 1);
        actions.push(action(&format!("A{index}"), vec![play(&next), play(&next)]));
    }
    actions.push(action("A15", vec![command("image.rotate90cw")]));
    let lib = library(actions);
    assert!(preflight_action(&lib, "Set", "A8").is_ok());
    let error = preflight_action(&lib, "Set", "A0").unwrap_err();
    assert!(error.to_string().contains("expanded action"));
}

#[test]
fn processor_refuses_document_switch_or_save_nested_in_play() {
    for unsafe_command in ["file.open", "file.saveAs"] {
        let lib = library(vec![
            action("Main", vec![play("Intermediate")]),
            action("Intermediate", vec![play("Unsafe")]),
            action("Unsafe", vec![command(unsafe_command)]),
        ]);
        let error = super::processor_action_library(&lib, "Set", "Main").unwrap_err();
        assert_eq!(error.action, "Unsafe");
        assert_eq!(error.step, 1);
        assert!(error.reason.contains(unsafe_command));
    }
}
