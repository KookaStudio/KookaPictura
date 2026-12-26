//! Library, action, step, and function-key operations.

use super::{index, ActionsEngine};
use crate::{
    action::{ActionColor, ActionStep, Condition, FunctionKey, Platform, StepKind},
    command::{CommandId, CommandParams},
    ActionError,
};

impl ActionsEngine {
    pub fn create_set(&mut self, name: &str) -> i32 {
        self.last_error.clear();
        self.library.create_set(name) as i32
    }

    pub fn rename_set(&mut self, set: i32, name: &str) -> bool {
        index(set).is_some_and(|set| self.library.rename_set(set, name))
    }

    pub fn delete_set(&mut self, set: i32) -> bool {
        index(set).is_some_and(|set| self.library.delete_set(set))
    }

    pub fn duplicate_set(&mut self, set: i32) -> i32 {
        index(set)
            .and_then(|set| self.library.duplicate_set(set))
            .map_or(-1, |index| index as i32)
    }

    pub fn move_set(&mut self, from: i32, to: i32) -> bool {
        match (index(from), index(to)) {
            (Some(from), Some(to)) => self.library.move_set(from, to),
            _ => false,
        }
    }

    pub fn create_action(&mut self, set: i32, name: &str) -> i32 {
        let Some(set) = index(set) else {
            return -1;
        };
        match self.library.create_action(set, name) {
            Ok(index) => index as i32,
            Err(err) => {
                self.last_error = err.to_string();
                -1
            }
        }
    }

    pub fn rename_action(&mut self, set: i32, action: i32, name: &str) -> bool {
        match (index(set), index(action)) {
            (Some(set), Some(action)) => self
                .library
                .rename_action(set, action, name)
                .unwrap_or(false),
            _ => false,
        }
    }

    pub fn delete_action(&mut self, set: i32, action: i32) -> bool {
        let Some(set) = index(set) else {
            return false;
        };
        let Some(action) = index(action) else {
            return false;
        };
        match self.library.delete_action(set, action) {
            Ok(changed) => changed,
            Err(err) => {
                self.last_error = err.to_string();
                false
            }
        }
    }

    pub fn duplicate_action(&mut self, set: i32, action: i32) -> i32 {
        match (index(set), index(action)) {
            (Some(set), Some(action)) => self
                .library
                .duplicate_action(set, action)
                .map_or(-1, |index| index as i32),
            _ => -1,
        }
    }

    pub fn move_action(&mut self, from_set: i32, action: i32, to_set: i32, to_index: i32) -> bool {
        match (
            index(from_set),
            index(action),
            index(to_set),
            index(to_index),
        ) {
            (Some(from_set), Some(action), Some(to_set), Some(to_index)) => {
                match self.library.move_action(from_set, action, to_set, to_index) {
                    Ok(changed) => changed,
                    Err(err) => {
                        self.last_error = err.to_string();
                        false
                    }
                }
            }
            _ => false,
        }
    }

    pub fn set_action_color(&mut self, set: i32, action: i32, color: i32) -> bool {
        match (index(set), index(action), u16::try_from(color)) {
            (Some(set), Some(action), Ok(color)) => {
                self.library
                    .set_action_color(set, action, ActionColor(color))
            }
            _ => false,
        }
    }

    pub fn set_set_expanded(&mut self, set: i32, expanded: bool) -> bool {
        index(set).is_some_and(|set| self.library.set_set_expanded(set, expanded))
    }

    pub fn set_action_expanded(&mut self, set: i32, action: i32, expanded: bool) -> bool {
        match (index(set), index(action)) {
            (Some(set), Some(action)) => self.library.set_action_expanded(set, action, expanded),
            _ => false,
        }
    }

