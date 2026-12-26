use super::ffi::ScriptPlaybackRow;
use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;

impl super::ffi::ActionsEngine {
    pub fn set_allow_tool_recording(mut self: Pin<&mut Self>, allow: bool) {
        self.as_mut().engine_mut().set_allow_tool_recording(allow);
        self.as_mut().changed();
    }

    pub fn move_step_to(
        self: Pin<&mut Self>,
        from_set: i32,
        from_action: i32,
        from_step: i32,
        to_set: i32,
        to_action: i32,
        to_index: i32,
    ) -> bool {
        self.update(|engine| {
            engine.move_step_to(
                from_set,
                from_action,
                from_step,
                to_set,
                to_action,
                to_index,
            )
        })
    }

    pub fn record_start(
        self: Pin<&mut Self>,
        scope: i32,
        set: i32,
        action: i32,
        step: i32,
    ) -> bool {
        self.update(|engine| engine.record_start(scope, set, action, step))
    }

    pub fn record_stop(mut self: Pin<&mut Self>) {
        self.as_mut().engine_mut().record_stop();
        self.as_mut().changed();
    }

    pub fn record_command(self: Pin<&mut Self>, id: &QString, params_json: &QString) -> bool {
        self.update(|engine| engine.record_command(&id.to_string(), &params_json.to_string()))
    }

    pub fn reserve_command(mut self: Pin<&mut Self>, id: &QString, params_json: &QString) -> u64 {
        let result = self
            .as_mut()
            .engine_mut()
            .reserve_command(&id.to_string(), &params_json.to_string());
        if result != 0 {
            self.as_mut().changed();
        }
        result
    }

    pub fn resolve_command(mut self: Pin<&mut Self>, token: u64, saved: bool) {
        self.as_mut().engine_mut().resolve_command(token, saved);
        self.as_mut().changed();
    }

    pub fn record_tool_stroke(self: Pin<&mut Self>, payload_json: &QString) -> bool {
        self.update(|engine| engine.record_tool_stroke(&payload_json.to_string()))
    }

    pub fn play_start(self: Pin<&mut Self>, scope: i32, set: i32, action: i32, step: i32) -> bool {
        self.update(|engine| engine.play_start(scope, set, action, step))
    }

    pub fn play_next(mut self: Pin<&mut Self>) -> ScriptPlaybackRow {
        let (row, notify) = self.as_mut().engine_mut().play_next();
        if notify {
            self.as_mut().changed();
        }
        row.into()
    }

    pub fn play_continue(mut self: Pin<&mut Self>) {
        self.as_mut().engine_mut().play_continue()
    }

    pub fn play_cancel(mut self: Pin<&mut Self>) {
        self.as_mut().engine_mut().play_cancel();
        self.as_mut().changed();
    }

    pub fn set_document_facts(
        mut self: Pin<&mut Self>,
        present: bool,
        square: bool,
        mode: &QString,
        has_selection: bool,
    ) {
        self.as_mut().engine_mut().set_document_facts(
            present,
            square,
            &mode.to_string(),
            has_selection,
        )
    }

    pub fn conditional_branch(&self, set: i32, action: i32, step: i32) -> QString {
        QString::from(
            self.rust()
                .engine
                .conditional_branch(set, action, step)
                .as_str(),
        )
    }

    pub fn set_playback_options(mut self: Pin<&mut Self>, speed: i32, pause_seconds: f64) {
        self.as_mut()
            .engine_mut()
            .set_playback_options(speed, pause_seconds);
        self.as_mut().changed();
    }

    pub fn playback_speed(&self) -> i32 {
        self.rust().engine.playback_speed()
    }

    pub fn playback_pause_seconds(&self) -> f64 {
        self.rust().engine.playback_pause_seconds()
    }

    pub fn palette_bytes(&self) -> Vec<u8> {
        self.rust().engine.palette_bytes()
    }

    pub fn set_bytes(&self, set: i32) -> Vec<u8> {
        self.rust().engine.set_bytes(set)
    }

    pub fn load_palette(self: Pin<&mut Self>, path: &QString) -> bool {
        self.update(|engine| engine.load_palette(&path.to_string()))
    }

    pub fn save_palette(mut self: Pin<&mut Self>, path: &QString) -> bool {
        self.as_mut().engine_mut().save_palette(&path.to_string())
    }

    pub fn load_palette_bytes(
        self: Pin<&mut Self>,
        bytes: &[u8],
        source: &QString,
        replace: bool,
    ) -> bool {
        self.update(|engine| engine.load_palette_bytes(bytes, &source.to_string(), replace))
    }

    pub fn save_set(mut self: Pin<&mut Self>, path: &QString, set: i32) -> bool {
        self.as_mut().engine_mut().save_set(set, |bytes| {
            crate::cxxqt_object::helpers::safe_io::write_atomically(&path.to_string(), bytes, false)
        })
    }

    pub fn reset_actions(mut self: Pin<&mut Self>, append: bool) {
        self.as_mut().engine_mut().reset_actions(append);
        self.as_mut().changed();
    }

    pub fn clear_actions(mut self: Pin<&mut Self>) {
        self.as_mut().engine_mut().clear_actions();
        self.as_mut().changed();
    }
}
