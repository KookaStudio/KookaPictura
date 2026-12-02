use super::{validate_edits, Edit, Reply, Request, MAX_REPLY_BYTES, MAX_SOURCE_BYTES, VERSION};
use rquickjs::{CatchResultExt, CaughtError, Context, Function, Runtime, Value};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::Arc;
use std::time::{Duration, Instant};

const BOOTSTRAP: &str = include_str!("bootstrap.js");

fn script_source(source: &str) -> Result<String, String> {
    let source = source.strip_prefix('\u{feff}').unwrap_or(source);
    let mut prepared = String::with_capacity(source.len());
    let mut allow_target = true;
    for line in source.split_inclusive('\n') {
        let trimmed = line.trim();
        if let Some(directive) = trimmed.strip_prefix('#').filter(|_| allow_target) {
            if allow_target && matches!(directive, "target photoshop" | "target \"photoshop\"") {
                prepared.push('\n');
                allow_target = false;
                continue;
            }
            let name = directive.split_whitespace().next().unwrap_or("");
            return Err(format!("Unsupported JSX directive #{name}"));
        }
        allow_target &= trimmed.is_empty() || trimmed.starts_with("//");
        prepared.push_str(line);
    }
    Ok(prepared)
}

pub fn evaluate(request: &Request, limit: Duration) -> Reply {
    if request.version != VERSION || request.source.len() > MAX_SOURCE_BYTES {
        return Reply::error("Unsupported script request version or source size");
    }
    let source = match script_source(&request.source) {
        Ok(source) => source,
        Err(error) => return Reply::error(error),
    };
    match evaluate_source(request, &source, limit) {
        Ok(edits) if validate_edits(&edits) => Reply::Success { edits },
        Ok(_) => Reply::error("Invalid script edit journal"),
        Err(error) => Reply::error(error),
    }
}

fn late_jsx_directive(source: &str) -> Option<&str> {
    source.lines().find_map(|line| {
        let directive = line.trim_start().strip_prefix('#')?;
        let name = directive.split(|c: char| !c.is_ascii_alphabetic()).next()?;
        matches!(
            name,
            "target" | "targetengine" | "include" | "includepath" | "script" | "strict"
        )
        .then_some(name)
    })
}

fn evaluate_source(request: &Request, source: &str, limit: Duration) -> Result<Vec<Edit>, String> {
    let started = Instant::now();
    let runtime = Runtime::new().map_err(|error| error.to_string())?;
    runtime.set_memory_limit(64 * 1024 * 1024);
    runtime.set_max_stack_size(256 * 1024);
    runtime.set_interrupt_handler(Some(Box::new(move || started.elapsed() >= limit)));
    let unhandled = Arc::new(AtomicUsize::new(0));
    let rejections = Arc::clone(&unhandled);
    runtime.set_host_promise_rejection_tracker(Some(Box::new(move |_, _, _, handled| {
        if handled {
            let _ = rejections.fetch_update(Ordering::Relaxed, Ordering::Relaxed, |count| {
                Some(count.saturating_sub(1))
            });
        } else {
            rejections.fetch_add(1, Ordering::Relaxed);
        }
    })));
    let context = Context::full(&runtime).map_err(|error| error.to_string())?;
    let document = serde_json::to_vec(&request.document).map_err(|error| error.to_string())?;
    let actions = serde_json::to_vec(&request.actions).map_err(|error| error.to_string())?;
    let journal = context.with(|ctx| {
        let run = || -> rquickjs::Result<String> {
            let install: Function = ctx.eval(BOOTSTRAP)?;
            let document = ctx.json_parse(document)?;
            let actions = ctx.json_parse(actions)?;
            let collect: Function = install.call((document, super::MAX_EDITS, actions))?;
            let result: Value<'_> = ctx.eval(source)?;
            if let Some(promise) = result.as_promise() {
                promise.finish::<Value<'_>>()?;
            }
            ctx.drain_jobs().map_err(|_| rquickjs::Error::Unknown)?;
            collect.call(())
        };
        run().catch(&ctx).map_err(|error| {
            let name = match &error {
                CaughtError::Exception(exception) => exception.get::<_, String>("name").ok(),
                _ => None,
            };
            (name, error.to_string())
        })
    });
    if started.elapsed() >= limit {
        return Err("Script timed out".into());
    }
    let journal = journal.map_err(|(name, error)| {
        if name.as_deref() == Some("SyntaxError") {
            if let Some(directive) = late_jsx_directive(source) {
                return format!("Unsupported JSX directive #{directive}");
            }
            if source.contains("/>") || source.contains("</") {
                return "Unsupported JSX construct: E4X XML literal".into();
            }
        }
        error
    })?;
    if unhandled.load(Ordering::Relaxed) != 0 {
        return Err("Script left an unhandled promise rejection".into());
    }
    if journal.len() > MAX_REPLY_BYTES / 2 {
        return Err("Script edit journal exceeds the protocol limit".into());
    }
    match serde_json::from_str(&journal).map_err(|error| error.to_string())? {
        Reply::Success { edits } => Ok(edits),
        Reply::Error { message } => Err(message),
    }
}
