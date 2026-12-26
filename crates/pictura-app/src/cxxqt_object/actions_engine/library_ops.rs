use core::pin::Pin;
use cxx_qt::CxxQtType;
use cxx_qt_lib::QString;

impl super::ffi::ActionsEngine {
    pub fn create_set(mut self: Pin<&mut Self>, name: &QString) -> i32 {
        let result = self.as_mut().engine_mut().create_set(&name.to_string());
        self.as_mut().changed();
        result
    }

    pub fn rename_set(self: Pin<&mut Self>, set: i32, name: &QString) -> bool {
        self.update(|engine| engine.rename_set(set, &name.to_string()))
    }

    pub fn delete_set(self: Pin<&mut Self>, set: i32) -> bool {
        self.update(|engine| engine.delete_set(set))
    }

    pub fn duplicate_set(mut self: Pin<&mut Self>, set: i32) -> i32 {
        let result = self.as_mut().engine_mut().duplicate_set(set);
        if result >= 0 {
            self.as_mut().changed();
        }
        result
    }

    pub fn move_set(self: Pin<&mut Self>, from: i32, to: i32) -> bool {
        self.update(|engine| engine.move_set(from, to))
    }

    pub fn create_action(mut self: Pin<&mut Self>, set: i32, name: &QString) -> i32 {
        let result = self
            .as_mut()
            .engine_mut()
            .create_action(set, &name.to_string());
        // The panel refreshes even on a duplicate name, but ignores a negative set.
        if set >= 0 {
            self.as_mut().changed();
        }
        result
    }

    pub fn rename_action(self: Pin<&mut Self>, set: i32, action: i32, name: &QString) -> bool {
        self.update(|engine| engine.rename_action(set, action, &name.to_string()))
    }

    pub fn delete_action(self: Pin<&mut Self>, set: i32, action: i32) -> bool {
        self.update(|engine| engine.delete_action(set, action))
    }

    pub fn duplicate_action(mut self: Pin<&mut Self>, set: i32, action: i32) -> i32 {
        let result = self.as_mut().engine_mut().duplicate_action(set, action);
        if result >= 0 {
            self.as_mut().changed();
        }
        result
    }

    pub fn move_action(
        self: Pin<&mut Self>,
        from_set: i32,
        action: i32,
        to_set: i32,
        to_index: i32,
    ) -> bool {
        self.update(|engine| engine.move_action(from_set, action, to_set, to_index))
    }

    pub fn set_action_color(self: Pin<&mut Self>, set: i32, action: i32, color: i32) -> bool {
        self.update(|engine| engine.set_action_color(set, action, color))
    }

    pub fn set_set_expanded(self: Pin<&mut Self>, set: i32, expanded: bool) -> bool {
        self.update(|engine| engine.set_set_expanded(set, expanded))
    }

    pub fn set_action_expanded(
        self: Pin<&mut Self>,
        set: i32,
        action: i32,
        expanded: bool,
    ) -> bool {
        self.update(|engine| engine.set_action_expanded(set, action, expanded))
    }

    pub fn assign_function_key(
        self: Pin<&mut Self>,
        set: i32,
        action: i32,
        number: i32,
        shift: bool,
        ctrl: bool,
    ) -> bool {
        self.update(|engine| engine.assign_function_key(set, action, number, shift, ctrl))
    }

    pub fn clear_function_key(self: Pin<&mut Self>, set: i32, action: i32) -> bool {
        self.update(|engine| engine.clear_function_key(set, action))
    }

    pub fn action_for_function_key(&self, number: i32, shift: bool, ctrl: bool) -> QString {
        QString::from(
            self.rust()
                .engine
                .action_for_function_key(number, shift, ctrl)
                .as_str(),
        )
    }

    pub fn set_windows_platform(mut self: Pin<&mut Self>, windows: bool) {
        self.as_mut().engine_mut().set_windows_platform(windows)
    }

    pub fn set_step_enabled(
        self: Pin<&mut Self>,
        set: i32,
        action: i32,
        step: i32,
        enabled: bool,
    ) -> bool {
        self.update(|engine| engine.set_step_enabled(set, action, step, enabled))
    }

    pub fn set_step_with_dialog(
        self: Pin<&mut Self>,
        set: i32,
        action: i32,
        step: i32,
        with_dialog: bool,
    ) -> bool {
        self.update(|engine| engine.set_step_with_dialog(set, action, step, with_dialog))
    }

    pub fn edit_step(
        self: Pin<&mut Self>,
        set: i32,
        action: i32,
        step: i32,
        params_json: &QString,
    ) -> bool {
        self.update(|engine| engine.edit_step(set, action, step, &params_json.to_string()))
    }

    pub fn upgrade_default_actions(self: Pin<&mut Self>, from_revision: i32) -> bool {
        self.update(|engine| engine.upgrade_default_actions(from_revision))
    }

    pub fn delete_step(self: Pin<&mut Self>, set: i32, action: i32, step: i32) -> bool {
        self.update(|engine| engine.delete_step(set, action, step))
    }

    pub fn move_step(self: Pin<&mut Self>, set: i32, action: i32, from: i32, to: i32) -> bool {
        self.update(|engine| engine.move_step(set, action, from, to))
    }

    pub fn duplicate_step(self: Pin<&mut Self>, set: i32, action: i32, step: i32) -> bool {
        self.update(|engine| engine.duplicate_step(set, action, step))
    }

    pub fn insert_stop(
        mut self: Pin<&mut Self>,
        set: i32,
        action: i32,
        at_index: i32,
        message: &QString,
        allow_continue: bool,
    ) -> i32 {
        let result = self.as_mut().engine_mut().insert_stop(
            set,
            action,
            at_index,
            &message.to_string(),
            allow_continue,
        );
        if result >= 0 {
            self.as_mut().changed();
        }
        result
    }

    pub fn insert_menu_item(
        mut self: Pin<&mut Self>,
        set: i32,
        action: i32,
        at_index: i32,
        command: &QString,
        params_json: &QString,
    ) -> i32 {
        let result = self.as_mut().engine_mut().insert_menu_item(
            set,
            action,
            at_index,
            &command.to_string(),
            &params_json.to_string(),
        );
        if result >= 0 {
            self.as_mut().changed();
        }
        result
    }

    pub fn insert_path(
        mut self: Pin<&mut Self>,
        set: i32,
        action: i32,
        at_index: i32,
        path: &QString,
    ) -> i32 {
        let result =
            self.as_mut()
                .engine_mut()
                .insert_path(set, action, at_index, &path.to_string());
        if result >= 0 {
            self.as_mut().changed();
        }
        result
    }

    #[allow(clippy::too_many_arguments)]
    pub fn insert_conditional(
        mut self: Pin<&mut Self>,
        set: i32,
        action: i32,
        at_index: i32,
        condition: &QString,
        mode: &QString,
        then_action: &QString,
        else_action: &QString,
    ) -> i32 {
        let result = self.as_mut().engine_mut().insert_conditional(
            set,
            action,
            at_index,
            &condition.to_string(),
            &mode.to_string(),
            &then_action.to_string(),
            &else_action.to_string(),
        );
        if result >= 0 {
            self.as_mut().changed();
        }
        result
    }
}
