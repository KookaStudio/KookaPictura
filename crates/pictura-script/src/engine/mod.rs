//! Runtime for the Actions panel. Signed indices and row IDs follow the panel's
//! existing protocol so clients can use the same commands without Qt.

mod library_ops;
mod session_ops;
mod snapshot;

use crate::{ActionLibrary, DocumentFacts, Platform, PlaybackSpeed, Player, Recorder};

/// Live library and recording or playback session.
pub struct ActionsEngine {
    library: ActionLibrary,
    recorder: Recorder,
    player: Option<Player>,
    allow_tool_recording: bool,
    facts: DocumentFacts,
    speed: PlaybackSpeed,
    pause_seconds: f64,
    platform: Platform,
    last_error: String,
}

impl Default for ActionsEngine {
    fn default() -> Self {
        Self {
            library: ActionLibrary::with_default(),
            recorder: Recorder::new(),
            player: None,
            allow_tool_recording: true,
            facts: DocumentFacts::default(),
            speed: PlaybackSpeed::Accelerated,
            pause_seconds: 0.0,
            platform: Platform::Linux,
            last_error: String::new(),
        }
    }
}

impl ActionsEngine {
    pub fn library(&self) -> &ActionLibrary {
        &self.library
    }

    /// The panel also reports diagnostics from its Image Processor worker.
    pub fn set_last_error(&mut self, message: String) {
        self.last_error = message;
    }

    fn end_sessions(&mut self) {
        self.record_stop();
        self.play_cancel();
    }
}

fn index(value: i32) -> Option<usize> {
    usize::try_from(value).ok()
}

#[derive(Debug, Default, PartialEq)]
pub struct ActionNodeRow {
    pub id: String,
    pub parent_id: String,
    pub kind: String,
    pub name: String,
    pub enabled: bool,
    pub modal: String,
    pub color: i32,
    pub function_key: String,
    pub step_index: i32,
    pub can_expand: bool,
    pub dialog_options: i32,
    pub step_kind: String,
    pub command_id: String,
    pub message: String,
    pub allow_continue: bool,
    pub condition: String,
    pub then_action: String,
    pub else_action: String,
    pub path: String,
    pub params_json: String,
    pub function_key_number: i32,
    pub function_shift: bool,
    pub function_ctrl: bool,
}

#[derive(Debug, Default, PartialEq)]
pub struct PlaybackRow {
    pub kind: String,
    pub set: i32,
    pub action: i32,
    pub step: i32,
    pub command: String,
    pub params_json: String,
    pub modal: bool,
    pub message: String,
    pub allow_continue: bool,
    pub path: String,
    pub error: String,
}

#[cfg(test)]
mod tests;
