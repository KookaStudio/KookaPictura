use super::{add_type_layer, re_render_type_layers, replace_type_layer, type_layer_spec};
use crate::{resolve_path, resolve_path_mut};
use pictura_codec::DescValue;
use pictura_core::{BitDepth, ColorMode, Document, TypeSpec};

#[test]
fn refreshing_type_preserves_descriptors_and_imported_mixed_runs() {
    let mut doc = Document::new(200, 100, ColorMode::Rgb, BitDepth::Eight);
    let mut spec = TypeSpec::new("Mixed", "Liberation Sans", 24.0);
    spec.origin = (10.0, 45.0);
    let mixed = add_type_layer(&mut doc, "", &spec);
    let layer = resolve_path_mut(&mut doc, &mixed).expect("mixed type layer");
    let source = b"<< /EngineDict <<
        /StyleRun << /RunArray [
        << /StyleSheet << /StyleSheetData << /Font 0 /FontSize 24.0 >> >> >>
        << /StyleSheet << /StyleSheetData << /Font 0 /FontSize 40.0 >> >> >> ]
        /RunLengthArray [ 2 4 ] >>
        /ParagraphRun << /RunArray [ << /ParagraphSheet << /Properties <<
        /Justification 0 >> >> >> ] >> >> >>";
    pictura_codec::parse_engine_data(source).expect("valid imported runs");
    let mut data = b"tdta".to_vec();
    data.extend_from_slice(&(source.len() as u32).to_be_bytes());
    data.extend_from_slice(source);
    let mut tool = layer.type_tool().expect("type tool").clone();
    tool.text_desc = pictura_codec::write_descriptor(&DescValue::Object {
        name: String::new(),
        class_id: b"TxLr".to_vec(),
        items: vec![
            (b"Txt ".to_vec(), DescValue::Text("Mixed\0".into())),
            (b"EngineData".to_vec(), DescValue::Raw(data)),
        ],
    })
    .into();
    pictura_codec::edit_layer(layer, |parts| {
        let block = parts
            .extra_blocks
            .iter_mut()
            .find(|block| &block.key == b"TySh")
            .expect("type block");
        block.data = pictura_codec::encode_type_tool(&tool).into();
        parts.type_tool = Some(tool);
    });
    let saved_mixed = layer.clone();

    spec.text = "Uniform\rSecond line".into();
    let uniform = add_type_layer(&mut doc, &mixed, &spec);
    let layer = resolve_path_mut(&mut doc, &uniform).expect("uniform type layer");
    layer.rect.left += 7;
    layer.rect.right += 7;
    let tool_before = layer.type_tool().expect("type tool").clone();

    assert_eq!(re_render_type_layers(&mut doc), 1);
    assert_eq!(resolve_path(&doc, &mixed), Some(&saved_mixed));
    let layer = resolve_path(&doc, &uniform).expect("refreshed type layer");
    assert_eq!(layer.type_tool(), Some(&tool_before));
}

#[test]
fn text_too_tall_for_its_box_still_commits_and_comes_back() {
    let turn = |s: f64, c: f64| [c, s, -s, c];
    for matrix in [TypeSpec::IDENTITY, turn(0.28, 0.96)] {
        let mut doc = Document::new(400, 300, ColorMode::Rgb, BitDepth::Eight);
        let mut spec = TypeSpec::new("aaaa bbbb", "Liberation Sans", 48.0);
        spec.origin = (60.0, 60.0);
        spec.matrix = matrix;
        spec.box_bounds = Some([0.0, 0.0, 240.0, 60.0]);
        let path = add_type_layer(&mut doc, "", &spec);
        let ink = |doc: &Document| {
            let layer = resolve_path(doc, &path).expect("type layer");
            let alpha = crate::channel(layer, -1).expect("alpha");
            alpha.iter().filter(|&&a| a > 0).count()
        };
        let small = ink(&doc);
        assert!(small > 0);

        let mut edited = type_layer_spec(resolve_path(&doc, &path).unwrap()).unwrap();
        edited.text = "aaaa bbbb cccc".into();
        edited.character.size = 144.0;
        assert!(replace_type_layer(&mut doc, &path, &edited));
        assert_eq!(ink(&doc), 0, "no line fits the box");
        let mut reopened = type_layer_spec(resolve_path(&doc, &path).unwrap()).unwrap();
        assert_eq!(reopened.text, "aaaa bbbb cccc");
        assert_eq!(reopened.character.size, 144.0);
        assert_eq!(reopened.box_bounds, spec.box_bounds);
        assert!((reopened.origin.0 - 60.0).abs() < 1e-6);

        reopened.box_bounds = Some([0.0, 0.0, 380.0, 400.0]);
        assert!(replace_type_layer(&mut doc, &path, &reopened));
        assert!(ink(&doc) > small, "a taller box shows the text at 144 px");

        let mut blank = edited.clone();
        blank.text = "  ".into();
        assert!(!replace_type_layer(&mut doc, &path, &blank));
        assert!(!add_type_layer(&mut doc, "", &edited).is_empty());
    }
}

#[test]
fn boxed_text_with_no_visible_ink_still_commits() {
    let warp = pictura_core::warp::TextWarp {
        style: pictura_core::warp::WarpStyle::Arc,
        bend: 50.0,
        ..Default::default()
    };
    // Too tall for the box, and a blank first line above a line too tall.
    for (text, height) in [("aaaa", 60.0), ("\raaaa", 220.0)] {
        for warp in [pictura_core::warp::TextWarp::default(), warp] {
            let mut doc = Document::new(400, 400, ColorMode::Rgb, BitDepth::Eight);
            let mut spec = TypeSpec::new(text, "Liberation Sans", 144.0);
            spec.origin = (60.0, 60.0);
            spec.box_bounds = Some([0.0, 0.0, 300.0, height]);
            spec.warp = warp;
            let path = add_type_layer(&mut doc, "", &spec);
            assert!(!path.is_empty(), "{text:?} commits, warp {:?}", warp.style);
            let layer = resolve_path(&doc, &path).unwrap();
            let alpha = crate::channel(layer, -1).expect("alpha");
            assert!(alpha.iter().all(|&a| a == 0), "{text:?} has no ink");
            let mut back = type_layer_spec(layer).unwrap();
            assert_eq!(back.text, text);
            assert_eq!(back.warp, spec.warp);
            assert!((back.origin.0 - 60.0).abs() < 1e-6 && (back.origin.1 - 60.0).abs() < 1e-6);
            back.character.size = 24.0;
            assert!(replace_type_layer(&mut doc, &path, &back));
            let layer = resolve_path(&doc, &path).unwrap();
            let alpha = crate::channel(layer, -1).expect("alpha");
            assert!(alpha.iter().any(|&a| a > 0), "a smaller size shows it");
        }
    }
}
