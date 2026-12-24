//! `duplicate_path_to` tests: a layer copied to a drop position.

use super::create::empty_group;
use super::tests::{doc_with, pixel_layer};
use super::*;
use pictura_core::{Document, LayerStack, LockFlags};

/// Bottom first: a Background, a group holding A and B, and a top layer.
fn sample() -> Document {
    let mut background = pixel_layer("Background", 4, 4, 0);
    background.background = true;
    background.lock = LockFlags::all();
    let mut group = empty_group("Group");
    group.set_group_children(LayerStack::from_layers(vec![
        pixel_layer("A", 4, 4, 1),
        pixel_layer("B", 4, 4, 2),
    ]));
    doc_with(vec![background, group, pixel_layer("top", 4, 4, 3)])
}

fn names(layers: &[pictura_core::Layer]) -> Vec<&str> {
    layers.iter().map(|layer| layer.name.as_str()).collect()
}

fn copy(doc: &mut Document, path: &str, target: &str, mode: i32) -> Option<String> {
    let allowed = can_duplicate_path_to(doc, path, target, mode);
    let created = duplicate_path_to(doc, path, target, mode);
    assert_eq!(allowed, created.is_some(), "{path}->{target} m{mode}");
    created
}

#[test]
fn duplicate_path_to_inserts_at_the_destination() {
    let mut doc = sample();
    assert_eq!(copy(&mut doc, "2", "1", 2).as_deref(), Some("1/2"));
    assert_eq!(names(&doc.layers), ["Background", "Group", "top"]);
    assert_eq!(names(doc.layers[1].children()), ["A", "B", "top copy"]);

    let mut doc = sample();
    assert_eq!(copy(&mut doc, "1/0", "2", 0).as_deref(), Some("3"));
    assert_eq!(names(&doc.layers), ["Background", "Group", "top", "A copy"]);
    assert_eq!(names(doc.layers[1].children()), ["A", "B"]);

    // Beside itself, where a move would be a no-op, and a whole group.
    let mut doc = sample();
    assert_eq!(copy(&mut doc, "2", "2", 1).as_deref(), Some("2"));
    assert_eq!(
        names(&doc.layers),
        ["Background", "Group", "top copy", "top"]
    );
    let mut doc = sample();
    assert_eq!(copy(&mut doc, "1", "2", 0).as_deref(), Some("3"));
    assert_eq!(doc.layers[3].name, "Group copy");
    assert_eq!(doc.layers[3].children().len(), 2);

    // A fully locked source stays put, so it copies.
    let mut doc = sample();
    doc.layers[2].lock = LockFlags::all();
    assert_eq!(copy(&mut doc, "2", "", 0).as_deref(), Some("3"));
}

#[test]
fn duplicate_path_to_refuses_illegal_targets() {
    let cases = [
        ("2", "0", 1),   // below the Background
        ("1", "1", 2),   // into itself
        ("1", "1/0", 0), // beside its own child
        ("2", "1/0", 2), // into a non-group
        ("9", "", 0),    // missing source
        ("2", "9/0", 0), // unknown container
        ("2", "bad", 0), // malformed target
        ("2", "1/7", 0), // past the end of the container
    ];
    for (path, target, mode) in cases {
        let mut doc = sample();
        let before = doc.clone();
        assert!(copy(&mut doc, path, target, mode).is_none());
        assert_eq!(doc, before, "refusal mutated {path}->{target} m{mode}");
    }

    let mut doc = sample();
    doc.layers[1].lock = LockFlags::default().with(LockFlags::NESTING, true);
    assert!(copy(&mut doc, "2", "1", 2).is_none(), "locked destination");
    assert_eq!(copy(&mut doc, "1/0", "2", 0).as_deref(), Some("3"));
}

#[test]
fn duplicate_path_to_releases_a_background_copy() {
    let mut doc = sample();
    let before = doc.layers[0].clone();
    assert_eq!(copy(&mut doc, "0", "2", 0).as_deref(), Some("3"));
    assert_eq!(doc.layers[3].name, "Background copy");
    assert!(!doc.layers[3].background);
    assert_eq!(doc.layers[3].lock, LockFlags::default());
    assert_eq!(doc.layers[0], before);
}
