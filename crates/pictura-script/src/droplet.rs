//! Droplets (File > Automate > Create Droplet): the `.opd` descriptor, a
//! self-contained copy of an action plus its Batch options, and the `.desktop`
//! launcher entry that runs one.

use std::collections::HashSet;

use serde::{Deserialize, Serialize};
use serde_json::Value;

use crate::action::{ActionSet, FunctionKey, StepKind};
use crate::batch::{
    action_reaches_command, find_action, validate_outputs, BatchDestination, BatchError,
    BatchOptions, BatchSource, SAVE_AS_COMMAND,
};
use crate::library::ActionLibrary;

pub const FORMAT: &str = "kooka-pictura-droplet";
pub const VERSION: u64 = 1;
const SAVE_COMMAND: &str = "file.save";

/// The `.opd` file. `options` names the set and action to play in `actions`.
#[derive(Clone, Debug, PartialEq, Serialize, Deserialize)]
#[serde(rename_all = "camelCase")]
pub struct DropletSpec {
    pub format: String,
    pub version: u64,
    pub name: String,
    pub options: BatchOptions,
    pub actions: ActionSet,
}

/// Why a droplet cannot be created, read, or launched.
#[derive(Debug, thiserror::Error)]
pub enum DropletError {
    #[error("This file is not a Kooka Pictura droplet.")]
    NotADroplet,
    #[error(
        "This droplet uses format version {0}, which this version of Kooka Pictura cannot read."
    )]
    UnsupportedVersion(u64),
    #[error("The droplet is damaged: {0}")]
    Malformed(serde_json::Error),
    #[error(transparent)]
    Batch(#[from] BatchError),
    #[error(
        "With destination None, the action must contain a Save or Save As step. A droplet closes each file, so unsaved results would be lost."
    )]
    NoSaveStep,
    #[error("A launcher path cannot contain a line break or other control character.")]
    ControlCharacter,
}

/// Refuse droplet options that cannot run against `library`.
pub fn validate(options: &BatchOptions, library: &ActionLibrary) -> Result<(), DropletError> {
    validate_outputs(options, library)?;
    if options.destination == BatchDestination::None {
        let saves =
            find_action(library, &options.set, &options.action).is_some_and(|(set, action)| {
                [SAVE_COMMAND, SAVE_AS_COMMAND]
                    .iter()
                    .any(|command| action_reaches_command(library, set, action, command))
            });
        if !saves {
            return Err(DropletError::NoSaveStep);
        }
    }
    Ok(())
}

impl DropletSpec {
    /// Copy the chosen action, and those it plays, out of `library`.
    pub fn create(
        name: &str,
        options: &BatchOptions,
        library: &ActionLibrary,
    ) -> Result<Self, DropletError> {
        validate(options, library)?;
        let set = find_action(library, &options.set, &options.action)
            .and_then(|(set, _)| library.set(set))
            .ok_or_else(|| BatchError::MissingAction {
                set: options.set.clone(),
                action: options.action.clone(),
            })?;
        Ok(Self {
            format: FORMAT.into(),
            version: VERSION,
            name: name.into(),
            options: BatchOptions {
                source: BatchSource::Folder,
                source_folder: String::new(),
                ..options.clone()
            },
            actions: reachable_subset(set, &options.action),
        })
    }

    pub fn from_json(text: &str) -> Result<Self, DropletError> {
        let value: Value = serde_json::from_str(text).map_err(|_| DropletError::NotADroplet)?;
        if value.get("format").and_then(Value::as_str) != Some(FORMAT) {
            return Err(DropletError::NotADroplet);
        }
        match value.get("version").and_then(Value::as_u64) {
            Some(VERSION) => {}
            Some(other) => return Err(DropletError::UnsupportedVersion(other)),
            None => return Err(DropletError::NotADroplet),
        }
        serde_json::from_value(value).map_err(DropletError::Malformed)
    }

    pub fn to_json(&self) -> String {
        let mut text = serde_json::to_string_pretty(self).unwrap_or_default();
        text.push('\n');
        text
    }

    /// The library and options a run uses, once they are known to be runnable.
    pub fn into_library(self) -> Result<(ActionLibrary, BatchOptions), DropletError> {
        let library = ActionLibrary::from_sets(vec![self.actions]);
        validate(&self.options, &library)?;
        Ok((library, self.options))
    }
}

/// `set` reduced to `action` and every action its steps name, in set order.
/// Function keys are dropped: a droplet must not shadow a shortcut.
fn reachable_subset(set: &ActionSet, action: &str) -> ActionSet {
    let mut wanted = HashSet::new();
    let mut pending = vec![action];
    while let Some(name) = pending.pop() {
        if !wanted.insert(name) {
            continue;
        }
        let steps = set.action(name).map_or(&[][..], |action| &action.steps);
        for step in steps {
            match step.kind() {
                StepKind::Play { action } => pending.push(action),
                StepKind::Conditional {
                    then_action,
                    else_action,
                    ..
                } => pending.extend(
                    [then_action, else_action]
                        .into_iter()
                        .flatten()
                        .map(|name| name.as_str()),
                ),
                _ => {}
            }
        }
    }
    let mut subset = ActionSet::new(set.name.clone());
    subset.actions = set
        .actions
        .iter()
        .filter(|action| wanted.contains(action.name.as_str()))
        .cloned()
        .collect();
    for action in &mut subset.actions {
        action.function_key = FunctionKey::NONE;
    }
    subset
}

/// The `.desktop` entry that runs the droplet at `droplet_path` over the files
/// dropped on it. Both paths must be absolute.
pub fn desktop_entry(
    name: &str,
    program: &str,
    droplet_path: &str,
) -> Result<String, DropletError> {
    if [program, droplet_path]
        .iter()
        .any(|path| path.contains(char::is_control))
    {
        return Err(DropletError::ControlCharacter);
    }
    let name: String = name
        .chars()
        .map(|c| if c.is_control() { ' ' } else { c })
        .collect();
    let exec = format!(
        "{} --droplet {} %F",
        exec_argument(program),
        exec_argument(droplet_path)
    );
    Ok(format!(
        "[Desktop Entry]\n\
         Type=Application\n\
         Name={}\n\
         Comment=Kooka Pictura droplet\n\
         Exec={}\n\
         Icon=pictura\n\
         Terminal=false\n\
         MimeType=image/vnd.adobe.photoshop;image/png;image/jpeg;image/tiff;inode/directory;\n",
        string_value(&name),
        string_value(&exec),
    ))
}

/// One quoted `Exec` argument (Desktop Entry Specification, "The Exec key").
fn exec_argument(argument: &str) -> String {
    let mut out = String::from("\"");
    for c in argument.chars() {
        match c {
            '"' | '`' | '$' | '\\' => out.extend(['\\', c]),
            '%' => out.push_str("%%"),
            _ => out.push(c),
        }
    }
    out.push('"');
    out
}

/// The string escape every value gets, applied after the `Exec` quoting.
fn string_value(value: &str) -> String {
    value.replace('\\', "\\\\")
}

#[cfg(test)]
mod tests;
