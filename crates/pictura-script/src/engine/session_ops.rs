//! Recording, playback, and palette persistence operations.

use super::{index, ActionsEngine, PlaybackRow};
use crate::{
    command::{CommandId, CommandParams},
    ActionError, DocumentFacts, PlaybackCommand, PlaybackOptions, PlaybackSelection, PlaybackSpeed,
    Player, ResetMode, Selection, ToolStroke,
};

impl ActionsEngine {
    pub fn set_allow_tool_recording(&mut self, allow: bool) {
        self.allow_tool_recording = allow;
    }

    pub fn move_step_to(
        &mut self,
        from_set: i32,
        from_action: i32,
        from_step: i32,
        to_set: i32,
        to_action: i32,
        to_index: i32,
    ) -> bool {
        let (Some(from_set), Some(from_action), Some(from_step), Some(to_set), Some(to_action)) = (
            index(from_set),
            index(from_action),
            index(from_step),
            index(to_set),
            index(to_action),
        ) else {
            return false;
        };
        let to_index = usize::try_from(to_index).unwrap_or_else(|_| {
            self.library
                .action(to_set, to_action)
                .map_or(0, |action| action.steps.len())
        });
        match self.library.move_step_to(
            from_set,
            from_action,
            from_step,
            to_set,
            to_action,
            to_index,
        ) {
            Ok(changed) => changed,
            Err(err) => {
                self.last_error = err.to_string();
                false
            }
        }
    }

    pub fn record_start(&mut self, scope: i32, set: i32, action: i32, step: i32) -> bool {
        if self.playback_active() {
            self.last_error = ActionError::PlaybackActive.to_string();
            return false;
        }
        let selection = match (scope, index(set), index(action), index(step)) {
            (1, Some(set), _, _) => Selection::Set { set },
            (2, Some(set), Some(action), _) => Selection::Action { set, action },
            (3, Some(set), Some(action), Some(step)) => Selection::Step { set, action, step },
            _ => Selection::None,
        };
        match self.recorder.start(&self.library, selection) {
            Ok(()) => {
                self.last_error.clear();
                true
            }
            Err(err) => {
                self.last_error = err.to_string();
                false
            }
        }
    }

    pub fn record_stop(&mut self) {
        self.recorder.stop();
    }

    pub fn record_command(&mut self, id: &str, params_json: &str) -> bool {
        let params = match CommandParams::from_json(params_json) {
            Ok(params) => params,
            Err(err) => {
                self.last_error = err.to_string();
                return false;
            }
        };
        match self
            .recorder
            .record(&mut self.library, &CommandId::new(id), &params)
        {
            Ok(recorded) => {
                if recorded {
                    self.last_error.clear();
                }
                recorded
            }
            Err(err) => {
                self.last_error = err.to_string();
                false
            }
        }
    }

    pub fn reserve_command(&mut self, id: &str, params_json: &str) -> u64 {
        let Ok(params) = CommandParams::from_json(params_json) else {
            return 0;
        };
        self.recorder
            .reserve_command(&mut self.library, &CommandId::new(id), &params)
            .ok()
            .flatten()
            .unwrap_or(0)
    }

    pub fn resolve_command(&mut self, token: u64, saved: bool) {
        self.recorder
            .resolve_command(&mut self.library, token, saved);
    }

    pub fn record_tool_stroke(&mut self, payload_json: &str) -> bool {
        let stroke = match ToolStroke::from_json(payload_json) {
            Ok(stroke) => stroke,
            Err(err) => {
                self.last_error = err;
                return false;
            }
        };
        match self
            .recorder
            .record_tool_stroke(&mut self.library, self.allow_tool_recording, stroke)
        {
            Ok(recorded) => recorded,
            Err(err) => {
                self.last_error = err.to_string();
                false
            }
        }
    }

