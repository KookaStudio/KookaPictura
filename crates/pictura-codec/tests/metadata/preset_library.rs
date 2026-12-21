use pictura_codec::action_descriptor::{
    write_action_descriptor, ActionClass, ActionDescriptor, ActionKey, ActionValue,
};
use pictura_codec::preset_library::{
    decode, encode_asl, encode_grouped_ase, encode_native, encode_pat, encode_swatches,
    style_patterns, AseLayoutItem, Color, Format, Kind, Library, Payload, Preset, Style,
    StyleBlendOptions, Swatch, SwatchRole,
};
use pictura_codec::PatternPixels;
use pictura_core::{BlendIf, BlendMode, Knockout};

fn swatch(name: &str, color: Color) -> Preset {
    Preset {
        name: name.into(),
        payload: Payload::Swatch(Swatch {
            color,
            alpha: 1.0,
            role: SwatchRole::Normal,
        }),
        opaque: Vec::new(),
    }
}

fn word(buf: &mut Vec<u8>, value: u16) {
    buf.extend_from_slice(&value.to_be_bytes());
}

fn number(buf: &mut Vec<u8>, value: u32) {
    buf.extend_from_slice(&value.to_be_bytes());
}

fn wide(buf: &mut Vec<u8>, name: &str, short_count: bool) {
    let units = name.encode_utf16().chain([0]).collect::<Vec<_>>();
    if short_count {
        word(buf, units.len() as u16);
    } else {
        number(buf, units.len() as u32);
    }
    for unit in units {
        word(buf, unit);
    }
}

fn aco_colors(block: &mut Vec<u8>, version: u16, records: &[(u16, [u16; 4], &str)]) {
    word(block, version);
    word(block, records.len() as u16);
    for (model, channels, name) in records {
        word(block, *model);
        for value in channels {
            word(block, *value);
        }
        if version == 2 {
            wide(block, name, false);
        }
    }
}

#[test]
fn preset_swatches_decode_independently_generated_formats() {
    let records = [
        (0, [65535, 0, 0, 0], "Ω palette"),
        (2, [0, 65535, 0, 65535], "Inks"),
        (7, [5100, (-625i16) as u16, 1100, 0], "Lab"),
        (8, [2500, 0, 0, 0], "Gray"),
    ];
    let mut aco = Vec::new();
    aco_colors(&mut aco, 1, &records);
    aco_colors(&mut aco, 2, &records);
    let expected = vec![
        swatch("Ω palette", Color::Rgb([1.0, 0.0, 0.0])),
        swatch("Inks", Color::Cmyk([1.0, 0.0, 1.0, 0.0])),
        swatch("Lab", Color::Lab([51.0, -6.25, 11.0])),
        swatch("Gray", Color::Gray(0.25)),
    ];
    let report = decode(Kind::Swatches, Format::Aco, &aco).unwrap();
    assert_eq!(report.library.entries, expected);
    assert!(report.diagnostics.is_empty());

    let mut ase = b"ASEF\x00\x01\x00\x00\x00\x00\x00\x01".to_vec();
    let mut block = Vec::new();
    wide(&mut block, "A🟣", true);
    block.extend_from_slice(b"LAB ");
    for sample in [0.5f32, -1.0, 10.0] {
        number(&mut block, sample.to_bits());
    }
    word(&mut block, 2);
    word(&mut ase, 1);
    number(&mut ase, block.len() as u32);
    ase.extend(block);
    let report = decode(Kind::Swatches, Format::Ase, &ase).unwrap();
    assert_eq!(
        report.library.entries,
        [swatch("A🟣", Color::Lab([50.0, -1.0, 10.0]))]
    );
}

fn ase_fixture(blocks: &[(u16, &[u8])]) -> Vec<u8> {
    let mut file = b"ASEF\0\x01\0\0".to_vec();
    number(&mut file, blocks.len() as u32);
    for (kind, body) in blocks {
        word(&mut file, *kind);
        number(&mut file, body.len() as u32);
        file.extend_from_slice(body);
    }
    file
}

fn ase_swatch_block(name: &str, model: &[u8; 4], channels: &[f32], role: u16) -> Vec<u8> {
    let mut body = Vec::new();
    wide(&mut body, name, true);
    body.extend_from_slice(model);
    for channel in channels {
        number(&mut body, channel.to_bits());
    }
    word(&mut body, role);
    body
}

#[test]
fn ase_group_tree_round_trips() {
    use AseLayoutItem::{Begin, End, Swatch as Row};

    let gray = ase_swatch_block("Paper", b"Gray", &[0.25], 2);
    let spot = ase_swatch_block("Spot ink", b"CMYK", &[0.25, 0.5, 0.75, 0.0], 1);
    let lab = ase_swatch_block("Lab", b"LAB ", &[0.5, -12.0, 9.0], 2);
    let red = ase_swatch_block("Red", b"RGB ", &[1.0, 0.0, 0.0], 2);
    let mut group = Vec::new();
    wide(&mut group, "Inks 🟣", true);
    let mut empty = Vec::new();
    wide(&mut empty, "Empty", true);
    let file = ase_fixture(&[
        (1, &gray),
        (0xc001, &group),
        (1, &spot),
        (0xc001, &group),
        (1, &lab),
        (0xc002, &[]),
        (0xc001, &empty),
        (0xc002, &[]),
        (0xc002, &[]),
        (1, &red),
    ]);
    let decoded = decode(Kind::Swatches, Format::Ase, &file).unwrap();
    assert!(decoded.diagnostics.is_empty());
    assert_eq!(
        decoded.ase_layout,
        [
            Row(0),
            Begin("Inks 🟣".into()),
            Row(1),
            Begin("Inks 🟣".into()),
            Row(2),
            End,
            Begin("Empty".into()),
            End,
            End,
            Row(3),
        ]
    );
    let mut spot = swatch("Spot ink", Color::Cmyk([0.25, 0.5, 0.75, 0.0]));
    let Payload::Swatch(ref mut data) = spot.payload else {
        unreachable!()
    };
    data.role = SwatchRole::Spot;
    assert_eq!(
        decoded.library.entries,
        [
            swatch("Paper", Color::Gray(0.25)),
            spot,
            swatch("Lab", Color::Lab([50.0, -12.0, 9.0])),
            swatch("Red", Color::Rgb([1.0, 0.0, 0.0])),
        ]
    );
    assert_eq!(
        encode_grouped_ase(&decoded.library, &decoded.ase_layout).unwrap(),
        file
    );
}

