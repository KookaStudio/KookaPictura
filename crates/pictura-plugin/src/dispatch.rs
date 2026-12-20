//! Selector routing and the Prepare/Start/Continue/Finish state machine.

use std::ffi::c_void;

use serde::{Deserialize, Serialize};

use crate::abi::*;
use crate::kind::PluginKind;
use crate::loader::{Plugin, ProcessOutcome, ProcessRequest};

const MAX_CONTINUE_PASSES: usize = 1024;

#[derive(Clone, Copy, Debug, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "kebab-case")]
pub enum SelectorRoute {
    Filter,
    FormatRead,
    FormatWrite,
    Import,
    Export,
    Automation,
    Extension,
    General,
}

impl SelectorRoute {
    pub fn for_kind(kind: PluginKind) -> Self {
        match kind {
            PluginKind::Filter => Self::Filter,
            PluginKind::Import => Self::Import,
            PluginKind::Export => Self::Export,
            PluginKind::Format => Self::FormatRead,
            PluginKind::Automation => Self::Automation,
            PluginKind::Extension => Self::Extension,
            PluginKind::General
            | PluginKind::ColorPicker
            | PluginKind::Parser
            | PluginKind::Selection => Self::General,
        }
    }

    pub fn steps(self) -> &'static [u32] {
        match self {
            Self::Filter => &[
                OP_SEL_FILTER_PREPARE,
                OP_SEL_FILTER_START,
                OP_SEL_FILTER_CONTINUE,
                OP_SEL_FILTER_FINISH,
            ],
            Self::FormatRead => &[
                OP_SEL_FORMAT_READ_PREPARE,
                OP_SEL_FORMAT_READ_START,
                OP_SEL_FORMAT_READ_CONTINUE,
                OP_SEL_FORMAT_READ_FINISH,
            ],
            Self::FormatWrite => &[
                OP_SEL_FORMAT_WRITE_PREPARE,
                OP_SEL_FORMAT_WRITE_START,
                OP_SEL_FORMAT_WRITE_CONTINUE,
                OP_SEL_FORMAT_WRITE_FINISH,
            ],
            Self::Import => &[OP_SEL_IMPORT],
            Self::Export => &[OP_SEL_EXPORT],
            Self::Automation => &[OP_SEL_AUTOMATION],
            Self::Extension => &[OP_SEL_EXTENSION],
            Self::General => &[OP_SEL_GENERAL],
        }
    }

    pub fn is_multi_pass(self) -> bool {
        matches!(self, Self::Filter | Self::FormatRead | Self::FormatWrite)
    }
}

#[derive(Clone, Debug, PartialEq, Eq, Serialize)]
pub struct DispatchOutcome {
    pub status: u32,
    pub flags: u32,
    pub message: String,
    pub selectors: Vec<u32>,
}

impl DispatchOutcome {
    pub fn is_ok(&self) -> bool {
        self.status == OP_OK
    }

    pub fn from_process(outcome: ProcessOutcome, selectors: Vec<u32>) -> Self {
        Self {
            status: outcome.status,
            flags: outcome.flags,
            message: outcome.message,
            selectors,
        }
    }
}

pub fn validate_roi(roi: OpRect) -> Result<(), u32> {
    if roi.is_empty() {
        Err(OP_ERR_INVALID_ARG)
    } else {
        Ok(())
    }
}

/// Runs a route through the plug-in. Format and filter routes always pass
/// through Prepare, Start, Continue and Finish; Start may request further
/// Continue passes with `OP_RESULT_NEEDS_ANOTHER_PASS`.
pub fn dispatch_route(
    plugin: &mut dyn Plugin,
    route: SelectorRoute,
    doc: u64,
    layer: u64,
    roi: OpRect,
    params: *mut c_void,
) -> DispatchOutcome {
    if route == SelectorRoute::Filter {
        if let Err(status) = validate_roi(roi) {
            return DispatchOutcome {
                status,
                flags: 0,
                message: "empty ROI".into(),
                selectors: Vec::new(),
            };
        }
    }
    if !route.is_multi_pass() {
        let selector = route.steps()[0];
        let request = ProcessRequest {
            selector,
            doc,
            layer,
            roi,
            params,
        };
        let outcome = plugin.process(&request);
        return DispatchOutcome::from_process(outcome, vec![selector]);
    }
    let steps = route.steps();
    let mut selectors = Vec::new();
    let mut last_message = String::new();
    let mut call = |selector: u32| {
        selectors.push(selector);
        let request = ProcessRequest {
            selector,
            doc,
            layer,
            roi,
            params,
        };
        plugin.process(&request)
    };
    let prepare = call(steps[0]);
    if !prepare.is_ok() {
        return DispatchOutcome::from_process(prepare, selectors);
    }
    if !prepare.message.is_empty() {
        last_message = prepare.message;
    }
    let start = call(steps[1]);
    if !start.is_ok() {
        return DispatchOutcome::from_process(start, selectors);
    }
    if !start.message.is_empty() {
        last_message = start.message;
    }
    let _start_requested_more = start.flags & OP_RESULT_NEEDS_ANOTHER_PASS != 0;
    let mut passes = 0usize;
    loop {
        let cont = call(steps[2]);
        if !cont.is_ok() {
            return DispatchOutcome::from_process(cont, selectors);
        }
        if !cont.message.is_empty() {
            last_message = cont.message;
        }
        let needs_more = cont.flags & OP_RESULT_NEEDS_ANOTHER_PASS != 0;
        passes += 1;
        if !needs_more {
            break;
        }
        if passes >= MAX_CONTINUE_PASSES {
            return DispatchOutcome {
                status: OP_ERR_HOST,
                flags: OP_RESULT_NEEDS_ANOTHER_PASS,
                message: "plug-in requested too many continue passes".into(),
                selectors,
            };
        }
    }
    let finish = call(steps[3]);
    let mut outcome = DispatchOutcome::from_process(finish, selectors);
    if outcome.message.is_empty() && !last_message.is_empty() {
        outcome.message = last_message;
    }
    outcome
}

pub fn dispatch_about(plugin: &mut dyn Plugin, doc: u64, layer: u64) -> DispatchOutcome {
    let request = ProcessRequest {
        selector: OP_SEL_ABOUT,
        doc,
        layer,
        roi: OpRect::new(0, 0, 1, 1),
        params: std::ptr::null_mut(),
    };
    let outcome = plugin.process(&request);
    DispatchOutcome::from_process(outcome, vec![OP_SEL_ABOUT])
}

/// Host-side convention for a format plug-in's byte buffer. The plug-in
/// receives a pointer to this struct in `OpProcessRequest.params`.
#[repr(C)]
#[derive(Debug)]
pub struct FormatIo {
    pub struct_size: usize,
    pub data: *mut u8,
    pub len: usize,
    pub capacity: usize,
}

impl FormatIo {
    pub fn new(data: &mut [u8]) -> Self {
        Self {
            struct_size: std::mem::size_of::<Self>(),
            data: data.as_mut_ptr(),
            len: 0,
            capacity: data.len(),
        }
    }
}

pub fn dispatch_format_io(
    plugin: &mut dyn Plugin,
    route: SelectorRoute,
    doc: u64,
    layer: u64,
    io: &mut FormatIo,
) -> DispatchOutcome {
    dispatch_route(
        plugin,
        route,
        doc,
        layer,
        OpRect::new(0, 0, 1, 1),
        io as *mut FormatIo as *mut c_void,
    )
}
