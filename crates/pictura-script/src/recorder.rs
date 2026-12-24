//! The recording session: where steps land, what is recordable, and the
//! success-only append contract.

use std::collections::HashMap;

use crate::action::{ActionStep, DialogOptions, EventKey, StepKind, ToolStroke};
use crate::command::{self, CommandClass, CommandId, CommandParams, DialogMode};
use crate::error::ActionError;
use crate::library::ActionLibrary;

/// The panel selection recording starts from.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Selection {
    None,
    Set {
        set: usize,
    },
    Action {
        set: usize,
        action: usize,
    },
    Step {
        set: usize,
        action: usize,
        step: usize,
    },
}

/// Insertion point for recorded steps.
#[derive(Clone, Debug, PartialEq, Eq)]
struct Target {
    set: usize,
    action: usize,
    insert_at: usize,
    /// The action name at `action`; a move/delete invalidates the raw index.
    action_name: String,
    /// The step just before `insert_at`; a delete/move invalidates the target.
    anchor: Option<Anchor>,
}

/// A cheap identity for the step a recording inserts after.
#[derive(Clone, Debug, PartialEq, Eq)]
struct Anchor {
    kind: &'static str,
    display_name: String,
}

fn anchor_of(step: &ActionStep) -> Anchor {
    Anchor {
        kind: match step.kind() {
            StepKind::Command { .. } => "command",
            StepKind::Stop { .. } => "stop",
            StepKind::MenuItem { .. } => "menuItem",
            StepKind::InsertPath { .. } => "path",
            StepKind::Play { .. } => "play",
            StepKind::Conditional { .. } => "conditional",
            StepKind::ConditionalModeChange { .. } => "conditionalModeChange",
            StepKind::ToolStroke { .. } => "toolStroke",
            StepKind::Unknown { .. } => "unknown",
        },
        display_name: step.display_name.clone(),
    }
}

fn make_target(
    library: &ActionLibrary,
    set: usize,
    action: usize,
    insert_at: usize,
) -> Option<Target> {
    let action_ref = library.action(set, action)?;
    let insert_at = insert_at.min(action_ref.steps.len());
    Some(Target {
        set,
        action,
        insert_at,
        action_name: action_ref.name.clone(),
        anchor: insert_at
            .checked_sub(1)
            .and_then(|index| action_ref.steps.get(index))
            .map(anchor_of),
    })
}

/// The active recording session. The library owns the data; the recorder owns
/// only the insertion point.
#[derive(Clone, Debug, Default)]
pub struct Recorder {
    target: Option<Target>,
    pending: HashMap<u64, ActionStep>,
    next_pending: u64,
}

impl Recorder {
    pub fn new() -> Self {
        Self::default()
    }

    pub fn is_recording(&self) -> bool {
        self.target.is_some()
    }

    pub fn target(&self) -> Option<(usize, usize, usize)> {
        self.target
            .as_ref()
            .map(|target| (target.set, target.action, target.insert_at))
    }

    pub fn start(
        &mut self,
        library: &ActionLibrary,
        selection: Selection,
    ) -> Result<(), ActionError> {
        if self.is_recording() {
            return Err(ActionError::RecordingActive);
        }
        let target = match selection {
            Selection::None => return Err(ActionError::NoTarget),
            Selection::Set { set } => {
                let set_ref = library.set(set).ok_or(ActionError::NoTarget)?;
                let action = set_ref
                    .actions
                    .len()
                    .checked_sub(1)
                    .ok_or(ActionError::EmptySet { set })?;
                let steps = set_ref.actions[action].steps.len();
                make_target(library, set, action, steps).ok_or(ActionError::NoTarget)?
            }
            Selection::Action { set, action } => {
                let steps = library
                    .action(set, action)
                    .ok_or(ActionError::NoTarget)?
                    .steps
                    .len();
                make_target(library, set, action, steps).ok_or(ActionError::NoTarget)?
            }
            Selection::Step { set, action, step } => {
                library.action(set, action).ok_or(ActionError::NoTarget)?;
                make_target(library, set, action, step + 1).ok_or(ActionError::NoTarget)?
            }
        };
        self.target = Some(target);
        Ok(())
    }

    pub fn stop(&mut self) {
        self.target = None;
    }

    /// Record only when the command reported success; a refused command leaves
    /// the recording active and the action unchanged.
    pub fn record_after(
        &mut self,
        success: bool,
        library: &mut ActionLibrary,
        command: &CommandId,
        params: &CommandParams,
    ) -> Result<bool, ActionError> {
        if !success {
            return Ok(false);
        }
        self.record(library, command, params)
    }