#[test]
fn ase_rejects_malformed_groups() {
    use AseLayoutItem::{Begin, End, Swatch as Row};

    let mut group = Vec::new();
    wide(&mut group, "Group", true);
    let mut trailing = group.clone();
    trailing.push(0);
    for (blocks, message) in [
        (vec![(0xc002, &[][..])], "invalid ASE group end"),
        (vec![(0xc001, &group[..])], "unterminated ASE group"),
        (
            vec![(0xc001, group.as_slice()), (0xc002, &[0][..])],
            "invalid ASE group end",
        ),
        (
            vec![(0xc001, &[0, 2, 0, 0][..]), (0xc002, &[])],
            "truncated",
        ),
        (
            vec![(0xc001, &[0, 1, 0xd8, 0][..]), (0xc002, &[])],
            "invalid UTF-16",
        ),
        (
            vec![(0xc001, trailing.as_slice()), (0xc002, &[])],
            "unexpected bytes",
        ),
        (
            vec![(0xc001, group.as_slice()); 65],
            "nesting exceeds the limit",
        ),
    ] {
        let error = decode(Kind::Swatches, Format::Ase, &ase_fixture(&blocks)).unwrap_err();
        assert!(error.message.contains(message), "{error}");
    }
    let library = Library {
        kind: Kind::Swatches,
        entries: vec![swatch("Gray", Color::Gray(0.5))],
    };
    for layout in [
        vec![Row(0), End],
        vec![Begin("Group".into()), Row(0)],
        vec![Row(1)],
        vec![Row(0), Row(0)],
        vec![Begin("Empty".into()), End],
    ] {
        assert!(encode_grouped_ase(&library, &layout).is_err());
    }
}

fn object(code: [u8; 4], items: Vec<([u8; 4], ActionValue)>) -> ActionDescriptor {
    ActionDescriptor {
        name: String::new(),
        class: ActionClass {
            name: String::new(),
            id: ActionKey::Code(code),
        },
        items: items
            .into_iter()
            .map(|(key, value)| (ActionKey::Code(key), value))
            .collect(),
    }
}

fn descriptor(out: &mut Vec<u8>, value: &ActionDescriptor) {
    number(out, 16);
    out.extend(write_action_descriptor(value, false));
}

fn assert_native_fidelity(library: &Library) {
    let entry = &library.entries[0];
    let mut first = entry.clone();
    first.name = "正".into();
    let mut second = first.clone();
    second.opaque.extend([1, 0, 255]);
    let expected = Library {
        kind: library.kind,
        entries: vec![second, first],
    };
    let file = encode_native(&expected).unwrap();
    assert_eq!(
        decode(library.kind, Format::Native, &file).unwrap().library,
        expected
    );
}

