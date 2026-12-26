use super::ActionsEngine;

fn panel() -> ActionsEngine {
    let mut engine = ActionsEngine::default();
    engine.clear_actions();
    assert_eq!(engine.create_set("Set"), 0);
    assert_eq!(engine.create_action(0, "Main"), 0);
    engine
}

#[test]
fn panel_edits_preserve_order_and_key_ownership() {
    let mut engine = panel();
    assert_eq!(engine.create_action(0, "Main"), -1);
    assert!(!engine.last_error().is_empty());
    assert_eq!(engine.create_set("Other"), 1);
    assert_eq!(engine.create_action(1, "Next"), 0);
    assert_eq!(engine.insert_stop(0, 0, -1, "Check", true), 0);
    assert_eq!(engine.insert_path(0, 0, 0, "first"), 0);
    assert_eq!(engine.insert_path(0, 0, -1, "updated"), 0);
    assert!(engine.duplicate_step(0, 0, 1));
    assert!(engine.move_step_to(0, 0, 2, 1, 0, -1));
    assert!(!engine.move_step_to(0, 0, -1, 1, 0, 0));
    let rows = engine.snapshot();
    assert_eq!(rows.len(), 7);
    assert_eq!(rows[2].path, "updated");
    assert_eq!(rows[3].message, "Check");
    assert_eq!(rows[6].id, "s1a0t0");
    assert_eq!(rows[6].message, "Check");

    engine.set_windows_platform(true);
    for (number, ctrl) in [(1, false), (4, true), (6, true)] {
        assert!(!engine.assign_function_key(0, 0, number, false, ctrl));
        assert!(!engine.last_error().is_empty());
    }
    engine.set_windows_platform(false);
    assert!(engine.assign_function_key(0, 0, 4, false, true));
    assert!(!engine.assign_function_key(1, 0, 4, false, true));
    assert_eq!(engine.action_for_function_key(4, false, true), "Main");
    assert!(engine.clear_function_key(0, 0));
    assert!(engine.assign_function_key(1, 0, 4, false, true));
    assert!(engine.last_error().is_empty());
    assert_eq!(engine.action_for_function_key(4, false, true), "Next");
}

#[test]
fn panel_recording_and_playback_transitions() {
    let mut engine = panel();
    assert!(engine.record_start(2, 0, 0, -1));
    assert!(!engine.play_start(2, 0, 0, -1));
    assert!(!engine.record_command("edit.copy", "{"));
    assert!(engine.record_command("edit.copy", "{}"));
    let token = engine.reserve_command("edit.cut", "{}");
    assert_ne!(token, 0);
    engine.record_stop();
    assert!(!engine.play_start(2, 0, 0, -1));
    assert!(engine.last_error().contains("pending save"));
    engine.resolve_command(token, true);
    assert_eq!(engine.insert_stop(0, 0, 1, "Inspect", true), 1);

    assert!(engine.play_start(2, 0, 0, -1));
    assert!(!engine.record_start(2, 0, 0, -1));
    let (first, changed) = engine.play_next();
    assert!(changed);
    assert_eq!(first.kind, "execute");
    assert_eq!(first.command, "edit.copy");
    let (stop, changed) = engine.play_next();
    assert!(changed && stop.allow_continue);
    assert_eq!(stop.message, "Inspect");
    let (waiting, changed) = engine.play_next();
    assert_eq!(waiting.kind, "waiting");
    assert!(!changed);
    assert!(engine.playback_active());
    engine.play_continue();
    let (last, changed) = engine.play_next();
    assert!(changed);
    assert_eq!((last.set, last.action, last.step), (0, 0, 2));
    assert_eq!(last.command, "edit.cut");
    let (done, changed) = engine.play_next();
    assert!(changed);
    assert_eq!(done.kind, "finished");
    assert!(!engine.playback_active());
    assert_eq!(engine.play_next(), (done, false));
}

