//! ABR bristle tips, from descriptors generated to the README's layout.

use pictura_codec::action_descriptor::{
    write_action_descriptor, ActionClass, ActionDescriptor, ActionKey, ActionValue,
};
use pictura_codec::preset_library::{
    bristle_settings, decode, encode_native, BristleSettings, Format, Import, Kind, Payload,
};

pub(super) fn key(name: &str) -> ActionKey {
    match <[u8; 4]>::try_from(name.as_bytes()) {
        Ok(code) => ActionKey::Code(code),
        Err(_) => ActionKey::String(name.as_bytes().to_vec()),
    }
}

pub(super) fn object(class: &str, items: Vec<(&str, ActionValue)>) -> ActionDescriptor {
    ActionDescriptor {
        name: String::new(),
        class: ActionClass {
            name: String::new(),
            id: key(class),
        },
        items: items.into_iter().map(|(k, v)| (key(k), v)).collect(),
    }
}

pub(super) fn preset(name: &str, tip: ActionDescriptor) -> ActionDescriptor {
    object(
        "brushPreset",
        vec![
            ("Nm  ", ActionValue::Text(name.into())),
            ("Brsh", ActionValue::Descriptor(Box::new(tip))),
        ],
    )
}

fn percent(value: f64) -> ActionValue {
    ActionValue::UnitFloat {
        unit: *b"#Prc",
        value,
    }
}

fn bristle(shape: i32) -> ActionDescriptor {
    object(
        "dBrush",
        vec![
            (
                "Dmtr",
                ActionValue::UnitFloat {
                    unit: *b"#Pxl",
                    value: 36.0,
                },
            ),
            ("Shp ", ActionValue::Integer(shape)),
            ("Dnst", percent(31.0)),
            ("Lngt", percent(250.0)),
            ("thickness", percent(120.0)),
            ("stiffness", percent(44.0)),
        ],
    )
}

fn import(brushes: Vec<ActionDescriptor>) -> Import {
    let root = object(
        "null",
        vec![(
            "Brsh",
            ActionValue::List(
                brushes
                    .into_iter()
                    .map(|brush| ActionValue::Descriptor(Box::new(brush)))
                    .collect(),
            ),
        )],
    );
    let mut desc = 16u32.to_be_bytes().to_vec();
    desc.extend(write_action_descriptor(&root, false));
    let mut abr = vec![0, 10, 0, 1];
    abr.extend_from_slice(b"8BIMdesc");
    abr.extend_from_slice(&(desc.len() as u32).to_be_bytes());
    let padding = desc.len().next_multiple_of(4) - desc.len();
    abr.extend(desc);
    abr.resize(abr.len() + padding, 0);
    decode(Kind::Brushes, Format::Abr, &abr).unwrap()
}

fn settings(import: &Import, index: usize) -> BristleSettings {
    let Payload::Bristle(brush) = &import.library.entries[index].payload else {
        panic!("not a bristle brush")
    };
    bristle_settings(brush).unwrap()
}

#[test]
fn abr_bristle_presets_decode() {
    let fractions = object(
        "dBrush",
        vec![
            ("shape", ActionValue::Integer(9)),
            ("density", ActionValue::Double(0.31)),
            ("length", ActionValue::Double(2.5)),
            ("thickness", ActionValue::Double(1.2)),
            ("stiffness", ActionValue::Double(0.44)),
        ],
    );
    let result = import(vec![
        // Photoshop ends its strings with a NUL; the name drops it.
        preset("Percent\0", bristle(3)),
        preset("Fraction", fractions),
    ]);
    assert!(result.diagnostics.is_empty(), "{:?}", result.diagnostics);
    let names: Vec<_> = result.library.entries.iter().map(|e| &e.name).collect();
    assert_eq!(names, ["Percent", "Fraction"]);
    for (index, shape) in [(0, 3), (1, 9)] {
        let found = settings(&result, index);
        assert_eq!(found.shape, shape);
        for (value, expected) in [
            (found.density, 31.0),
            (found.length, 250.0),
            (found.thickness, 120.0),
            (found.stiffness, 44.0),
        ] {
            assert!((value - expected).abs() < 1e-9, "{found:?}");
        }
    }

    let native = encode_native(&result.library).unwrap();
    let read = decode(Kind::Brushes, Format::Native, &native).unwrap();
    assert_eq!(read.library, result.library);
}

#[test]
fn abr_bristle_values_clamp() {
    let mut tip = bristle(0);
    for (name, value) in &mut tip.items {
        if *name != key("Shp ") {
            *value = percent(9000.0);
        }
    }
    let found = settings(&import(vec![preset("Huge", tip)]), 0);
    assert_eq!(
        (
            found.density,
            found.length,
            found.thickness,
            found.stiffness
        ),
        (100.0, 500.0, 200.0, 100.0)
    );
}

#[test]
fn abr_bristle_problems_are_reported() {
    let mut missing = bristle(2);
    missing.items.retain(|(name, _)| *name != key("stiffness"));
    let mut clumped = bristle(4);
    clumped.items.push((key("clumping"), percent(20.0)));
    let result = import(vec![
        preset("Unknown shape", bristle(10)),
        preset("No stiffness", missing),
        preset("Erodible", object("dTips", vec![])),
        preset("Clumped", clumped),
    ]);
    let names: Vec<_> = result.library.entries.iter().map(|e| &e.name).collect();
    assert_eq!(names, ["Clumped"]);
    let messages: Vec<_> = result.diagnostics.iter().map(|d| &d.message).collect();
    assert_eq!(messages.len(), 4, "{messages:?}");
    for (message, name) in
        messages
            .iter()
            .zip(["Unknown shape", "No stiffness", "Erodible", "Clumped"])
    {
        assert!(message.contains(name), "{message}");
    }
}