#[test]
fn preset_libraries_decode_supported_payloads() {
    preset_swatches_decode_independently_generated_formats();

    let mut shc = b"8BFS\0\x01\0\0\0\x01".to_vec();
    number(&mut shc, 2);
    wide(&mut shc, "Curve", false);
    word(&mut shc, 3);
    for v in [0, 0, 170, 125, 255, 255] {
        word(&mut shc, v);
    }
    shc.extend([1, 0, 1]);
    number(&mut shc, 0);
    number(&mut shc, 255);
    let decoded = decode(Kind::Contours, Format::Shc, &shc).unwrap();
    assert_native_fidelity(&decoded.library);
    assert_eq!(decoded.library.entries[0].name, "Curve");
    let Payload::Contour(contour) = &decoded.library.entries[0].payload else {
        panic!("missing contour")
    };
    assert_eq!(
        (
            contour.points[1].input,
            contour.points[1].output,
            contour.points[1].corner
        ),
        (125, 170, true)
    );

    let mut shape = b"cush\0\0\0\x02\0\0\0\x01".to_vec();
    wide(&mut shape, "Knot", false);
    word(&mut shape, 0);
    number(&mut shape, 1);
    let mut shape_body = vec![4, b't', b'e', b's', b't'];
    for v in [1, 2, 21, 42] {
        number(&mut shape_body, v);
    }
    word(&mut shape_body, 0);
    word(&mut shape_body, 1);
    shape_body.extend([0; 22]);
    word(&mut shape_body, 1);
    for v in [0, 0x800000, 0x800000, 0x800000, 0x1000000, 0x800000] {
        number(&mut shape_body, v);
    }
    shape_body.resize(shape_body.len().next_multiple_of(4), 0);
    number(&mut shape, shape_body.len() as u32);
    shape.extend(shape_body);
    let decoded = decode(Kind::CustomShapes, Format::Csh, &shape).unwrap();
    assert_native_fidelity(&decoded.library);
    let Payload::Shape(shape) = &decoded.library.entries[0].payload else {
        panic!("missing shape")
    };
    assert_eq!(shape.bounds, [1, 2, 21, 42]);
    assert_eq!(shape.paths().unwrap()[0].points[0].anchor, (20.0, 10.0));

    let tile = [15, 23, 37, 255, 48, 53, 75, 255];
    let pattern = pictura_codec::encode_rgb_pattern("Tile", "tile-id", 2, 1, &tile).unwrap();
    let mut pat = b"8BPT\0\x01\0\0\0\x01".to_vec();
    pat.extend(pattern);
    let decoded = decode(Kind::Patterns, Format::Pat, &pat).unwrap();
    assert_native_fidelity(&decoded.library);
    assert_eq!(decoded.library.entries[0].name, "Tile");
    let Payload::Pattern(pattern) = &decoded.library.entries[0].payload else {
        panic!("missing pattern")
    };
    assert_eq!(pattern.rgba, tile);

    let mut style = b"\0\x028BSL\0\x03\0\0\0\0\0\0\0\x01".to_vec();
    let mut record = Vec::new();
    descriptor(
        &mut record,
        &object(
            *b"Styl",
            vec![(*b"Nm  ", ActionValue::Text("Shadow".into()))],
        ),
    );
    let effect = object(*b"Lefx", vec![(*b"Scl ", ActionValue::Double(47.0))]);
    descriptor(
        &mut record,
        &object(
            *b"Styl",
            vec![(*b"Lefx", ActionValue::Descriptor(Box::new(effect.clone())))],
        ),
    );
    number(&mut style, record.len() as u32);
    style.extend(record);
    let decoded = decode(Kind::Styles, Format::Asl, &style).unwrap();
    assert_native_fidelity(&decoded.library);
    assert_eq!(decoded.library.entries[0].name, "Shadow");
    assert_eq!(
        decoded.library.entries[0].payload,
        Payload::Style(Style {
            effects: Some(effect),
            blend_options: None,
        })
    );

    let mut tpl = b"8BTP\0\0\0\x03\0\0\0\x018BIMtptp".to_vec();
    let mut record = vec![0, 0, 0, 1];
    wide(&mut record, "Tool", false);
    let mut tool = object(*b"Brsh", vec![(*b"Opct", ActionValue::Integer(42))]);
    tool.class.id = ActionKey::String(b"paintbrushTool".to_vec());
    descriptor(&mut record, &tool);
    number(&mut tpl, record.len() as u32);
    tpl.extend(record);
    let decoded = decode(Kind::Tools, Format::Tpl, &tpl).unwrap();
    assert_native_fidelity(&decoded.library);
    assert_eq!(decoded.library.entries[0].name, "Tool");
    assert_eq!(decoded.library.entries[0].payload, Payload::Tool(tool));

    let stop = object(
        *b"Clrt",
        vec![
            (*b"Lctn", ActionValue::Integer(1024)),
            (*b"Mdpn", ActionValue::Integer(65)),
            (
                *b"Type",
                ActionValue::Enumerated {
                    kind: ActionKey::Code(*b"Clry"),
                    value: ActionKey::Code(*b"FrgC"),
                },
            ),
        ],
    );
    let opacity = object(
        *b"TrnS",
        vec![
            (*b"Lctn", ActionValue::Integer(0)),
            (*b"Opct", ActionValue::Double(70.0)),
        ],
    );
    let gradient = object(
        *b"Grdn",
        vec![
            (*b"Nm  ", ActionValue::Text("Ramp".into())),
            (
                *b"Clrs",
                ActionValue::List(vec![ActionValue::Descriptor(Box::new(stop))]),
            ),
            (
                *b"Trns",
                ActionValue::List(vec![ActionValue::Descriptor(Box::new(opacity))]),
            ),
        ],
    );
    let nested = object(
        *b"Grdn",
        vec![(
            *b"Grad",
            ActionValue::Descriptor(Box::new(gradient.clone())),
        )],
    );
    let mut grd = b"8BGR\0\x05".to_vec();
    descriptor(
        &mut grd,
        &object(
            *b"null",
            vec![(
                *b"GrdL",
                ActionValue::List(vec![ActionValue::Descriptor(Box::new(nested))]),
            )],
        ),
    );
    let decoded = decode(Kind::Gradients, Format::Grd, &grd).unwrap();
    assert_native_fidelity(&decoded.library);
    assert_eq!(decoded.library.entries[0].name, "Ramp");
    assert_eq!(
        decoded.library.entries[0].payload,
        Payload::Gradient(gradient)
    );

    let mut abr = vec![0, 10, 0, 1];
    let mut sample = vec![3, b't', b'i', b'p'];
    sample.extend([0; 10]);
    for value in [0, 0, 2, 2] {
        number(&mut sample, value);
    }
    word(&mut sample, 8);
    sample.extend([0, 0, 31, 200, 255]);
    let mut samples = Vec::new();
    number(&mut samples, sample.len() as u32);
    samples.extend(sample);
    samples.resize(samples.len().next_multiple_of(4), 0);
    tagged(&mut abr, b"samp", &samples);
    let mut tip = object(*b"samp", vec![(*b"Dmtr", ActionValue::Integer(32))]);
    tip.items.push((
        ActionKey::String(b"sampledData".to_vec()),
        ActionValue::Text("tip".into()),
    ));
    let brush = object(
        *b"Brsh",
        vec![
            (*b"Nm  ", ActionValue::Text("Sampled".into())),
            (*b"Brsh", ActionValue::Descriptor(Box::new(tip))),
        ],
    );
    let mut desc = Vec::new();
    descriptor(
        &mut desc,
        &object(
            *b"null",
            vec![(
                *b"Brsh",
                ActionValue::List(vec![ActionValue::Descriptor(Box::new(brush.clone()))]),
            )],
        ),
    );
    tagged(&mut abr, b"desc", &desc);
    let decoded = decode(Kind::Brushes, Format::Abr, &abr).unwrap();
    assert_native_fidelity(&decoded.library);
    let entry = &decoded.library.entries[0];
    assert_eq!(entry.name, "Sampled");
    let Payload::Brush(sample) = &entry.payload else {
        panic!("missing brush")
    };
    assert_eq!(sample.coverage, [0, 31, 200, 255]);
    assert_eq!(sample.settings, brush);
}

