use super::{ffi::ScriptActionNodeRow, q};
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;

impl super::ffi::ActionsEngine {
    pub fn snapshot(&self) -> Vec<ScriptActionNodeRow> {
        self.rust()
            .engine
            .snapshot()
            .into_iter()
            .map(Into::into)
            .collect()
    }

    pub fn last_error(&self) -> QString {
        QString::from(self.rust().engine.last_error())
    }

    pub fn recording(&self) -> bool {
        self.rust().engine.recording()
    }

    pub fn playback_active(&self) -> bool {
        self.rust().engine.playback_active()
    }

    pub fn allow_tool_recording(&self) -> bool {
        self.rust().engine.allow_tool_recording()
    }
}

impl From<pictura_script::engine::ActionNodeRow> for super::ffi::ScriptActionNodeRow {
    fn from(row: pictura_script::engine::ActionNodeRow) -> Self {
        Self {
            id: q(&row.id),
            parent_id: q(&row.parent_id),
            kind: q(&row.kind),
            name: q(&row.name),
            enabled: row.enabled,
            modal: q(&row.modal),
            color: row.color,
            function_key: q(&row.function_key),
            step_index: row.step_index,
            can_expand: row.can_expand,
            dialog_options: row.dialog_options,
            step_kind: q(&row.step_kind),
            command_id: q(&row.command_id),
            message: q(&row.message),
            allow_continue: row.allow_continue,
            condition: q(&row.condition),
            then_action: q(&row.then_action),
            else_action: q(&row.else_action),
            path: q(&row.path),
            params_json: q(&row.params_json),
            function_key_number: row.function_key_number,
            function_shift: row.function_shift,
            function_ctrl: row.function_ctrl,
        }
    }
}

impl From<pictura_script::engine::PlaybackRow> for super::ffi::ScriptPlaybackRow {
    fn from(row: pictura_script::engine::PlaybackRow) -> Self {
        Self {
            kind: q(&row.kind),
            set: row.set,
            action: row.action,
            step: row.step,
            command: q(&row.command),
            params_json: q(&row.params_json),
            modal: row.modal,
            message: q(&row.message),
            allow_continue: row.allow_continue,
            path: q(&row.path),
            error: q(&row.error),
        }
    }
}