    /// Reserve an insertion anchor until an asynchronous command reports its outcome.
    pub fn reserve_command(
        &mut self,
        library: &mut ActionLibrary,
        command: &CommandId,
        params: &CommandParams,
    ) -> Result<Option<u64>, ActionError> {
        if !self.is_recording() || !self.record(library, command, params)? {
            return Ok(None);
        }
        let target = self.target.as_mut().expect("recording target");
        let step = &mut library
            .action_mut(target.set, target.action)
            .expect("recorded action")
            .steps[target.insert_at - 1];
        self.next_pending = self.next_pending.wrapping_add(1).max(1);
        let token = self.next_pending;
        let mut placeholder = ActionStep::new(StepKind::Unknown {
            event: pending_key(token),
            descriptor: None,
        });
        placeholder.flags.enabled = false;
        placeholder.dialog_options = DialogOptions::NONE;
        placeholder.display_name = format!("{} (pending)", step.display_name);
        self.pending
            .insert(token, std::mem::replace(step, placeholder));
        target.anchor = Some(anchor_of(step));
        Ok(Some(token))
    }

    pub fn has_pending(&self) -> bool {
        !self.pending.is_empty()
    }

    pub fn resolve_command(&mut self, library: &mut ActionLibrary, token: u64, saved: bool) {
        let Some(step) = self.pending.remove(&token) else {
            return;
        };
        let key = pending_key(token);
        let found =
            library.sets().iter().enumerate().find_map(|(set, group)| {
                group.actions.iter().enumerate().find_map(|(action, item)| {
                    item.steps.iter().position(|step| matches!(
                    step.kind(),
                    StepKind::Unknown { event, .. } if *event == key && pending_step(step)
                )).map(|index| (set, action, index))
                })
            });
        let Some((set, action, index)) = found else {
            return;
        };
        let steps = &mut library
            .action_mut(set, action)
            .expect("reserved action")
            .steps;
        if saved {
            steps[index] = step;
        } else {
            steps.remove(index);
        }
        if let Some(target) = self.target.as_mut() {
            if (target.set, target.action) == (set, action) && target.insert_at > index {
                if !saved {
                    target.insert_at -= 1;
                }
                target.anchor = target
                    .insert_at
                    .checked_sub(1)
                    .and_then(|i| steps.get(i))
                    .map(anchor_of);
            }
        }
    }

    /// Append a recordable command. Non-recordable commands return `false` and
    /// keep recording; an unclassified command is a named error.
    pub fn record(
        &mut self,
        library: &mut ActionLibrary,
        command: &CommandId,
        params: &CommandParams,
    ) -> Result<bool, ActionError> {
        let target = self.checked_target(library)?;
        if command.as_str() == "file.automate.conditional.mode.change" {
            let source_modes = params
                .get("source_modes")
                .cloned()
                .and_then(|value| serde_json::from_value::<Vec<String>>(value).ok())
                .ok_or_else(|| {
                    ActionError::Invalid("invalid conditional mode source set".into())
                })?;
            let target_mode = params
                .get_str("target_mode")
                .ok_or_else(|| ActionError::Invalid("missing conditional target mode".into()))?
                .to_string();
            let mut step = ActionStep::new(StepKind::ConditionalModeChange {
                source_modes,
                target_mode,
            });
            step.dialog_options = DialogOptions::NONE;
            step.display_name = "Conditional Mode Change".into();
            let anchor = anchor_of(&step);
            insert(library, target, step)?;
            if let Some(target) = &mut self.target {
                target.insert_at += 1;
                target.anchor = Some(anchor);
            }
            return Ok(true);
        }
        let definition =
            command::definition(command.as_str()).ok_or_else(|| ActionError::Unclassified {
                command: command.to_string(),
            })?;
        if definition.class == CommandClass::NonRecordable {
            return Ok(false);
        }
        let (dialog_options, with_dialog) = match definition.dialog {
            DialogMode::None => (DialogOptions::NONE, false),
            DialogMode::Optional => (DialogOptions::OPTIONAL, false),
            DialogMode::Required => (DialogOptions::REQUIRED, false),
            DialogMode::Specific => (DialogOptions::SPECIFIC, false),
        };
        let mut step = ActionStep::new(StepKind::Command {
            command: command.clone(),
            params: params.clone(),
        });
        step.flags.with_dialog = with_dialog;
        step.dialog_options = dialog_options;
        step.display_name = definition.label.to_string();
        let anchor = anchor_of(&step);
        insert(library, target, step)?;
        if let Some(target) = &mut self.target {
            target.insert_at += 1;
            target.anchor = Some(anchor);
        }
        Ok(true)
    }