fn tagged(out: &mut Vec<u8>, key: &[u8; 4], data: &[u8]) {
    out.extend_from_slice(b"8BIM");
    out.extend_from_slice(key);
    number(out, data.len() as u32);
    out.extend_from_slice(data);
    out.extend(std::iter::repeat_n(0, (4 - data.len() % 4) % 4));
}

#[test]
fn preset_libraries_report_partial_import() {
    let mut file = Vec::new();
    aco_colors(
        &mut file,
        2,
        &[
            (0, [0, 0, 0, 0], "First"),
            (99, [0, 0, 0, 0], "Unsupported"),
            (0, [65535, 0, 0, 0], "Last"),
        ],
    );
    let report = decode(Kind::Swatches, Format::Aco, &file).unwrap();
    assert_eq!(
        report.library.entries,
        [
            swatch("First", Color::Rgb([0.0, 0.0, 0.0])),
            swatch("Last", Color::Rgb([1.0, 0.0, 0.0])),
        ]
    );
    assert_eq!(report.diagnostics.len(), 1);
    assert!(report.diagnostics[0].message.contains("Unsupported"));

    let unsupported = object(
        *b"Clrt",
        vec![
            (*b"Lctn", ActionValue::Integer(0)),
            (
                *b"Type",
                ActionValue::Enumerated {
                    kind: ActionKey::Code(*b"Clry"),
                    value: ActionKey::Code(*b"UsrS"),
                },
            ),
            (
                *b"Clr ",
                ActionValue::Descriptor(Box::new(object(*b"CMYC", vec![]))),
            ),
        ],
    );
    let valid = object(
        *b"Clrt",
        vec![
            (*b"Lctn", ActionValue::Integer(4096)),
            (
                *b"Type",
                ActionValue::Enumerated {
                    kind: ActionKey::Code(*b"Clry"),
                    value: ActionKey::Code(*b"FrgC"),
                },
            ),
        ],
    );
    let mixed = object(
        *b"Grdn",
        vec![
            (
                *b"Clrs",
                ActionValue::List(vec![
                    ActionValue::Descriptor(Box::new(unsupported)),
                    ActionValue::Descriptor(Box::new(valid)),
                ]),
            ),
            (*b"Trns", ActionValue::List(vec![])),
        ],
    );
    let nested = object(
        *b"Grdn",
        vec![(*b"Grad", ActionValue::Descriptor(Box::new(mixed)))],
    );
    let mut grd = b"8BGR\0\x05".to_vec();
    descriptor(
        &mut grd,
        &object(
            *b"null",
            vec![(
                *b"GrdL",
                ActionValue::List(vec![ActionValue::Descriptor(Box::new(nested))]),
            )],
        ),
    );
    let mixed = decode(Kind::Gradients, Format::Grd, &grd).unwrap();
    assert_eq!(mixed.library.entries.len(), 1);
    assert!(!mixed.diagnostics.is_empty());

    let empty = object(
        *b"Grdn",
        vec![
            (*b"Clrs", ActionValue::List(vec![])),
            (*b"Trns", ActionValue::List(vec![])),
        ],
    );
    let nested = object(
        *b"Grdn",
        vec![(*b"Grad", ActionValue::Descriptor(Box::new(empty)))],
    );
    let mut grd = b"8BGR\0\x05".to_vec();
    descriptor(
        &mut grd,
        &object(
            *b"null",
            vec![(
                *b"GrdL",
                ActionValue::List(vec![ActionValue::Descriptor(Box::new(nested))]),
            )],
        ),
    );
    let empty = decode(Kind::Gradients, Format::Grd, &grd).unwrap();
    assert!(empty.library.entries.is_empty());
    assert!(!empty.diagnostics.is_empty());

    let mut tpl = b"8BTP\0\0\0\x03\0\0\0\x01".to_vec();
    let mut tools = Vec::new();
    number(&mut tools, 3);
    let mut supported = object(*b"Brsh", vec![(*b"Opct", ActionValue::Integer(37))]);
    supported.class.id = ActionKey::String(b"paintbrushTool".to_vec());
    wide(&mut tools, "Usable", false);
    descriptor(&mut tools, &supported);
    wide(&mut tools, "Bad descriptor", false);
    number(&mut tools, 15);
    wide(&mut tools, "Unsafe to resume", false);
    descriptor(&mut tools, &supported);
    tagged(&mut tpl, b"tptp", &tools);
    let report = decode(Kind::Tools, Format::Tpl, &tpl).unwrap();
    assert_eq!(report.library.entries.len(), 1);
    assert_eq!(report.library.entries[0].name, "Usable");
    assert_eq!(report.diagnostics.len(), 1);
}

#[test]
fn preset_libraries_reject_invalid_input() {
    let bad: &[(Format, &[u8])] = &[
        (Format::Aco, b"\x00\x01\xff\xff"),
        (Format::Aco, b"\x00\x03\x00\x00"),
        (Format::Ase, b"ASEF\x00\x01\x00\x00\xff\xff\xff\xff"),
        (
            Format::Ase,
            b"ASEF\x00\x01\x00\x00\x00\x00\x00\x01\x00\x01\xff\xff\xff\xff",
        ),
        (Format::Native, b"KPPRESET\x00\x01\x01\xff\xff\xff\xff"),
    ];
    for (format, bytes) in bad {
        assert!(decode(Kind::Swatches, *format, bytes).is_err());
    }
    for (kind, format, header) in [
        (Kind::Brushes, Format::Abr, &b"\0\x0a\0\x01bad!"[..]),
        (Kind::Gradients, Format::Grd, &b"8BGR\0\x05\0\0\0\x10"[..]),
        (
            Kind::Styles,
            Format::Asl,
            &b"\0\x028BSL\0\x03\xff\xff\xff\xff"[..],
        ),
        (
            Kind::Patterns,
            Format::Pat,
            &b"8BPT\0\x01\xff\xff\xff\xff"[..],
        ),
        (
            Kind::Contours,
            Format::Shc,
            &b"8BFS\0\x01\xff\xff\xff\xff"[..],
        ),
        (
            Kind::CustomShapes,
            Format::Csh,
            &b"cush\0\0\0\x02\xff\xff\xff\xff"[..],
        ),
        (
            Kind::Tools,
            Format::Tpl,
            &b"8BTP\0\0\0\x03\xff\xff\xff\xff"[..],
        ),
    ] {
        assert!(decode(kind, format, header).is_err(), "{format:?}");
    }
    assert!(decode(Kind::Gradients, Format::Aco, &[0, 1, 0, 0]).is_err());
}

