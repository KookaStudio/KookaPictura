//! Snapshot rows for the panel tree.

use super::{ActionNodeRow, ActionsEngine};
use crate::StepKind;

impl ActionsEngine {
    pub fn snapshot(&self) -> Vec<ActionNodeRow> {
        let mut rows = Vec::new();
        for (set_index, set) in self.library.sets().iter().enumerate() {
            let set_id = format!("s{set_index}");
            rows.push(ActionNodeRow {
                id: set_id.clone(),
                kind: "set".to_owned(),
                name: set.name.clone(),
                enabled: set.actions.iter().all(action_enabled),
                modal: modal_summary(set.actions.iter().flat_map(|action| action.steps.iter()))
                    .to_owned(),
                step_index: -1,
                can_expand: !set.actions.is_empty(),
                ..Default::default()
            });
            for (action_index, action) in set.actions.iter().enumerate() {
                let action_id = format!("{set_id}a{action_index}");
                rows.push(ActionNodeRow {
                    id: action_id.clone(),
                    parent_id: set_id.clone(),
                    kind: "action".to_owned(),
                    name: action.name.clone(),
                    enabled: action_enabled(action),
                    modal: modal_summary(action.steps.iter()).to_owned(),
                    color: i32::from(action.color.0),
                    function_key: action.function_key.display(),
                    step_index: -1,
                    can_expand: !action.steps.is_empty(),
                    function_key_number: i32::from(action.function_key.number),
                    function_shift: action.function_key.shift,
                    function_ctrl: action.function_key.ctrl,
                    ..Default::default()
                });
                for (step_index, step) in action.steps.iter().enumerate() {
                    rows.push(ActionNodeRow {
                        id: format!("{action_id}t{step_index}"),
                        parent_id: action_id.clone(),
                        kind: "step".to_owned(),
                        name: step.display_name.clone(),
                        enabled: step.flags.enabled,
                        modal: step.modal_state().as_str().to_owned(),
                        step_index: step_index as i32,
                        dialog_options: i32::from(step.dialog_options.raw()),
                        step_kind: step_kind(step).to_owned(),
                        command_id: step_command(step),
                        message: step_message(step),
                        allow_continue: matches!(
                            step.kind(),
                            StepKind::Stop {
                                allow_continue: true,
                                ..
                            }
                        ),
                        condition: step_condition(step),
                        then_action: branch_node(set_index, set, step, true),
                        else_action: branch_node(set_index, set, step, false),
                        path: step_path(step),
                        params_json: step_params(step),
                        ..Default::default()
                    });
                }
            }
        }
        rows
    }

    pub fn last_error(&self) -> &str {
        &self.last_error
    }

    pub fn recording(&self) -> bool {
        self.recorder.is_recording()
    }

    pub fn playback_active(&self) -> bool {
        self.player
            .as_ref()
            .is_some_and(|player| !player.is_finished())
    }

    pub fn allow_tool_recording(&self) -> bool {
        self.allow_tool_recording
    }
}

fn step_kind(step: &crate::ActionStep) -> &'static str {
    match step.kind() {
        StepKind::Command { .. } => "command",
        StepKind::Stop { .. } => "stop",
        StepKind::MenuItem { .. } => "menuItem",
        StepKind::InsertPath { .. } => "path",
        StepKind::Play { .. } => "play",
        StepKind::Conditional { .. } => "conditional",
        StepKind::ConditionalModeChange { .. } => "conditionalModeChange",
        StepKind::ToolStroke { .. } => "toolStroke",
        StepKind::Unknown { .. } => "unknown",
    }
}

fn step_command(step: &crate::ActionStep) -> String {
    match step.kind() {
        StepKind::Command { command, .. } | StepKind::MenuItem { command, .. } => {
            command.to_string()
        }
        _ => String::new(),
    }
}

fn step_message(step: &crate::ActionStep) -> String {
    match step.kind() {
        StepKind::Stop { message, .. } => message.clone(),
        StepKind::Unknown { event, .. } => event.display(),
        _ => String::new(),
    }
}

fn step_condition(step: &crate::ActionStep) -> String {
    match step.kind() {
        StepKind::Conditional { condition, .. } => match condition {
            crate::Condition::DocumentIsSquare => "square".into(),
            crate::Condition::DocumentMode(_) => "mode".into(),
            crate::Condition::DocumentHasSelection => "selection".into(),
        },
        _ => String::new(),
    }
}

fn branch_node(
    set_index: usize,
    set: &crate::ActionSet,
    step: &crate::ActionStep,
    then: bool,
) -> String {
    let StepKind::Conditional {
        then_action,
        else_action,
        ..
    } = step.kind()
    else {
        return String::new();
    };
    let name = if then { then_action } else { else_action };
    name.as_deref()
        .and_then(|name| set.action_index(name))
        .map_or_else(String::new, |index| format!("s{set_index}a{index}"))
}

fn step_path(step: &crate::ActionStep) -> String {
    match step.kind() {
        StepKind::InsertPath { path } => path.clone(),
        _ => String::new(),
    }
}

fn step_params(step: &crate::ActionStep) -> String {
    match step.kind() {
        StepKind::Command { params, .. } | StepKind::MenuItem { params, .. } => params.to_json(),
        StepKind::ConditionalModeChange {
            source_modes,
            target_mode,
        } => {
            let mut params = crate::CommandParams::new();
            params.set("source_modes", source_modes.clone());
            params.set("target_mode", target_mode.clone());
            params.to_json()
        }
        StepKind::ToolStroke { stroke } => {
            // The tree shows settings only; the full sample array stays in the
            // step and travels through play_next.
            let mut params = crate::CommandParams::new();
            params.set("version", stroke.version);
            params.set("tool", stroke.tool.clone());
            params.set("settings", stroke.settings.clone());
            params.to_json()
        }
        _ => String::new(),
    }
}

fn action_enabled(action: &crate::Action) -> bool {
    action.steps.iter().all(|step| step.flags.enabled)
}

fn modal_summary<'a>(mut steps: impl Iterator<Item = &'a crate::ActionStep>) -> &'static str {
    let Some(first) = steps.next() else {
        return "";
    };
    let first = first.opens_dialog();
    if steps.all(|step| step.opens_dialog() == first) {
        if first {
            "on"
        } else {
            "off"
        }
    } else {
        "partial"
    }
}
