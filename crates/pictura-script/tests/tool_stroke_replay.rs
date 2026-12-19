use pictura_script::{
    command::CommandParams, Action, ActionError, ActionLibrary, ActionSet, Recorder, Selection,
};

#[test]
fn native_tool_strokes_only_accept_supported_replay_kinds() {
    let mut library = ActionLibrary::from_sets(vec![ActionSet {
        name: "Set".into(),
        expanded: true,
        actions: vec![Action::new("Record")],
        trailing: Vec::new(),
        raw_name: None,
    }]);
    let mut recorder = Recorder::new();
    recorder
        .start(&library, Selection::Action { set: 0, action: 0 })
        .expect("start");
    for tool in [
        "focus",
        "smudge",
        "tone",
        "color_replacement",
        "mixer_brush",
        "clone_stamp",
        "pattern_stamp",
        "pattern_stamp_preset",
        "history_brush",
        "art_history_brush",
        "eraser",
        "background_eraser",
        "sampled_brush",
    ] {
        let stroke = pictura_script::ToolStroke::new(
            tool,
            CommandParams::new()
                .with("replay_kind", "native")
                .with("native_tool", tool),
            vec![],
        );
        assert!(
            recorder
                .record_tool_stroke(&mut library, true, stroke)
                .expect(tool),
            "supported native tool is recorded"
        );
    }
    for (label, settings) in [
        (
            "unknown native tool",
            CommandParams::new()
                .with("replay_kind", "native")
                .with("native_tool", "magic"),
        ),
        (
            "unknown replay kind",
            CommandParams::new().with("replay_kind", "other"),
        ),
    ] {
        let stroke = pictura_script::ToolStroke::new("tool", settings, vec![]);
        assert!(
            matches!(
                recorder.record_tool_stroke(&mut library, true, stroke),
                Err(ActionError::Invalid(_))
            ),
            "{label} is refused"
        );
    }
}