#[test]
fn preset_native_sets_round_trip() {
    for kind in Kind::ALL {
        let entries = if kind == Kind::Swatches {
            vec![
                swatch("正", Color::Gray(0.35)),
                swatch("正", Color::Rgb([0.0, 0.5, 1.0])),
            ]
        } else {
            vec![
                Preset {
                    name: "正".into(),
                    payload: Payload::BuiltIn(5),
                    opaque: vec![1, 0, 255],
                },
                Preset {
                    name: "正".into(),
                    payload: Payload::BuiltIn(0),
                    opaque: Vec::new(),
                },
            ]
        };
        for entries in [entries, Vec::new()] {
            let library = Library { kind, entries };
            let bytes = encode_native(&library).unwrap();
            assert_eq!(
                decode(kind, Format::Native, &bytes).unwrap().library,
                library
            );
        }
    }
}

#[test]
fn preset_swatches_round_trip_exchange() {
    let library = Library {
        kind: Kind::Swatches,
        entries: vec![
            swatch("红", Color::Rgb([0.17, 0.98, 0.323])),
            swatch("Ink", Color::Cmyk([0.42, 0.98, 0.01, 0.165])),
            swatch("Lab", Color::Lab([50.234, -50.887, 12.125])),
            swatch("Gray", Color::Gray(0.25321)),
        ],
    };
    for format in [Format::Aco, Format::Ase] {
        let file = encode_swatches(format, &library).unwrap();
        let output = decode(Kind::Swatches, format, &file).unwrap().library;
        assert_eq!(output.entries.len(), library.entries.len());
        for (source, decoded) in library.entries.iter().zip(output.entries) {
            assert_eq!(source.name, decoded.name);
            let (Payload::Swatch(source), Payload::Swatch(decoded)) =
                (&source.payload, decoded.payload)
            else {
                unreachable!()
            };
            assert_eq!(source.role, decoded.role);
            let (before, after, aco_tolerance) = match (source.color, decoded.color) {
                (Color::Rgb(a), Color::Rgb(b)) => (a.to_vec(), b.to_vec(), 1.0 / 65535.0),
                (Color::Cmyk(a), Color::Cmyk(b)) => (a.to_vec(), b.to_vec(), 1.0 / 65535.0),
                (Color::Lab(a), Color::Lab(b)) => (a.to_vec(), b.to_vec(), 0.01),
                (Color::Gray(a), Color::Gray(b)) => (vec![a], vec![b], 0.0001),
                _ => panic!("swatch color model changed during exchange"),
            };
            let tolerance = if format == Format::Aco {
                aco_tolerance
            } else {
                0.00001
            };
            for (before, after) in before.into_iter().zip(after) {
                assert!(
                    (before - after).abs() <= tolerance,
                    "{format:?}: {before} != {after}"
                );
            }
        }
    }
    let mut invalid = library;
    let Payload::Swatch(swatch) = &mut invalid.entries[0].payload else {
        unreachable!()
    };
    swatch.alpha = 0.5;
    assert!(encode_swatches(Format::Aco, &invalid).is_err());
    assert!(encode_swatches(Format::Ase, &invalid).is_err());
}

#[test]
fn native_tool_preset_preserves_opaque_options() {
    let mut tool = object(
        *b"Brsh",
        vec![
            (*b"Opct", ActionValue::Integer(37)),
            (*b"Flw ", ActionValue::Integer(58)),
        ],
    );
    tool.class.id = ActionKey::String(b"move".to_vec());
    let options = br#"{"move":{"autoSelect":true},"type":{"size":42}}"#.to_vec();
    let library = Library {
        kind: Kind::Tools,
        entries: vec![Preset {
            name: "Move preset".into(),
            payload: Payload::Tool(tool),
            opaque: options.clone(),
        }],
    };
    let bytes = encode_native(&library).unwrap();
    let decoded = decode(Kind::Tools, Format::Native, &bytes).unwrap().library;
    assert_eq!(decoded, library);
    assert_eq!(decoded.entries[0].opaque, options);
}

#[test]
fn native_tool_preset_keeps_unknown_opaque_bytes() {
    let mut tool = object(*b"Brsh", vec![]);
    tool.class.id = ActionKey::String(b"brush".to_vec());
    let opaque = vec![0xff, 0x00, 0x7f, b'{'];
    let library = Library {
        kind: Kind::Tools,
        entries: vec![Preset {
            name: "Opaque".into(),
            payload: Payload::Tool(tool),
            opaque: opaque.clone(),
        }],
    };
    let first = encode_native(&library).unwrap();
    let decoded = decode(Kind::Tools, Format::Native, &first).unwrap().library;
    assert_eq!(decoded.entries[0].opaque, opaque);
    let second = encode_native(&decoded).unwrap();
    assert_eq!(
        decode(Kind::Tools, Format::Native, &second)
            .unwrap()
            .library
            .entries[0]
            .opaque,
        opaque
    );
}

