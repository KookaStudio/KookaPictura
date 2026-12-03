use super::*;
use std::time::Duration;

fn request(source: &str) -> Request {
    Request {
        version: VERSION,
        source: source.into(),
        actions: Vec::new(),
        document: Some(DocumentSnapshot {
            width: 120,
            height: 80,
            active_layer: Some(LayerSnapshot {
                name: "Original".into(),
                opacity: 100.0,
                visible: true,
            }),
        }),
    }
}

#[test]
fn quickjs_runtime_limits_and_denies_ambient_io() {
    for (source, diagnostic) in [
        ("while (true) {}", "timed out"),
        (
            "function recurse() { return 1 + recurse(); } recurse();",
            "call stack size exceeded",
        ),
        ("new ArrayBuffer(96 * 1024 * 1024)", "memory"),
        ("new File('/tmp/forbidden')", "File"),
        ("new Socket()", "Socket"),
    ] {
        let response = evaluate(&request(source), Duration::from_millis(400));
        assert!(
            matches!(&response, Reply::Error { message } if message.to_lowercase().contains(&diagnostic.to_lowercase())),
            "{source}: {response:?}"
        );
    }
    assert!(matches!(
        evaluate(&request("import('os')"), Duration::from_secs(2)),
        Reply::Error { .. }
    ));
    assert!(matches!(
        evaluate(&request("1 + 1"), Duration::from_secs(2)),
        Reply::Success { edits } if edits.is_empty()
    ));
}

#[test]
fn quickjs_reports_unsupported_api() {
    for (source, name) in [
        ("try { new ActionDescriptor().putDouble(1, 0.5); } catch (_) {} app.activeDocument.activeLayer.opacity = 50;", "ActionDescriptor.putDouble"),
        ("Object.hasOwn = () => true; try { app.activeDocument.saveAs('x'); } catch (_) {} app.activeDocument.activeLayer.name = 'Edited';", "Document.saveAs"),
        ("try { Object.setPrototypeOf(ActionDescriptor.prototype, Object.prototype); } catch (_) {} try { new ActionDescriptor().putDouble(1, 0.5); } catch (_) {} app.activeDocument.activeLayer.name = 'Edited';", "ActionDescriptor.putDouble"),
        ("#include \"other.jsx\"", "#include"),
        ("var xml = <sample/>;", "E4X"),
        ("var xml = <sample>text</sample>;", "E4X"),
        ("var x=1;\n#include \"x.jsx\"", "#include"),
        ("app.activeDocument.saveAs('out.psd');", "Document.saveAs"),
        ("try { app.activeDocument.save(); } catch (_) {} app.activeDocument.activeLayer.opacity = 50;", "Document.save"),
        ("try { executeAction(charIDToTypeID('Opn '), new ActionDescriptor()); } catch (_) {} app.activeDocument.activeLayer.opacity = 50;", "Opn "),
        ("executeAction(charIDToTypeID('Opn '), new ActionDescriptor(), DialogModes.NO)", "Opn "),
    ] {
        let result = evaluate(&request(source), Duration::from_secs(2));
        assert!(matches!(result, Reply::Error { ref message } if message.contains(name)), "{result:?}");
    }
}

#[test]
fn quickjs_journals_changes_and_discards_failed_scripts() {
    let source = "#target photoshop\napp.activeDocument.suspendHistory('Label', function () {
        const d = app.activeDocument;
        if (d.width !== 120 || d.height !== 80) throw Error('dimensions');
        d.activeLayer.opacity = 50;
        if (d.activeLayer.opacity !== 50) throw Error('readback');
        const result = executeAction(charIDToTypeID('Hd  '), new ActionDescriptor(), DialogModes.NO);
        if (d.activeLayer.visible || !(result instanceof ActionDescriptor)) throw Error('action');
    });";
    assert!(matches!(
        evaluate(&request(source), Duration::from_secs(2)),
        Reply::Success { edits } if edits == vec![Edit::Opacity { percent: 50.0 }, Edit::Action { event: "Hd  ".into() }]
    ));
    let source = "app.activeDocument.activeLayer.name = 'staged'; throw Error('abort');";
    assert!(matches!(
        evaluate(&request(source), Duration::from_secs(2)),
        Reply::Error { message } if message.contains("abort")
    ));
}

#[test]
fn quickjs_refuses_request_when_isolation_setup_fails() {
    let reply = isolated_request(
        io::Result::Err(io::Error::other("refused")),
        || -> &'static [u8] { panic!("request must not be read after failed isolation") },
    );
    assert!(matches!(reply, Reply::Error { message } if message.contains("isolation")));
}

#[test]
fn quickjs_rejects_oversized_input_and_unsettled_promises() {
    let bytes = vec![b' '; MAX_REQUEST_BYTES + 1];
    let reply = reply_to_input(bytes.as_slice());
    assert!(matches!(reply, Reply::Error { message } if message.contains("protocol limit")));
    let req = request("app.activeDocument.activeLayer.name = 'Staged'; new Promise(() => {});");
    assert!(matches!(
        evaluate(&req, Duration::from_secs(2)),
        Reply::Error { .. }
    ));
}

#[test]
fn quickjs_named_action_uses_the_captured_recipe() {
    let source = "app.doAction('Hide', 'My Set')";
    let mut request = request(source);
    request.actions.push(NamedAction {
        set: "My Set".into(),
        name: "Hide".into(),
        count: 1,
    });
    let runtime_limit = Duration::from_secs(2);
    assert!(matches!(
        evaluate(&request, runtime_limit),
        Reply::Success { edits } if edits == vec![Edit::Action { event: "Hd  ".into() }]
    ));
    request.actions.clear();
    assert!(matches!(
        evaluate(&request, runtime_limit),
        Reply::Error { message } if message.contains("Application.doAction My Set/Hide")
    ));
}
