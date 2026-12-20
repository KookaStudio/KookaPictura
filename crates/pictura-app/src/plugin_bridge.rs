//! Process-wide native plug-in service behind the Qt shell.
//!
//! The Qt window configures one `PluginManager` from the Plug-ins folder and
//! the Additional Plug-ins Folder preference. Snapshots and actions cross the
//! bridge as JSON so the C++ model mirrors one serde shape.

use std::collections::BTreeSet;
use std::path::Path;
use std::sync::{Mutex, OnceLock};

use pictura_plugin::abi::OpRect;
use pictura_plugin::dispatch::SelectorRoute;
use pictura_plugin::{HostCaps, PluginManager};
use serde_json::json;

struct Service {
    manager: PluginManager,
    root: String,
    additional: String,
    disabled: BTreeSet<String>,
}

static SERVICE: OnceLock<Mutex<Option<Service>>> = OnceLock::new();

fn service() -> &'static Mutex<Option<Service>> {
    SERVICE.get_or_init(|| Mutex::new(None))
}

fn parse_disabled(disabled: &str) -> BTreeSet<String> {
    disabled
        .lines()
        .map(str::trim)
        .filter(|line| !line.is_empty())
        .map(str::to_owned)
        .collect()
}

fn new_manager(root: &str, additional: &str, disabled: &BTreeSet<String>) -> PluginManager {
    let mut manager = PluginManager::new(HostCaps::default());
    let base = (!root.is_empty()).then(|| Path::new(root));
    let extra = (!additional.is_empty()).then(|| Path::new(additional));
    manager.load_directories(base, extra, disabled);
    manager
}

fn snapshot_json(manager: &PluginManager) -> String {
    serde_json::to_string(&manager.snapshot()).unwrap_or_else(|_| empty_snapshot())
}

fn empty_snapshot() -> String {
    json!({
        "plugins": [],
        "errors": [],
        "warnings": [],
        "menus": {"filter": [], "import": [], "export": [], "formats": []}
    })
    .to_string()
}

pub(crate) fn plugin_configure(root: &str, additional: &str, disabled: &str) -> String {
    let disabled = parse_disabled(disabled);
    let Ok(mut guard) = service().lock() else {
        return empty_snapshot();
    };
    // Drain the previous manager (calling its plug-in shutdown hooks) before
    // the new manager's init hooks run.
    *guard = None;
    let manager = new_manager(root, additional, &disabled);
    let snapshot = snapshot_json(&manager);
    *guard = Some(Service {
        manager,
        root: root.to_owned(),
        additional: additional.to_owned(),
        disabled,
    });
    snapshot
}

pub(crate) fn plugin_snapshot() -> String {
    let Ok(guard) = service().lock() else {
        return empty_snapshot();
    };
    match guard.as_ref() {
        Some(service) => snapshot_json(&service.manager),
        None => empty_snapshot(),
    }
}

pub(crate) fn plugin_reload() -> String {
    let Ok(mut guard) = service().lock() else {
        return empty_snapshot();
    };
    let Some(old) = guard.take() else {
        return empty_snapshot();
    };
    let Service {
        manager: old_manager,
        root,
        additional,
        disabled,
    } = old;
    drop(old_manager);
    let manager = new_manager(&root, &additional, &disabled);
    let snapshot = snapshot_json(&manager);
    *guard = Some(Service {
        manager,
        root,
        additional,
        disabled,
    });
    snapshot
}

pub(crate) fn plugin_set_enabled(id: &str, enabled: bool) -> String {
    let Ok(mut guard) = service().lock() else {
        return empty_snapshot();
    };
    let Some(service) = guard.as_mut() else {
        return empty_snapshot();
    };
    if service.manager.set_enabled(id, enabled) {
        if enabled {
            service.disabled.remove(id);
        } else {
            service.disabled.insert(id.to_owned());
        }
    }
    snapshot_json(&service.manager)
}