#[test]
fn pat_export_round_trips() {
    let rgb = PatternPixels {
        pattern_id: "rgb-id".into(),
        width: 2,
        height: 2,
        rgba: vec![
            10, 20, 30, 255, 40, 50, 60, 128, 70, 80, 90, 255, 100, 110, 120, 0,
        ],
    };
    let gray = PatternPixels {
        pattern_id: "gray-id".into(),
        width: 2,
        height: 2,
        rgba: vec![
            10, 10, 10, 255, 40, 40, 40, 255, 70, 70, 70, 255, 100, 100, 100, 255,
        ],
    };
    let entry = |name: &str, pattern: PatternPixels| Preset {
        name: name.into(),
        payload: Payload::Pattern(pattern),
        opaque: Vec::new(),
    };

    let rgb_file = encode_pat(&Library {
        kind: Kind::Patterns,
        entries: vec![entry("Rgb", rgb.clone())],
    })
    .unwrap();
    assert_eq!(&rgb_file[..6], b"8BPT\0\x01");
    assert_eq!(
        u32::from_be_bytes(rgb_file[14..18].try_into().unwrap()),
        3,
        "RGB mode"
    );
    assert_eq!(pat_color_slots(&rgb_file), 24);

    let gray_file = encode_pat(&Library {
        kind: Kind::Patterns,
        entries: vec![entry("Gray", gray.clone())],
    })
    .unwrap();
    assert_eq!(
        u32::from_be_bytes(gray_file[14..18].try_into().unwrap()),
        1,
        "Grayscale mode"
    );

    let library = Library {
        kind: Kind::Patterns,
        entries: vec![entry("Rgb", rgb.clone()), entry("Gray", gray.clone())],
    };
    let file = encode_pat(&library).unwrap();
    let decoded = decode(Kind::Patterns, Format::Pat, &file).unwrap();
    assert_eq!(decoded.library.entries.len(), 2);
    assert_eq!(decoded.library.entries[0].name, "Rgb");
    assert_eq!(decoded.library.entries[1].name, "Gray");
    assert_eq!(decoded.library.entries[0].payload, Payload::Pattern(rgb));
    assert_eq!(decoded.library.entries[1].payload, Payload::Pattern(gray));
}

#[test]
fn pat_export_fills_an_empty_pattern_id() {
    let pattern = PatternPixels {
        pattern_id: String::new(),
        width: 2,
        height: 1,
        rgba: vec![1, 2, 3, 255, 4, 5, 6, 255],
    };
    let library = Library {
        kind: Kind::Patterns,
        entries: vec![Preset {
            name: "Defined".into(),
            payload: Payload::Pattern(pattern.clone()),
            opaque: Vec::new(),
        }],
    };
    let file = encode_pat(&library).unwrap();
    let decoded = decode(Kind::Patterns, Format::Pat, &file).unwrap();
    let Payload::Pattern(exported) = &decoded.library.entries[0].payload else {
        panic!("missing pattern")
    };
    assert!(!exported.pattern_id.is_empty());
    assert_eq!(
        exported.pattern_id,
        pictura_codec::preset_library::document_pattern_id(&pattern)
    );
}

fn pat_color_slots(bytes: &[u8]) -> u32 {
    let mut at = 10;
    at += 4;
    at += 4;
    at += 4;
    let name_len = u32::from_be_bytes(bytes[at..at + 4].try_into().unwrap()) as usize;
    at += 4 + name_len * 2;
    let id_len = bytes[at] as usize;
    at += 1 + id_len;
    assert_eq!(u32::from_be_bytes(bytes[at..at + 4].try_into().unwrap()), 3);
    at += 4;
    let list_len = u32::from_be_bytes(bytes[at..at + 4].try_into().unwrap()) as usize;
    at += 4;
    assert_eq!(at + list_len, bytes.len());
    u32::from_be_bytes(bytes[at + 16..at + 20].try_into().unwrap())
}

#[test]
fn pat_export_reports_unrepresentable_entries() {
    let builtin = Library {
        kind: Kind::Patterns,
        entries: vec![Preset {
            name: "Built-in".into(),
            payload: Payload::BuiltIn(0),
            opaque: Vec::new(),
        }],
    };
    assert!(encode_pat(&builtin).is_err());

    let bad = Library {
        kind: Kind::Patterns,
        entries: vec![Preset {
            name: "Bad".into(),
            payload: Payload::Pattern(PatternPixels {
                pattern_id: "x".into(),
                width: 2,
                height: 2,
                rgba: vec![0; 15],
            }),
            opaque: Vec::new(),
        }],
    };
    assert!(encode_pat(&bad).is_err());

    let oversized = Library {
        kind: Kind::Patterns,
        entries: vec![Preset {
            name: "Oversized".into(),
            payload: Payload::Pattern(PatternPixels {
                pattern_id: "big".into(),
                width: 4097,
                height: 4096,
                rgba: Vec::new(),
            }),
            opaque: Vec::new(),
        }],
    };
    assert!(encode_pat(&oversized).is_err());

    let wrong_kind = Library {
        kind: Kind::Gradients,
        entries: Vec::new(),
    };
    assert!(encode_pat(&wrong_kind).is_err());
}

