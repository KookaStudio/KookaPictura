//! Versioned protocol for the single-use scripting helper. The editor must
//! validate replies independently before applying them to its document.

mod runtime;
#[cfg(target_os = "linux")]
mod sandbox;
#[cfg(test)]
mod tests;

pub use runtime::evaluate;

use serde::{Deserialize, Serialize};
use std::io::{self, Read, Write};
use std::time::Duration;

pub const VERSION: u32 = 1;
pub const MAX_SOURCE_BYTES: usize = 256 * 1024;
pub const MAX_REQUEST_BYTES: usize = 2 * 1024 * 1024;
pub const MAX_REPLY_BYTES: usize = 128 * 1024;
pub const MAX_EDITS: usize = 256;
pub const MAX_LAYER_NAME_BYTES: usize = 1024;
pub const EXECUTION_LIMIT: Duration = Duration::from_secs(30);

#[derive(Debug, Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
pub struct Request {
    pub version: u32,
    pub source: String,
    pub document: Option<DocumentSnapshot>,
    pub actions: Vec<NamedAction>,
}

#[derive(Debug, Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
pub struct NamedAction {
    pub set: String,
    pub name: String,
    pub count: usize,
}

#[derive(Debug, Deserialize, Serialize)]
#[serde(rename_all = "camelCase", deny_unknown_fields)]
pub struct DocumentSnapshot {
    pub width: u32,
    pub height: u32,
    pub active_layer: Option<LayerSnapshot>,
}

#[derive(Debug, Deserialize, Serialize)]
#[serde(deny_unknown_fields)]
pub struct LayerSnapshot {
    pub name: String,
    pub opacity: f64,
    pub visible: bool,
}

#[derive(Debug, Deserialize, Serialize, PartialEq)]
#[serde(tag = "op", rename_all = "snake_case", deny_unknown_fields)]
pub enum Edit {
    Rename { name: String },
    Opacity { percent: f64 },
    Visible { visible: bool },
    Action { event: String },
}

#[derive(Debug, Deserialize, Serialize)]
#[serde(tag = "status", rename_all = "snake_case", deny_unknown_fields)]
pub enum Reply {
    Success { edits: Vec<Edit> },
    Error { message: String },
}

impl Reply {
    pub fn error(message: impl Into<String>) -> Self {
        let message = message.into().chars().take(1024).collect();
        Self::Error { message }
    }
}

/// Deliberately narrower than the Actions catalogue. Only this event with an
/// empty descriptor is admitted by this protocol version.
pub fn allows_action(event: &str) -> bool {
    crate::command::command_id_for_event(event, &crate::command::CommandParams::new())
        == Some("layer.hide.layers")
}

pub fn validate_edits(edits: &[Edit]) -> bool {
    edits.len() <= MAX_EDITS
        && edits.iter().all(|edit| match edit {
            Edit::Rename { name } => {
                !name.trim().is_empty()
                    && name.len() <= MAX_LAYER_NAME_BYTES
                    && !name.contains('\0')
            }
            Edit::Opacity { percent } => (0.0..=100.0).contains(percent),
            Edit::Visible { .. } => true,
            Edit::Action { event } => allows_action(event),
        })
}

fn reply_to_input(mut input: impl Read) -> Reply {
    let mut bytes = Vec::new();
    if input
        .by_ref()
        .take(MAX_REQUEST_BYTES as u64 + 1)
        .read_to_end(&mut bytes)
        .is_err()
        || bytes.len() > MAX_REQUEST_BYTES
    {
        return Reply::error("Script request exceeds the protocol limit");
    }
    match serde_json::from_slice::<Request>(&bytes) {
        Ok(request) => evaluate(&request, EXECUTION_LIMIT),
        Err(_) => Reply::error("Invalid script request"),
    }
}

#[cfg(any(target_os = "linux", test))]
fn isolated_request<R: Read>(result: io::Result<()>, input: impl FnOnce() -> R) -> Reply {
    match result {
        Ok(()) => reply_to_input(input()),
        Err(error) => Reply::error(format!("Script isolation unavailable: {error}")),
    }
}

pub fn run_helper() -> i32 {
    #[cfg(target_os = "linux")]
    let reply = isolated_request(
        sandbox::restrict().and_then(|()| sandbox::verify_io_denied()),
        || io::stdin().lock(),
    );
    #[cfg(not(target_os = "linux"))]
    let reply = Reply::error("Script isolation is unavailable on this platform");

    let Ok(bytes) = serde_json::to_vec(&reply) else {
        return 1;
    };
    if bytes.len() > MAX_REPLY_BYTES {
        return 1;
    }
    // The helper returns through the C++ main, which does not flush Rust I/O.
    let mut output = io::stdout().lock();
    let result = output.write_all(&bytes).and_then(|()| output.flush());
    i32::from(result.is_err())
}
