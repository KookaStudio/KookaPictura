//! Conservative action preflight for Image Processor scratch documents.

pub mod model;
pub mod settings;

use std::collections::{HashMap, HashSet};

use crate::action::{Action, ActionSet, ActionStep, Condition, StepKind};
use crate::command::CommandParams;
use crate::library::ActionLibrary;

#[derive(Debug, Clone, PartialEq, Eq, thiserror::Error)]
#[error("Image Processor action {action}, step {step}: {reason}")]
pub struct ActionPreflightError {
    pub action: String,
    pub step: usize,
    pub reason: String,
}

/// Refuse every step except explicitly supported document-local commands.
pub fn preflight_action(
    library: &ActionLibrary,
    set: &str,
    action: &str,
) -> Result<(), ActionPreflightError> {
    let set = loaded_set(library, set, action)?;
    walk(set, action, &mut HashSet::new(), &mut HashMap::new()).map(|_| ())
}

/// Snapshot only the enabled, supported payloads needed by one validated action.
pub fn processor_action_library(
    library: &ActionLibrary,
    set: &str,
    action: &str,
) -> Result<(ActionLibrary, usize), ActionPreflightError> {
    let source = loaded_set(library, set, action)?;
    let mut bounds = HashMap::new();
    walk(source, action, &mut HashSet::new(), &mut bounds)?;
    let mut result = ActionSet::new(source.name.as_str());
    let mut total_steps = 0;
    for candidate in &source.actions {
        if bounds.remove(&candidate.name).is_none() {
            continue;
        }
        total_steps += candidate
            .steps
            .iter()
            .filter(|step| step.flags.enabled)
            .count();
        if total_steps > 4096 {
            return Err(failure(
                action,
                0,
                "reachable actions exceed the step limit",
            ));
        }
        let mut compact = Action::new(candidate.name.as_str());
        compact.steps = candidate
            .steps
            .iter()
            .filter(|step| step.flags.enabled)
            .map(|step| {
                let kind = match step.kind() {
                    StepKind::Command { command, .. } => StepKind::Command {
                        command: command.clone(),
                        params: CommandParams::new(),
                    },
                    kind => kind.clone(),
                };
                ActionStep::new(kind)
            })
            .collect();
        result.actions.push(compact);
    }
    let index = result
        .actions
        .iter()
        .position(|candidate| candidate.name == action)
        .ok_or_else(|| failure(action, 0, "action is not loaded"))?;
    Ok((ActionLibrary::from_sets(vec![result]), index))
}

fn loaded_set<'a>(
    library: &'a ActionLibrary,
    set: &str,
    action: &str,
) -> Result<&'a ActionSet, ActionPreflightError> {
    library
        .sets()
        .iter()
        .find(|candidate| {
            candidate.name == set && candidate.name.len() <= 1024 && candidate.actions.len() <= 1024
        })
        .ok_or_else(|| {
            failure(
                action,
                0,
                "action set is not loaded or exceeds the size limit",
            )
        })
}

fn failure(action: &str, step: usize, reason: impl Into<String>) -> ActionPreflightError {
    ActionPreflightError {
        action: action.to_string(),
        step,
        reason: reason.into(),
    }
}

fn walk(
    set: &ActionSet,
    name: &str,
    active: &mut HashSet<String>,
    bounds: &mut HashMap<String, (usize, usize)>,
) -> Result<(usize, usize), ActionPreflightError> {
    if active.contains(name) || active.len() >= 65 || name.len() > 1024 {
        return Err(failure(name, 0, "action cycle or depth limit"));
    }
    if let Some(&(depth, steps)) = bounds.get(name) {
        if active.len() + depth > 65 {
            return Err(failure(name, 0, "action depth limit"));
        }
        return Ok((depth, steps));
    }
    let action = set
        .action(name)
        .ok_or_else(|| failure(name, 0, "action is not loaded"))?;
    const MAX_STEPS: usize = 4096;
    if action.steps.len() > MAX_STEPS {
        return Err(failure(name, 0, "action exceeds the step limit"));
    }
    active.insert(name.to_string());
    let mut depth = 1;
    let mut steps = 0;
    for (index, step) in action.steps.iter().enumerate() {
        if !step.flags.enabled {
            continue;
        }
        steps += 1;
        match step.kind() {
            StepKind::Command { command, .. }
                if !step.opens_dialog()
                    && matches!(command.as_str(), "image.rotate90cw" | "image.rotate90ccw") => {}
            StepKind::Play { action } => {
                let (child_depth, child_steps) = walk(set, action, active, bounds)?;
                depth = depth.max(1 + child_depth);
                steps += child_steps;
            }
            StepKind::Conditional {
                condition,
                then_action,
                else_action,
            } => {
                if then_action.is_none() && else_action.is_none() {
                    return Err(failure(name, index + 1, "empty conditional"));
                }
                if matches!(condition, Condition::DocumentMode(mode) if mode.len() > 32) {
                    return Err(failure(name, index + 1, "invalid document mode condition"));
                }
                let mut branch_steps = 0;
                for target in [then_action, else_action].into_iter().flatten() {
                    let (child_depth, child_steps) = walk(set, target, active, bounds)?;
                    depth = depth.max(1 + child_depth);
                    branch_steps = branch_steps.max(child_steps);
                }
                steps += branch_steps;
            }
            StepKind::Command { command, .. } | StepKind::MenuItem { command, .. } => {
                return Err(failure(
                    name,
                    index + 1,
                    format!("unsupported command {command}"),
                ));
            }
            StepKind::Unknown { event, .. } => {
                return Err(failure(
                    name,
                    index + 1,
                    format!("unknown event {}", event.display()),
                ));
            }
            _ => return Err(failure(name, index + 1, "unsupported action step")),
        }
        if steps > MAX_STEPS {
            return Err(failure(
                name,
                index + 1,
                "expanded action exceeds the step limit",
            ));
        }
    }
    active.remove(name);
    bounds.insert(name.to_string(), (depth, steps));
    Ok((depth, steps))
}

#[cfg(test)]
mod tests;

#[cfg(test)]
mod model_tests;

#[cfg(test)]
mod settings_tests;