#[test]
fn panel_playback_scopes_and_cancellation() {
    let mut engine = panel();
    assert_eq!(engine.insert_path(0, 0, -1, "outline"), 0);
    assert_eq!(engine.insert_menu_item(0, 0, -1, "edit.copy", "{}"), 1);
    assert_eq!(engine.insert_menu_item(0, 0, -1, "edit.cut", "{}"), 2);
    assert!(!engine.play_start(3, 0, 0, -1));

    assert!(engine.play_start(4, 0, 0, 1));
    assert_eq!(engine.play_next().0.command, "edit.copy");
    assert_eq!(engine.play_next().0.kind, "finished");

    assert!(engine.play_start(3, 0, 0, 1));
    assert_eq!(engine.play_next().0.command, "edit.copy");
    assert_eq!(engine.play_next().0.command, "edit.cut");
    assert_eq!(engine.play_next().0.kind, "finished");

    assert!(engine.play_start(1, 0, -1, -1));
    let (path, changed) = engine.play_next();
    assert!(changed);
    assert_eq!(path.kind, "path");
    assert_eq!(path.path, "outline");
    engine.play_cancel();
    assert!(!engine.playback_active());
    let (idle, changed) = engine.play_next();
    assert!(!changed);
    assert_eq!(idle.kind, "finished");
    assert_eq!((idle.set, idle.action, idle.step), (-1, -1, -1));
}

#[test]
fn panel_snapshot_tracks_branches_and_flags() {
    let mut engine = panel();
    assert_eq!(engine.create_action(0, "Yes"), 1);
    assert_eq!(engine.create_action(0, "No"), 2);
    assert!(engine.assign_function_key(0, 0, 3, true, true));
    assert_eq!(
        engine.insert_conditional(0, 0, -1, "selection", "", "Yes", "No"),
        0
    );
    assert_eq!(engine.insert_menu_item(0, 0, -1, "edit.copy", "{}"), 1);
    assert!(engine.set_step_enabled(0, 0, 1, false));
    let rows = engine.snapshot();
    let ids = rows.iter().map(|row| row.id.as_str()).collect::<Vec<_>>();
    assert_eq!(ids, ["s0", "s0a0", "s0a0t0", "s0a0t1", "s0a1", "s0a2"]);
    assert!(!rows[0].enabled && !rows[1].enabled && !rows[3].enabled);
    assert_eq!(rows[1].function_key, "Shift+Ctrl+F3");
    assert_eq!(rows[2].parent_id, "s0a0");
    assert_eq!(rows[2].condition, "selection");
    assert_eq!(rows[2].then_action, "s0a1");
    assert_eq!(rows[2].else_action, "s0a2");
    assert_eq!(rows[3].command_id, "edit.copy");
    assert_eq!(rows[0].modal, "partial");
    assert_eq!(rows[1].modal, "partial");
    assert_eq!(rows[4].modal, "");
    assert_eq!(engine.conditional_branch(0, 0, 0), "");
    assert!(engine.play_start(2, 0, 0, -1));
    let (error, changed) = engine.play_next();
    assert!(changed);
    assert_eq!(error.kind, "error");
    assert!(!error.error.is_empty());
    assert_eq!(error.error, engine.last_error());
    assert!(!engine.playback_active());

    assert_eq!(engine.insert_path(0, 1, -1, "selected"), 0);
    assert_eq!(engine.insert_path(0, 2, -1, "unselected"), 0);
    engine.set_document_facts(true, false, "RGB", true);
    assert!(engine.play_start(2, 0, 0, -1));
    assert_eq!(engine.conditional_branch(0, 0, 0), "s0a1");
    engine.set_document_facts(true, false, "RGB", false);
    assert_eq!(engine.conditional_branch(0, 0, 0), "s0a2");
    assert_eq!(engine.play_next().0.path, "unselected");
    assert_eq!(engine.play_next().0.kind, "finished");
}

#[test]
fn panel_restore_ends_sessions_and_reports_errors() {
    let mut engine = panel();
    let palette = engine.palette_bytes();
    assert!(engine.record_start(2, 0, 0, -1));
    assert!(engine.record_command("edit.copy", "{}"));
    assert!(engine.load_palette_bytes(&palette, "actions.psp", true));
    assert!(!engine.recording());
    let restored = engine.snapshot();
    assert_eq!(restored.len(), 2);
    assert!(!engine.load_palette_bytes(&[1, 2], "broken.atn", false));
    assert!(engine.last_error().contains("broken.atn"));
    assert_eq!(engine.snapshot(), restored);
    assert!(!engine.save_set(0, |_| Err(std::io::Error::other("write failed"))));
    assert_eq!(engine.last_error(), "write failed");
}