pub(crate) fn plugin_about(id: &str) -> String {
    let Ok(guard) = service().lock() else {
        return "{}".to_owned();
    };
    let Some(service) = guard.as_ref() else {
        return "{}".to_owned();
    };
    service
        .manager
        .about(id)
        .and_then(|about| serde_json::to_string(&about).ok())
        .unwrap_or_else(|| "{}".to_owned())
}

fn route_from_name(name: &str) -> SelectorRoute {
    match name {
        "filter" => SelectorRoute::Filter,
        "format-read" => SelectorRoute::FormatRead,
        "format-write" => SelectorRoute::FormatWrite,
        "import" => SelectorRoute::Import,
        "export" => SelectorRoute::Export,
        "automation" => SelectorRoute::Automation,
        "extension" => SelectorRoute::Extension,
        _ => SelectorRoute::General,
    }
}

fn dispatch_json(service: &mut Service, id: &str, route: &str, roi: OpRect) -> String {
    service.manager.take_logs();
    // ponytail: menu dispatch runs against the manager's internal document
    // until active-document hand-off lands; the status message says so.
    let (doc, layer) = service.manager.host_mut().ensure_document();
    let result = service
        .manager
        .dispatch(id, route_from_name(route), doc, layer, roi);
    let logs = service.manager.take_logs();
    match result {
        Ok(outcome) => json!({
            "ok": true,
            "status": outcome.status,
            "message": outcome.message,
            "selectors": outcome.selectors,
            "logs": logs,
            "doc": doc,
            "layer": layer,
        })
        .to_string(),
        Err(error) => {
            let outcome = error.outcome();
            let plugin_disabled = error.status() == pictura_plugin::abi::OP_ERR_PANIC;
            if plugin_disabled {
                service.disabled.insert(id.to_owned());
            }
            json!({
                "ok": false,
                "status": error.status(),
                "message": error.to_string(),
                "detail": outcome.map(|o| o.message.clone()).unwrap_or_default(),
                "selectors": outcome.map(|o| o.selectors.clone()).unwrap_or_default(),
                "logs": logs,
                "doc": doc,
                "layer": layer,
                "disabled": plugin_disabled,
            })
            .to_string()
        }
    }
}

pub(crate) fn plugin_dispatch(id: &str, route: &str, x: i32, y: i32, w: i32, h: i32) -> String {
    let Ok(mut guard) = service().lock() else {
        return json!({"ok": false, "status": 5, "message": "plug-in service unavailable"})
            .to_string();
    };
    let Some(service) = guard.as_mut() else {
        return json!({"ok": false, "status": 3, "message": "plug-in service is not configured"})
            .to_string();
    };
    dispatch_json(service, id, route, OpRect::new(x, y, w, h))
}

pub(crate) fn plugin_format_filters() -> Vec<String> {
    let Ok(guard) = service().lock() else {
        return Vec::new();
    };
    let Some(service) = guard.as_ref() else {
        return Vec::new();
    };
    service
        .manager
        .menu_models()
        .formats
        .into_iter()
        .map(|format| format.label)
        .collect()
}

pub(crate) fn plugin_fixture_path(name: &str) -> String {
    pictura_plugin::fixture_path(name)
        .map(|path| path.to_string_lossy().into_owned())
        .unwrap_or_default()
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_plugin::DispatchError;
    use serde_json::Value;

    #[test]
    fn snapshot_has_the_model_shape() {
        let text = plugin_snapshot();
        let value: Value = serde_json::from_str(&text).expect("snapshot JSON");
        assert!(value.get("plugins").and_then(Value::as_array).is_some());
        assert!(value
            .pointer("/menus/formats")
            .and_then(Value::as_array)
            .is_some());
    }

    #[test]
    fn disabled_ids_are_trimmed() {
        let parsed = parse_disabled("a\n b \n\nc");
        assert_eq!(
            parsed.into_iter().collect::<Vec<_>>(),
            vec!["a".to_owned(), "b".to_owned(), "c".to_owned()]
        );
    }

    #[test]
    fn dispatch_errors_keep_their_status() {
        let error = DispatchError::NotFound("x".into());
        assert_eq!(error.status(), 3);
    }
}