    /// Append a completed tool stroke when Allow Tool Recording is on. The
    /// stroke's settings are captured here, not read at playback time.
    pub fn record_tool_stroke(
        &mut self,
        library: &mut ActionLibrary,
        allow_tool_recording: bool,
        stroke: ToolStroke,
    ) -> Result<bool, ActionError> {
        if !allow_tool_recording {
            return Ok(false);
        }
        let target = self.checked_target(library)?;
        if stroke.version != ToolStroke::VERSION {
            return Err(ActionError::Invalid(format!(
                "unsupported tool-stroke version {}",
                stroke.version
            )));
        }
        if let Some(kind) = stroke.settings().get_str("replay_kind") {
            let supported = match kind {
                "paint" => true,
                "native" => matches!(
                    stroke.settings().get_str("native_tool"),
                    Some(
                        "focus"
                            | "smudge"
                            | "tone"
                            | "color_replacement"
                            | "mixer_brush"
                            | "clone_stamp"
                            | "pattern_stamp"
                            | "pattern_stamp_preset"
                            | "history_brush"
                            | "art_history_brush"
                            | "eraser"
                            | "background_eraser"
                            | "sampled_brush"
                    )
                ),
                _ => false,
            };
            if !supported {
                return Err(ActionError::Invalid(format!(
                    "tool stroke replay kind '{kind}' is not supported"
                )));
            }
        }
        if stroke.samples.len() > MAX_TOOL_SAMPLES || stroke.payload_len() > MAX_TOOL_PAYLOAD_BYTES
        {
            return Err(ActionError::ToolStrokeTooLarge {
                limit: MAX_TOOL_SAMPLES,
            });
        }
        let label = format!("Tool Stroke: {}", stroke.tool);
        let mut step = ActionStep::new(StepKind::ToolStroke { stroke });
        step.display_name = label;
        let anchor = anchor_of(&step);
        insert(library, target, step)?;
        if let Some(target) = &mut self.target {
            target.insert_at += 1;
            target.anchor = Some(anchor);
        }
        Ok(true)
    }

    /// Revalidate the raw target indices against the library. A vanished or
    /// moved action clears the session instead of recording into a stranger.
    fn checked_target(&mut self, library: &ActionLibrary) -> Result<Target, ActionError> {
        let target = self
            .target
            .as_ref()
            .ok_or(ActionError::NotRecording)?
            .clone();
        let valid = library
            .action(target.set, target.action)
            .is_some_and(|action| {
                let anchor_matches = match target.anchor.as_ref() {
                    Some(anchor) => {
                        target
                            .insert_at
                            .checked_sub(1)
                            .and_then(|index| action.steps.get(index))
                            .map(anchor_of)
                            .as_ref()
                            == Some(anchor)
                    }
                    None => true,
                };
                action.name == target.action_name
                    && target.insert_at <= action.steps.len()
                    && anchor_matches
            });
        if !valid {
            self.target = None;
            return Err(ActionError::NoTarget);
        }
        Ok(target)
    }
}

/// The smallest stroke that the app-native payload accepts.
pub const MAX_TOOL_SAMPLES: usize = 20_000;
/// The payload bound for a tool stroke.
pub const MAX_TOOL_PAYLOAD_BYTES: usize = 1_000_000;

fn insert(
    library: &mut ActionLibrary,
    target: Target,
    step: ActionStep,
) -> Result<(), ActionError> {
    let action = library
        .action_mut(target.set, target.action)
        .ok_or(ActionError::NoTarget)?;
    let index = target.insert_at.min(action.steps.len());
    action.steps.insert(index, step);
    Ok(())
}

const PENDING_COMMAND_PREFIX: &[u8] = b"Pictura:pending-save:";

fn pending_key(token: u64) -> EventKey {
    let mut key = PENDING_COMMAND_PREFIX.to_vec();
    key.extend_from_slice(&token.to_le_bytes());
    EventKey::Text(key)
}

pub(crate) fn pending_step(step: &ActionStep) -> bool {
    step.imported().is_none()
        && matches!(step.kind(), StepKind::Unknown { event: EventKey::Text(value), .. }
           if value.starts_with(PENDING_COMMAND_PREFIX) && value.len() == PENDING_COMMAND_PREFIX.len() + 8)
}