#[test]
fn pat_indexed_standalone_decodes_palette_and_transparency() {
    let mut palette = [0u8; 768];
    palette[..6].copy_from_slice(&[0, 0, 0, 3, 0, 0]);

    let mut file = b"8BPT\0\x01".to_vec();
    number(&mut file, 1);
    number(&mut file, 1);
    number(&mut file, 2);
    word(&mut file, 2);
    word(&mut file, 2);
    wide(&mut file, "Indexed", false);
    file.push(3);
    file.extend_from_slice(b"idx");
    file.extend_from_slice(&palette);
    word(&mut file, 2);
    word(&mut file, 1);
    number(&mut file, 3);
    let mut list = Vec::new();
    for value in [0, 0, 2, 2, 1] {
        number(&mut list, value);
    }
    number(&mut list, 1);
    number(&mut list, 27);
    number(&mut list, 8);
    for value in [0, 0, 2, 2] {
        number(&mut list, value);
    }
    word(&mut list, 8);
    list.push(0);
    list.extend_from_slice(&[0, 1, 1, 0]);
    number(&mut list, 0);
    number(&mut list, 0);
    number(&mut file, list.len() as u32);
    file.extend_from_slice(&list);

    let decoded = decode(Kind::Patterns, Format::Pat, &file).unwrap();
    assert_eq!(decoded.library.entries.len(), 1);
    assert_eq!(decoded.library.entries[0].name, "Indexed");
    let Payload::Pattern(pattern) = &decoded.library.entries[0].payload else {
        panic!("missing pattern")
    };
    assert_eq!(
        pattern.rgba,
        vec![0, 0, 0, 255, 3, 0, 0, 0, 3, 0, 0, 0, 0, 0, 0, 255]
    );
}

/// A pattern record as a style retains it: length-prefixed and padded to four.
fn retained_pattern(id: &str, rgba: &[u8; 8]) -> Vec<u8> {
    let record = pictura_codec::encode_rgba_pattern(id, id, 2, 1, rgba).unwrap();
    let mut out = (record.len() as u32).to_be_bytes().to_vec();
    out.extend(record);
    out.resize(out.len().next_multiple_of(4), 0);
    out
}

fn style_entry(name: &str, distance: f64, opaque: Vec<u8>) -> Preset {
    let shadow = object(
        *b"DrSh",
        vec![
            (*b"enab", ActionValue::Boolean(true)),
            (
                *b"Dstn",
                ActionValue::UnitFloat {
                    unit: *b"#Pxl",
                    value: distance,
                },
            ),
        ],
    );
    let mut lefx = object(
        *b"Lefx",
        vec![(*b"DrSh", ActionValue::Descriptor(Box::new(shadow)))],
    );
    // The reader keeps the patterns block only for a style that can use it.
    if !opaque.is_empty() {
        let pattern = object(
            *b"Ptrn",
            vec![(*b"Idnt", ActionValue::Text("tile-id".into()))],
        );
        let overlay = object(
            *b"patF",
            vec![
                (*b"enab", ActionValue::Boolean(true)),
                (*b"Ptrn", ActionValue::Descriptor(Box::new(pattern))),
            ],
        );
        lefx.items.push((
            ActionKey::String(b"patternFill".to_vec()),
            ActionValue::Descriptor(Box::new(overlay)),
        ));
    }
    Preset {
        name: name.into(),
        payload: Payload::Style(Style {
            effects: Some(lefx),
            blend_options: None,
        }),
        opaque,
    }
}

/// The length of every style record, walking past the patterns block.
fn asl_record_lengths(file: &[u8]) -> Vec<usize> {
    let be = |at: usize| u32::from_be_bytes(file[at..at + 4].try_into().unwrap()) as usize;
    let mut at = 8;
    at += 4 + be(at);
    let count = be(at);
    at += 4;
    (0..count)
        .map(|_| {
            let length = be(at);
            at += 4 + length;
            length
        })
        .collect()
}

#[test]
fn asl_export_round_trips() {
    let tile = [15, 23, 37, 255, 48, 53, 75, 255];
    let library = Library {
        kind: Kind::Styles,
        entries: vec![
            style_entry("Pattern style", 7.0, retained_pattern("tile-id", &tile)),
            style_entry("正 shadow", 12.0, Vec::new()),
        ],
    };
    let file = encode_asl(&library).unwrap();
    assert_eq!(&file[..8], b"\0\x028BSL\0\x03");
    assert!(asl_record_lengths(&file).iter().all(|n| n % 4 == 0));
    let decoded = decode(Kind::Styles, Format::Asl, &file).unwrap();
    assert!(decoded.diagnostics.is_empty(), "{:?}", decoded.diagnostics);
    let entries = &decoded.library.entries;
    assert_eq!(entries.len(), 2);
    for (got, want) in entries.iter().zip(&library.entries) {
        assert_eq!(got.name, want.name);
        assert_eq!(got.payload, want.payload);
    }
    let patterns = style_patterns(&entries[0].opaque).unwrap();
    assert_eq!(patterns.len(), 1);
    assert_eq!(patterns[0].1.pattern_id, "tile-id");
    assert_eq!(patterns[0].1.rgba, tile);
    assert_eq!(encode_asl(&library).unwrap(), file, "deterministic output");
}

#[test]
fn asl_export_writes_shared_patterns_once() {
    let tile = [1, 2, 3, 255, 4, 5, 6, 255];
    let shared = retained_pattern("shared-id", &tile);
    let file = encode_asl(&Library {
        kind: Kind::Styles,
        entries: vec![
            style_entry("One", 3.0, shared.clone()),
            style_entry("Two", 4.0, shared.clone()),
        ],
    })
    .unwrap();
    let block = u32::from_be_bytes(file[8..12].try_into().unwrap()) as usize;
    assert_eq!(block, shared.len());
    let patterns = style_patterns(&file[12..12 + block]).unwrap();
    assert_eq!(patterns.len(), 1);
}

fn blend_style() -> (Style, StyleBlendOptions) {
    let shadow = object(*b"DrSh", vec![(*b"enab", ActionValue::Boolean(true))]);
    let lefx = object(
        *b"Lefx",
        vec![(*b"DrSh", ActionValue::Descriptor(Box::new(shadow)))],
    );
    let options = StyleBlendOptions {
        mode: BlendMode::Multiply,
        opacity: 50,
        fill_opacity: 25,
        knockout: Knockout::Deep,
        blend_clipped: false,
        blend_interior: true,
        transparency_shapes: false,
        layer_mask_hides_effects: true,
        vector_mask_hides_effects: true,
        blend_if: BlendIf {
            composite_source: (u16::from_be_bytes([10, 20]), u16::from_be_bytes([200, 220])),
            composite_dest: (0, 65535),
            channel_ranges: vec![((0, u16::from_be_bytes([5, 15])), (0, 65535))],
        },
        restricted_channels: vec![1, 2],
    };
    let mut blend = options.to_descriptor();
    blend.items.push((
        ActionKey::String(b"unknownKey".to_vec()),
        ActionValue::Text("kept".into()),
    ));
    (
        Style {
            effects: Some(lefx),
            blend_options: Some(blend),
        },
        options,
    )
}