    pub fn assign_function_key(
        &mut self,
        set: i32,
        action: i32,
        number: i32,
        shift: bool,
        ctrl: bool,
    ) -> bool {
        let (Some(set), Some(action), Ok(number)) =
            (index(set), index(action), u16::try_from(number))
        else {
            return false;
        };
        let key = FunctionKey::new(number, shift, ctrl);
        if key.is_assigned() && !key.is_allowed_on(self.platform) {
            self.last_error = ActionError::FunctionKeyUnavailable(key.display()).to_string();
            return false;
        }
        if key.is_assigned() {
            match owner_of(&self.library, key) {
                Some(owner) if owner != (set, action) => {
                    self.last_error = ActionError::FunctionKeyTaken(key.display()).to_string();
                    return false;
                }
                _ => {}
            }
        }
        let Some(target) = self.library.action_mut(set, action) else {
            return false;
        };
        target.function_key = key;
        self.last_error.clear();
        true
    }

    pub fn clear_function_key(&mut self, set: i32, action: i32) -> bool {
        match (index(set), index(action)) {
            (Some(set), Some(action)) => match self.library.action_mut(set, action) {
                Some(target) => {
                    target.function_key = FunctionKey::NONE;
                    true
                }
                None => false,
            },
            _ => false,
        }
    }

    pub fn action_for_function_key(&self, number: i32, shift: bool, ctrl: bool) -> String {
        let Ok(number) = u16::try_from(number) else {
            return String::new();
        };
        owner_of(&self.library, FunctionKey::new(number, shift, ctrl))
            .and_then(|(set, action)| self.library.action(set, action))
            .map_or_else(String::new, |action| action.name.clone())
    }

    pub fn set_windows_platform(&mut self, windows: bool) {
        self.platform = if windows {
            Platform::Windows
        } else {
            Platform::Linux
        };
    }

    pub fn set_step_enabled(&mut self, set: i32, action: i32, step: i32, enabled: bool) -> bool {
        match (index(set), index(action), index(step)) {
            (Some(set), Some(action), Some(step)) => {
                self.library.set_step_enabled(set, action, step, enabled)
            }
            _ => false,
        }
    }

    pub fn set_step_with_dialog(
        &mut self,
        set: i32,
        action: i32,
        step: i32,
        with_dialog: bool,
    ) -> bool {
        match (index(set), index(action), index(step)) {
            (Some(set), Some(action), Some(step)) => {
                self.library
                    .set_step_with_dialog(set, action, step, with_dialog)
            }
            _ => false,
        }
    }

    pub fn edit_step(&mut self, set: i32, action: i32, step: i32, params_json: &str) -> bool {
        let params = match CommandParams::from_json(params_json) {
            Ok(params) => params,
            Err(err) => {
                self.last_error = err.to_string();
                return false;
            }
        };
        match (index(set), index(action), index(step)) {
            (Some(set), Some(action), Some(step)) => {
                self.library.set_step_params(set, action, step, params)
            }
            _ => false,
        }
    }

    pub fn upgrade_default_actions(&mut self, from_revision: i32) -> bool {
        self.library
            .upgrade_default_actions(u32::try_from(from_revision).unwrap_or(0))
    }

    pub fn delete_step(&mut self, set: i32, action: i32, step: i32) -> bool {
        match (index(set), index(action), index(step)) {
            (Some(set), Some(action), Some(step)) => self.library.delete_step(set, action, step),
            _ => false,
        }
    }

    pub fn move_step(&mut self, set: i32, action: i32, from: i32, to: i32) -> bool {
        match (index(set), index(action), index(from), index(to)) {
            (Some(set), Some(action), Some(from), Some(to)) => {
                self.library.move_step(set, action, from, to)
            }
            _ => false,
        }
    }

    pub fn duplicate_step(&mut self, set: i32, action: i32, step: i32) -> bool {
        match (index(set), index(action), index(step)) {
            (Some(set), Some(action), Some(step)) => self.library.duplicate_step(set, action, step),
            _ => false,
        }
    }

    pub fn insert_stop(
        &mut self,
        set: i32,
        action: i32,
        at_index: i32,
        message: &str,
        allow_continue: bool,
    ) -> i32 {
        match (index(set), index(action)) {
            (Some(set), Some(action)) => {
                let at = insert_index(&self.library, set, action, at_index);
                let outcome = self
                    .library
                    .insert_stop(set, action, message, allow_continue);
                outcome
                    .map(|inserted| move_inserted(&mut self.library, set, action, inserted, at))
                    .map_or(-1, |index| index as i32)
            }
            _ => -1,
        }
    }

