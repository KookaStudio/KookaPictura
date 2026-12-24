//! Execute the reviewed Image Processor action subset on an owned source.

use pictura_core::{
    memory::{self, Reservation},
    ColorMode, Document,
};
use pictura_script::{
    action::DocumentFacts,
    library::ActionLibrary,
    player::{PlaybackCommand, PlaybackOptions, PlaybackSelection, Player},
};
use std::sync::atomic::{AtomicBool, Ordering};

pub(in crate::cxxqt_object) fn apply_action(
    doc: &mut Document,
    library: &ActionLibrary,
    index: usize,
    cancelled: &AtomicBool,
    initial_has_selection: bool,
) -> Result<Option<Reservation<'static>>, String> {
    let mode = match doc.document_color_mode() {
        ColorMode::Bitmap => "bitmap",
        ColorMode::Grayscale => "grayscale",
        ColorMode::Indexed => "indexed",
        ColorMode::Rgb => "rgb",
        ColorMode::Cmyk => "cmyk",
        ColorMode::Multichannel => "multichannel",
        ColorMode::Duotone => "duotone",
        ColorMode::Lab => "lab",
    };
    let mut facts = DocumentFacts {
        present: true,
        square: doc.width == doc.height,
        mode: mode.into(),
        has_selection: initial_has_selection,
    };
    let mut player = Player::start(
        library,
        PlaybackSelection::Action {
            set: 0,
            action: index,
        },
        &facts,
        PlaybackOptions::default(),
    )
    .map_err(|error| error.to_string())?;
    let mut retained_output = None;
    loop {
        if cancelled.load(Ordering::Acquire) {
            return Err("Image Processor cancelled.".into());
        }
        let turns = match player.next().map_err(|error| error.to_string())? {
            PlaybackCommand::Finished => return Ok(retained_output),
            PlaybackCommand::Execute {
                command,
                modal: false,
                ..
            } => match command.as_str() {
                "image.rotate90cw" => 1,
                "image.rotate90ccw" => 3,
                _ => {
                    return Err(format!(
                        "Unsupported Image Processor action command: {command}"
                    ))
                }
            },
            _ => return Err("Image Processor cannot execute an interactive action step.".into()),
        };
        let cost = super::memory_gate::orient_cost(doc, turns);
        let governor = memory::governor();
        let working = governor
            .reserve(cost.working, "an Image Processor action")
            .map_err(|error| error.to_string())?;
        let output = governor
            .reserve(cost.spillable, "a rotated Image Processor source")
            .map_err(|error| error.to_string())?;
        pictura_render::rotate_document(doc, turns).map_err(|error| error.to_string())?;
        drop(working);
        retained_output = Some(output);
        facts.square = doc.width == doc.height;
        facts.has_selection = false;
        player.set_facts(facts.clone());
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use pictura_script::{
        action::{Action, ActionSet, ActionStep, Condition, StepKind},
        command::CommandParams,
    };

    #[test]
    fn scratch_action_rotates_without_changing_original() {
        let mut set = ActionSet::new("Test");
        let mut action = Action::new("Turn");
        action.steps.push(ActionStep::command(
            "image.rotate90cw",
            CommandParams::new(),
        ));
        set.actions.push(action);
        let library = ActionLibrary::from_sets(vec![set]);
        let original = Document::from_rgba("Source", 2, 1, &[200, 1, 2, 255, 1, 4, 33, 255]);
        let mut scratch = original.clone();
        let (library, index) =
            pictura_script::image_processor::processor_action_library(&library, "Test", "Turn")
                .unwrap();
        let lease = apply_action(
            &mut scratch,
            &library,
            index,
            &AtomicBool::new(false),
            false,
        )
        .unwrap()
        .expect("rotated source keeps its memory reserved");
        assert_eq!(
            lease.bytes(),
            super::super::memory_gate::orient_cost(&original, 1).spillable
        );
        assert_eq!((original.width, original.height), (2, 1));
        assert_eq!((scratch.width, scratch.height), (1, 2));
    }

    #[test]
    fn scratch_action_evaluates_selection_before_and_after_rotation() {
        let condition = || {
            ActionStep::new(StepKind::Conditional {
                condition: Condition::DocumentHasSelection,
                then_action: Some("Turn".into()),
                else_action: None,
            })
        };
        let mut main = Action::new("Main");
        main.steps = vec![condition(), condition()];
        let mut turn = Action::new("Turn");
        turn.steps.push(ActionStep::command(
            "image.rotate90cw",
            CommandParams::new(),
        ));
        let mut set = ActionSet::new("Test");
        set.actions = vec![main, turn];
        let library = ActionLibrary::from_sets(vec![set]);
        let (library, index) =
            pictura_script::image_processor::processor_action_library(&library, "Test", "Main")
                .unwrap();
        for selected in [true, false] {
            let mut doc = Document::from_rgba("Source", 2, 1, &[200, 1, 2, 255, 1, 4, 33, 255]);
            let lease =
                apply_action(&mut doc, &library, index, &AtomicBool::new(false), selected).unwrap();
            assert_eq!(lease.is_some(), selected);
            assert_eq!(
                (doc.width, doc.height),
                if selected { (1, 2) } else { (2, 1) }
            );
        }
    }
}