    pub fn play_start(&mut self, scope: i32, set: i32, action: i32, step: i32) -> bool {
        if self.recorder.has_pending() {
            self.last_error = "Wait for the pending save before playing actions.".into();
            return false;
        }
        if self.recorder.is_recording() {
            self.last_error = ActionError::RecordingActive.to_string();
            return false;
        }
        if self.playback_active() {
            self.last_error = ActionError::PlaybackActive.to_string();
            return false;
        }
        let selection = match (scope, index(set), index(action), index(step)) {
            (1, Some(set), _, _) => PlaybackSelection::Set { set },
            (2, Some(set), Some(action), _) => PlaybackSelection::Action { set, action },
            (3, Some(set), Some(action), Some(step)) => {
                PlaybackSelection::FromStep { set, action, step }
            }
            (4, Some(set), Some(action), Some(step)) => {
                PlaybackSelection::SingleStep { set, action, step }
            }
            _ => {
                self.last_error = ActionError::NoTarget.to_string();
                return false;
            }
        };

        let options = PlaybackOptions { speed: self.speed };
        match Player::start(&self.library, selection, &self.facts, options) {
            Ok(player) => {
                self.player = Some(player);
                self.last_error.clear();
                true
            }
            Err(err) => {
                self.last_error = err.to_string();
                self.player = None;
                false
            }
        }
    }

    /// Return the next playback row and whether the cursor changed.
    pub fn play_next(&mut self) -> (PlaybackRow, bool) {
        let Some(player) = self.player.as_mut() else {
            return (playback_row("finished"), false);
        };
        match player.next() {
            Ok(PlaybackCommand::Execute {
                set,
                action,
                step,
                command,
                params,
                modal,
            }) => (
                PlaybackRow {
                    kind: "execute".to_owned(),
                    set: set as i32,
                    action: action as i32,
                    step: step as i32,
                    command: command.as_str().to_owned(),
                    params_json: params.to_json(),
                    modal,
                    ..Default::default()
                },
                true,
            ),
            Ok(PlaybackCommand::ToolStroke {
                set,
                action,
                step,
                stroke,
            }) => (
                PlaybackRow {
                    kind: "tool".to_owned(),
                    set: set as i32,
                    action: action as i32,
                    step: step as i32,
                    command: "pictura.toolStroke".to_owned(),
                    params_json: stroke.to_json(),
                    ..Default::default()
                },
                true,
            ),
            Ok(PlaybackCommand::Stop {
                set,
                action,
                step,
                message,
                allow_continue,
            }) => (
                PlaybackRow {
                    kind: "stop".to_owned(),
                    set: set as i32,
                    action: action as i32,
                    step: step as i32,
                    message,
                    allow_continue,
                    ..Default::default()
                },
                true,
            ),
            Ok(PlaybackCommand::InsertPath {
                set,
                action,
                step,
                path,
            }) => (
                PlaybackRow {
                    kind: "path".to_owned(),
                    set: set as i32,
                    action: action as i32,
                    step: step as i32,
                    path,
                    ..Default::default()
                },
                true,
            ),
            Ok(PlaybackCommand::Waiting) => (playback_row("waiting"), false),
            Ok(PlaybackCommand::Finished) => {
                self.player = None;
                (playback_row("finished"), true)
            }
            Err(err) => {
                self.last_error = err.to_string();
                self.player = None;
                let mut row = playback_row("error");
                row.error = self.last_error.clone();
                (row, true)
            }
        }
    }

    pub fn play_continue(&mut self) {
        if let Some(player) = self.player.as_mut() {
            player.continue_stop();
        }
    }

    pub fn play_cancel(&mut self) {
        if let Some(player) = self.player.as_mut() {
            player.cancel();
        }
        self.player = None;
    }

    pub fn set_document_facts(
        &mut self,
        present: bool,
        square: bool,
        mode: &str,
        has_selection: bool,
    ) {
        self.facts = DocumentFacts {
            present,
            square,
            mode: mode.to_owned(),
            has_selection,
        };

        if let Some(player) = self.player.as_mut() {
            player.set_facts(self.facts.clone());
        }
    }