    pub fn insert_menu_item(
        &mut self,
        set: i32,
        action: i32,
        at_index: i32,
        command: &str,
        params_json: &str,
    ) -> i32 {
        let params = match CommandParams::from_json(params_json) {
            Ok(params) => params,
            Err(err) => {
                self.last_error = err.to_string();
                return -1;
            }
        };
        match (index(set), index(action)) {
            (Some(set), Some(action)) => {
                let at = insert_index(&self.library, set, action, at_index);
                let outcome =
                    self.library
                        .insert_menu_item(set, action, CommandId::new(command), params);
                outcome
                    .map(|inserted| move_inserted(&mut self.library, set, action, inserted, at))
                    .map_or(-1, |index| index as i32)
            }
            _ => -1,
        }
    }

    pub fn insert_path(&mut self, set: i32, action: i32, at_index: i32, path: &str) -> i32 {
        match (index(set), index(action)) {
            (Some(set), Some(action)) => {
                let at = insert_index(&self.library, set, action, at_index);
                let steps = self
                    .library
                    .action(set, action)
                    .map_or(0, |action| action.steps.len());
                if at >= steps {
                    self.library
                        .insert_path(set, action, path)
                        .map_or(-1, |index| index as i32)
                } else {
                    let mut step = ActionStep::new(StepKind::InsertPath {
                        path: path.to_owned(),
                    });
                    step.display_name = "Insert Path".into();
                    let outcome = self.library.add_step(set, action, step);
                    outcome
                        .map(|inserted| move_inserted(&mut self.library, set, action, inserted, at))
                        .map_or(-1, |index| index as i32)
                }
            }
            _ => -1,
        }
    }

    #[allow(clippy::too_many_arguments)]
    pub fn insert_conditional(
        &mut self,
        set: i32,
        action: i32,
        at_index: i32,
        condition: &str,
        mode: &str,
        then_action: &str,
        else_action: &str,
    ) -> i32 {
        let condition = match condition {
            "mode" => Condition::DocumentMode(mode.to_owned()),
            "selection" => Condition::DocumentHasSelection,
            _ => Condition::DocumentIsSquare,
        };
        let then_action = optional_name(then_action);
        let else_action = optional_name(else_action);
        match (index(set), index(action)) {
            (Some(set), Some(action)) => {
                let at = insert_index(&self.library, set, action, at_index);
                let outcome = self.library.insert_conditional(
                    set,
                    action,
                    condition,
                    then_action,
                    else_action,
                );
                outcome
                    .map(|inserted| move_inserted(&mut self.library, set, action, inserted, at))
                    .map_or_else(
                        |err| {
                            self.last_error = err.to_string();
                            -1
                        },
                        |index| index as i32,
                    )
            }
            _ => -1,
        }
    }
}

fn move_inserted(
    library: &mut crate::ActionLibrary,
    set: usize,
    action: usize,
    inserted: usize,
    at: usize,
) -> usize {
    let target = at.min(inserted);
    if target < inserted && library.move_step(set, action, inserted, target) {
        target
    } else {
        inserted
    }
}

fn insert_index(library: &crate::ActionLibrary, set: usize, action: usize, index: i32) -> usize {
    if index < 0 {
        library
            .action(set, action)
            .map_or(0, |action| action.steps.len())
    } else {
        index as usize
    }
}

fn optional_name(value: &str) -> Option<String> {
    (!value.is_empty()).then(|| value.to_owned())
}

fn owner_of(library: &crate::ActionLibrary, key: FunctionKey) -> Option<(usize, usize)> {
    if !key.is_assigned() {
        return None;
    }
    for (set_index, set) in library.sets().iter().enumerate() {
        for (action_index, action) in set.actions.iter().enumerate() {
            if action.function_key == key {
                return Some((set_index, action_index));
            }
        }
    }
    None
}