#[test]
fn asl_blend_options_round_trip() {
    let (style, options) = blend_style();
    let library = Library {
        kind: Kind::Styles,
        entries: vec![Preset {
            name: "Blended".into(),
            payload: Payload::Style(style.clone()),
            opaque: Vec::new(),
        }],
    };
    let file = encode_asl(&library).unwrap();
    let decoded = decode(Kind::Styles, Format::Asl, &file).unwrap();
    assert!(decoded.diagnostics.is_empty(), "{:?}", decoded.diagnostics);
    assert_eq!(decoded.library.entries[0].payload, Payload::Style(style));
    let Payload::Style(got) = &decoded.library.entries[0].payload else {
        panic!("missing style")
    };
    let raw = got.blend_options.as_ref().expect("blendOptions present");
    assert_eq!(
        StyleBlendOptions::from_descriptor(raw),
        options,
        "every typed field round-trips"
    );
    let again = encode_asl(&decoded.library).unwrap();
    let decoded_again = decode(Kind::Styles, Format::Asl, &again).unwrap();
    assert_eq!(decoded_again.library, decoded.library);
}

#[test]
fn asl_blend_options_only() {
    let options = StyleBlendOptions {
        mode: BlendMode::Screen,
        opacity: 40,
        ..StyleBlendOptions::default()
    };
    let mut file = b"\0\x028BSL\0\x03\0\0\0\0\0\0\0\x01".to_vec();
    let mut record = Vec::new();
    descriptor(
        &mut record,
        &object(
            *b"null",
            vec![(*b"Nm  ", ActionValue::Text("Blend only".into()))],
        ),
    );
    let mut styl = object(*b"Styl", Vec::new());
    styl.items.push((
        ActionKey::String(b"blendOptions".to_vec()),
        ActionValue::Descriptor(Box::new(options.to_descriptor())),
    ));
    descriptor(&mut record, &styl);
    number(&mut file, record.len() as u32);
    file.extend(record);
    let decoded = decode(Kind::Styles, Format::Asl, &file).unwrap();
    assert!(decoded.diagnostics.is_empty(), "{:?}", decoded.diagnostics);
    let Payload::Style(style) = &decoded.library.entries[0].payload else {
        panic!("missing style")
    };
    assert!(style.effects.is_none());
    let raw = style.blend_options.as_ref().expect("blendOptions present");
    assert_eq!(StyleBlendOptions::from_descriptor(raw), options);
}

#[test]
fn native_style_blend_round_trip() {
    let (style, _) = blend_style();
    let library = Library {
        kind: Kind::Styles,
        entries: vec![Preset {
            name: "Blended".into(),
            payload: Payload::Style(style.clone()),
            opaque: Vec::new(),
        }],
    };
    let bytes = encode_native(&library).unwrap();
    let decoded = decode(Kind::Styles, Format::Native, &bytes).unwrap();
    assert_eq!(decoded.library, library);

    let legacy = style_entry("Legacy", 4.0, Vec::new());
    let Payload::Style(legacy_style) = &legacy.payload else {
        unreachable!()
    };
    let effects = legacy_style.effects.as_ref().unwrap();
    let effects_bytes = write_action_descriptor(effects, false);
    let mut record = Vec::new();
    number(&mut record, legacy.name.len() as u32);
    record.extend_from_slice(legacy.name.as_bytes());
    number(&mut record, 0);
    record.push(6);
    number(&mut record, effects_bytes.len() as u32);
    record.extend_from_slice(&effects_bytes);
    let mut bytes = b"KPPRESET\0\x01".to_vec();
    bytes.push(Kind::Styles as u8);
    number(&mut bytes, 1);
    number(&mut bytes, record.len() as u32);
    bytes.extend_from_slice(&record);
    let decoded = decode(Kind::Styles, Format::Native, &bytes).unwrap();
    assert_eq!(decoded.library.entries[0].payload, legacy.payload);

    let empty_bytes = write_action_descriptor(&object(*b"Styl", Vec::new()), false);
    let mut record = Vec::new();
    number(&mut record, 5);
    record.extend_from_slice(b"Empty");
    number(&mut record, 0);
    record.push(6);
    number(&mut record, empty_bytes.len() as u32);
    record.extend_from_slice(&empty_bytes);
    let mut bytes = b"KPPRESET\0\x01".to_vec();
    bytes.push(Kind::Styles as u8);
    number(&mut bytes, 1);
    number(&mut bytes, record.len() as u32);
    bytes.extend_from_slice(&record);
    assert!(decode(Kind::Styles, Format::Native, &bytes).is_err());
}

#[test]
fn asl_export_reports_non_style_entries() {
    let error = encode_asl(&Library {
        kind: Kind::Styles,
        entries: vec![
            style_entry("Fine", 3.0, Vec::new()),
            swatch("Red swatch", Color::Rgb([1.0, 0.0, 0.0])),
        ],
    })
    .unwrap_err();
    assert!(error.message.contains("Red swatch"), "{}", error.message);
    let error = encode_asl(&Library {
        kind: Kind::Styles,
        entries: vec![style_entry("Broken", 3.0, vec![0, 0, 0, 99])],
    })
    .unwrap_err();
    assert!(error.message.contains("Broken"), "{}", error.message);
}