    pub fn conditional_branch(&self, set: i32, action: i32, step: i32) -> String {
        let (Some(set), Some(action), Some(step)) = (index(set), index(action), index(step)) else {
            return String::new();
        };
        let Some(branch) = self
            .library
            .conditional_branch(set, action, step, &self.facts)
        else {
            return String::new();
        };
        self.library
            .set(set)
            .and_then(|target| target.action_index(&branch))
            .map_or_else(String::new, |index| format!("s{set}a{index}"))
    }

    pub fn set_playback_options(&mut self, speed: i32, pause_seconds: f64) {
        self.speed = match speed {
            1 => PlaybackSpeed::StepByStep,
            2 => PlaybackSpeed::PauseSeconds(pause_seconds),
            _ => PlaybackSpeed::Accelerated,
        };
        self.pause_seconds = pause_seconds;
    }

    pub fn playback_speed(&self) -> i32 {
        match self.speed {
            PlaybackSpeed::Accelerated => 0,
            PlaybackSpeed::StepByStep => 1,
            PlaybackSpeed::PauseSeconds(_) => 2,
        }
    }

    pub fn playback_pause_seconds(&self) -> f64 {
        self.pause_seconds
    }

    pub fn palette_bytes(&self) -> Vec<u8> {
        self.library.save_bytes()
    }

    pub fn set_bytes(&self, set: i32) -> Vec<u8> {
        index(set)
            .and_then(|set| self.library.set_bytes(set))
            .unwrap_or_default()
    }

    pub fn load_palette(&mut self, path: &str) -> bool {
        self.end_sessions();
        self.last_error.clear();

        let bytes = match std::fs::read(path) {
            Ok(bytes) => bytes,
            Err(err) => {
                self.last_error = err.to_string();
                return false;
            }
        };
        let (count, error) = self.library.load_bytes_partial(path, &bytes);
        if let Some(err) = error {
            self.last_error = err.to_string();
        }
        count > 0 || self.last_error.is_empty()
    }

    pub fn save_palette(&mut self, path: &str) -> bool {
        match self.library.save_path(path) {
            Ok(()) => true,
            Err(err) => {
                self.last_error = err.to_string();
                false
            }
        }
    }

    /// Replace the library with a droplet's embedded actions and return its
    /// options. A refused droplet leaves the library unchanged and names the
    /// problem in `last_error`.
    pub fn load_droplet(&mut self, text: &str) -> Option<crate::batch::BatchOptions> {
        self.end_sessions();
        self.last_error.clear();
        match crate::droplet::DropletSpec::from_json(text).and_then(|spec| spec.into_library()) {
            Ok((library, options)) => {
                self.library = library;
                Some(options)
            }
            Err(err) => {
                self.last_error = err.to_string();
                None
            }
        }
    }

    pub fn load_palette_bytes(&mut self, bytes: &[u8], source: &str, replace: bool) -> bool {
        self.end_sessions();
        self.last_error.clear();

        if replace {
            let (loaded, error) = self.library.load_bytes_partial(source, bytes);
            if let Some(err) = error {
                self.last_error = err.to_string();
            }
            loaded > 0 || self.last_error.is_empty()
        } else {
            match self.library.append_bytes(source, bytes) {
                Ok(()) => true,
                Err(err) => {
                    self.last_error = err.to_string();
                    false
                }
            }
        }
    }

    pub fn save_set(&mut self, set: i32, write: impl FnOnce(&[u8]) -> std::io::Result<()>) -> bool {
        let Some(bytes) = index(set).and_then(|set| self.library.set_bytes(set)) else {
            return false;
        };
        match write(&bytes) {
            Ok(()) => true,
            Err(err) => {
                self.last_error = err.to_string();
                false
            }
        }
    }

    pub fn reset_actions(&mut self, append: bool) {
        self.end_sessions();
        self.library.reset(if append {
            ResetMode::Append
        } else {
            ResetMode::Replace
        });
    }

    pub fn clear_actions(&mut self) {
        self.end_sessions();
        self.library.clear();
    }
}

fn playback_row(kind: &str) -> PlaybackRow {
    PlaybackRow {
        kind: kind.to_owned(),
        set: -1,
        action: -1,
        step: -1,
        ..Default::default()
    }
}
