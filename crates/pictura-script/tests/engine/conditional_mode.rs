use super::{action, command_step, facts, library, next_id};
use pictura_script::{
    ActionError, ActionLibrary, ActionSet, ActionStep, PlaybackOptions, PlaybackSelection, Player,
    StepKind,
};

fn conditional_mode_library(source: &[&str], target: &str) -> ActionLibrary {
    let mut set = ActionSet::new("Mode");
    let step = ActionStep::new(StepKind::ConditionalModeChange {
        source_modes: source.iter().map(|mode| (*mode).to_string()).collect(),
        target_mode: target.to_string(),
    });
    set.actions
        .push(action("Convert", vec![step, command_step("edit.copy")]));
    library(set)
}

#[test]
fn conditional_mode_match() {
    let library = conditional_mode_library(&["rgb", "lab"], "grayscale");
    let mut player = Player::start(
        &library,
        PlaybackSelection::Action { set: 0, action: 0 },
        &facts(false, true),
        PlaybackOptions::default(),
    )
    .expect("start");
    assert_eq!(
        next_id(&mut player).as_deref(),
        Some("image.mode.grayscale")
    );
    assert_eq!(next_id(&mut player).as_deref(), Some("edit.copy"));
}

#[test]
fn conditional_mode_skip() {
    let library = conditional_mode_library(&["lab"], "grayscale");
    let mut player = Player::start(
        &library,
        PlaybackSelection::Action { set: 0, action: 0 },
        &facts(false, true),
        PlaybackOptions::default(),
    )
    .expect("start");
    assert_eq!(next_id(&mut player).as_deref(), Some("edit.copy"));
}

#[test]
fn conditional_mode_roundtrip() {
    let original = conditional_mode_library(&["rgb", "lab"], "grayscale");
    let bytes = pictura_script::atn::write_atn(&original.sets()[0]);
    let loaded = pictura_script::atn::read_atn(&bytes).expect("read");
    assert_eq!(
        loaded.actions[0].steps[0].kind(),
        original.sets()[0].actions[0].steps[0].kind()
    );
    let loaded = library(loaded);
    let mut matching = Player::start(
        &loaded,
        PlaybackSelection::Action { set: 0, action: 0 },
        &facts(false, true),
        PlaybackOptions::default(),
    )
    .expect("start");
    assert_eq!(
        next_id(&mut matching).as_deref(),
        Some("image.mode.grayscale")
    );
    let mut different = facts(false, true);
    different.mode = "bitmap".into();
    let mut nonmatching = Player::start(
        &loaded,
        PlaybackSelection::Action { set: 0, action: 0 },
        &different,
        PlaybackOptions::default(),
    )
    .expect("start");
    assert_eq!(next_id(&mut nonmatching).as_deref(), Some("edit.copy"));
}

#[test]
fn conditional_mode_no_document_and_same_mode() {
    let library = conditional_mode_library(&["rgb"], "rgb");
    let mut player = Player::start(
        &library,
        PlaybackSelection::Action { set: 0, action: 0 },
        &facts(false, true),
        PlaybackOptions::default(),
    )
    .expect("start");
    assert_eq!(next_id(&mut player).as_deref(), Some("edit.copy"));
    let mut player = Player::start(
        &library,
        PlaybackSelection::Action { set: 0, action: 0 },
        &facts(false, false),
        PlaybackOptions::default(),
    )
    .expect("start");
    assert!(matches!(player.next(), Err(ActionError::NoDocument)));
}

#[test]
fn conditional_mode_uses_refreshed_facts() {
    let library = conditional_mode_library(&["lab"], "grayscale");
    let mut player = Player::start(
        &library,
        PlaybackSelection::Action { set: 0, action: 0 },
        &facts(false, true),
        PlaybackOptions::default(),
    )
    .expect("start");
    let mut updated = facts(false, true);
    updated.mode = "lab".into();
    player.set_facts(updated);
    assert_eq!(
        next_id(&mut player).as_deref(),
        Some("image.mode.grayscale")
    );
}
