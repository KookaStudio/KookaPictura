use super::*;
use crate::layer_effects::decode_stroke;
use crate::{layer_shape_paths, shape_fill_content};
use pictura_adjust::GradientKind;

fn import(svg: &str) -> SvgImport {
    import_svg(svg.as_bytes(), ImageBudget::default()).expect("the SVG imports")
}

fn svg(body: &str) -> String {
    format!(
        r#"<svg xmlns="http://www.w3.org/2000/svg" xmlns:xlink="http://www.w3.org/1999/xlink" width="80" height="60">{body}</svg>"#
    )
}

fn is_shape(layer: &Layer) -> bool {
    crate::is_shape_layer(layer)
}

fn names(layers: &[Layer]) -> Vec<&str> {
    layers.iter().map(|layer| layer.name.as_str()).collect()
}

/// The composite over white, as interleaved RGB.
fn on_white(doc: &Document) -> Vec<f64> {
    let out = crate::composite_rgba(doc);
    let plane = (out.width * out.height) as usize;
    let sample = |c: usize, i: usize| f64::from(out.data[c * plane + i]);
    (0..plane)
        .flat_map(|i| {
            let a = sample(3, i) / 255.0;
            [0, 1, 2].map(|c| sample(c, i) * a + 255.0 * (1.0 - a))
        })
        .collect()
}

/// Compare against `expected`: `edge` is the share of samples allowed to
/// differ by more than an antialiasing step.
fn assert_close(actual: &[f64], expected: &[f64], edge: f64) {
    assert_eq!(actual.len(), expected.len());
    let far = actual
        .iter()
        .zip(expected)
        .filter(|(a, b)| (*a - *b).abs() > 24.0)
        .count();
    let share = far as f64 / actual.len() as f64;
    assert!(share <= edge, "{share:.4} of the samples differ");
}

/// Compare with resvg at four times the size, averaged down: its own
/// antialiasing of small curves is off by up to a sixth of a pixel.
fn assert_matches_resvg(svg: &str, doc: &Document) {
    assert_close(&on_white(doc), &resvg_on_white::<4>(svg, doc), 0.004);
}

/// `svg` rendered by resvg over white at `N` times the size of `doc`,
/// averaged down, as interleaved RGB.
fn resvg_on_white<const N: usize>(svg: &str, doc: &Document) -> Vec<f64> {
    let tree = usvg::Tree::from_str(svg, &Default::default(), &Default::default()).unwrap();
    let (width, height) = (doc.width as usize, doc.height as usize);
    let mut pixmap = Pixmap::new((width * N) as u32, (height * N) as u32).unwrap();
    pixmap.fill(resvg::tiny_skia::Color::WHITE);
    let scale = Transform::from_scale(N as f32, N as f32);
    resvg::render(&tree, scale, &mut pixmap.as_mut());
    let mut expected = vec![0.0; width * height * 3];
    for (i, px) in pixmap.data().chunks(4).enumerate() {
        let at = (i / (width * N) / N * width + i % (width * N) / N) * 3;
        for c in 0..3 {
            expected[at + c] += f64::from(px[c]) / (N * N) as f64;
        }
    }
    expected
}

#[test]
fn sniffs_svg_by_content() {
    for head in [
        "<svg xmlns='http://www.w3.org/2000/svg'>",
        "\u{feff}<?xml version='1.0'?>\n<!-- a > b -->\n<svg/>",
        "<!DOCTYPE svg PUBLIC '-//W3C//DTD SVG 1.1//EN' 'svg11.dtd'><svg>",
        "<!DOCTYPE svg [<!ENTITY a 'b'>]><svg>",
        "<s:svg xmlns:s='http://www.w3.org/2000/svg'>",
    ] {
        assert!(sniff_svg(head.as_bytes()), "{head}");
    }
    for head in [
        "<!DOCTYPE html><html><svg></svg></html>",
        "<html><svg/></html>",
        "<svgfoo>",
        "%PDF-1.7 <svg>",
        "\u{89}PNG",
        "",
    ] {
        assert!(!sniff_svg(head.as_bytes()), "{head}");
    }
}

#[test]
fn paths_and_colours_become_shape_layers() {
    let text = svg(r##"<style>.leaf { fill: rgb(10, 160, 40) }</style>
        <rect id="box" x="4" y="4" width="30" height="20" fill="#c83232"/>
        <circle id="dot" cx="56" cy="20" r="14" fill="royalblue" fill-opacity="0.5"/>
        <g transform="translate(10 30) scale(2)">
          <path id="leaf" class="leaf" d="M0 6 C4 -4 16 -4 20 6 Q10 16 0 6 Z"/>
        </g>"##);
    let imported = import(&text);
    assert!(imported.warnings.is_empty(), "{:?}", imported.warnings);
    let doc = imported.document;
    assert_eq!((doc.width, doc.height), (80, 60));
    assert_eq!(names(&doc.layers), ["box", "dot", "leaf"]);
    assert!(doc.layers.iter().all(is_shape));
    let fills: Vec<_> = doc.layers.iter().map(shape_fill_content).collect();
    assert_eq!(
        fills,
        [[200, 50, 50], [65, 105, 225], [10, 160, 40]].map(|c| Some(ShapeFill::Solid(c)))
    );
    assert_eq!(doc.layers[1].fill, 128);
    let corners = layer_shape_paths(&doc.layers[0], 80, 60).unwrap();
    assert_eq!(corners[0].points.len(), 4);
    assert_matches_resvg(&text, &doc);
}

#[test]
fn fill_rules_are_kept() {
    let path = "M 10 10 H 50 V 50 H 10 Z M 20 20 H 40 V 40 H 20 Z";
    for (rule, inner) in [("evenodd", 255.0), ("nonzero", 0.0)] {
        let text = svg(&format!(r#"<path fill-rule="{rule}" d="{path}"/>"#));
        let doc = import(&text).document;
        assert!(is_shape(&doc.layers[0]));
        let at = |x: usize, y: usize| on_white(&doc)[(y * 80 + x) * 3];
        assert_eq!((at(30, 30), at(12, 12)), (inner, 0.0), "{rule}");
    }
}

#[test]
fn gradients_become_gradient_fills() {
    let text = svg(r##"<defs>
          <linearGradient id="a" gradientTransform="rotate(30)">
            <stop offset="0" stop-color="#ff0000"/>
            <stop offset="0.5" stop-color="#00ff00"/>
            <stop offset="1" stop-color="#0000ff"/>
          </linearGradient>
          <radialGradient id="b" gradientUnits="userSpaceOnUse" cx="40" cy="30" r="25">
            <stop offset="0" stop-color="#ffffff"/>
            <stop offset="1" stop-color="#204060"/>
          </radialGradient>
        </defs>
        <rect width="80" height="60" fill="url(#b)"/>
        <g transform="translate(3 2)"><rect width="30" height="24" fill="url(#a)"/></g>"##);
    let doc = import(&text).document;
    let kinds: Vec<_> = doc
        .layers
        .iter()
        .map(|layer| match shape_fill_content(layer) {
            Some(ShapeFill::Gradient(params)) => params.kind,
            other => panic!("not a gradient: {other:?}"),
        })
        .collect();
    assert_eq!(kinds, [GradientKind::Radial, GradientKind::Linear]);
    assert_matches_resvg(&text, &doc);
}

#[test]
fn a_gradient_the_fill_cannot_hold_is_rasterized() {
    for gradient in [
        r#"<linearGradient id="g" spreadMethod="reflect" x2="0.3"><stop stop-color="red"/><stop offset="1"/></linearGradient>"#,
        r#"<linearGradient id="g"><stop stop-color="red" stop-opacity="0.2"/><stop offset="1"/></linearGradient>"#,
        r#"<radialGradient id="g"><stop stop-color="red"/><stop offset="1"/></radialGradient>"#,
    ] {
        let text = svg(&format!(
            r#"{gradient}<rect x="5" y="5" width="30" height="20" fill="url(#g)"/>"#
        ));
        let doc = import(&text).document;
        assert!(!is_shape(&doc.layers[0]), "{gradient}");
        assert_matches_resvg(&text, &doc);
    }
}

#[test]
fn strokes_become_an_effect_or_an_outline() {
    let text = svg(r##"
        <rect id="frame" x="8" y="8" width="24" height="16" fill="#ffd040" stroke="#203080" stroke-width="4"/>
        <path id="wave" d="M8 44 C20 28 40 60 70 40" fill="none" stroke="#a02060"
              stroke-width="5" stroke-linecap="round" stroke-dasharray="9 8"/>
        <circle id="ring" cx="58" cy="18" r="10" fill="#fff" stroke="#108040" stroke-width="3"/>"##);
    let doc = import(&text).document;
    assert_eq!(names(&doc.layers), ["frame", "wave", "ring", "ring Stroke"]);
    assert!(doc.layers.iter().all(is_shape));
    let stroke = decode_stroke(&doc.layers[0]).expect("an editable stroke");
    assert_eq!((stroke.size, stroke.position), (4, StrokePosition::Center));
    assert!(doc
        .layers
        .iter()
        .skip(1)
        .all(|l| decode_stroke(l).is_none()));
    assert_matches_resvg(&text, &doc);
}

#[test]
fn groups_keep_opacity_blend_and_clip() {
    let text = svg(
        r##"<clipPath id="c"><circle cx="50" cy="30" r="15"/></clipPath>
        <rect width="80" height="60" fill="#80c0ff"/>
        <g id="faded" opacity="0.5" style="mix-blend-mode:multiply">
          <rect x="5" y="5" width="20" height="20" fill="#c04040"/>
          <rect x="15" y="15" width="20" height="20" fill="#40c040"/>
        </g>
        <g id="clipped" clip-path="url(#c)">
          <rect x="30" y="10" width="20" height="40" fill="#802080"/>
          <rect x="50" y="10" width="20" height="40" fill="#e0a020"/>
        </g>
        <g id="plain"><rect width="6" height="6"/></g>
        <g opacity="0.25"><rect id="lone" x="70" width="6" height="6"/></g>"##,
    );
    let doc = import(&text).document;
    assert_eq!(
        names(&doc.layers),
        ["Shape 1", "faded", "clipped", "plain", "lone"]
    );
    let [_, faded, clipped, plain, lone] = doc.layers.as_slice() else {
        panic!("five layers");
    };
    assert!(faded.is_group() && clipped.is_group() && plain.is_group());
    assert_eq!((faded.opacity, faded.blend), (128, BlendMode::Multiply));
    assert_eq!(faded.children().len(), 2);
    assert!(clipped.vector_mask.is_some());
    assert_eq!(plain.blend, BlendMode::PassThrough);
    assert!(is_shape(lone));
    assert_eq!(lone.opacity, 64);
    assert_matches_resvg(&text, &doc);
}

#[test]
fn only_inexpressible_elements_are_rasterized() {
    let text = svg(r##"<defs>
          <pattern id="p" width="6" height="6" patternUnits="userSpaceOnUse">
            <rect width="3" height="6" fill="#d02020"/></pattern>
          <filter id="f"><feGaussianBlur stdDeviation="1.5"/></filter>
        </defs>
        <rect id="solid" width="20" height="20" fill="#2040a0"/>
        <rect id="striped" x="30" y="6" width="24" height="18" fill="url(#p)"/>
        <g transform="translate(12 6) scale(1.5)">
          <g id="soft" filter="url(#f)"><rect x="4" y="16" width="16" height="10"/></g>
        </g>"##);
    let doc = import(&text).document;
    assert_eq!(names(&doc.layers), ["solid", "striped", "soft"]);
    assert_eq!(
        doc.layers.iter().map(is_shape).collect::<Vec<_>>(),
        [true, false, false]
    );
    let rect = doc.layers[1].rect;
    assert_eq!(
        (rect.left, rect.top, rect.right, rect.bottom),
        (30, 6, 54, 24)
    );
    // The fallback is resvg's own output at document resolution, and the one
    // shape has no partly covered pixel.
    assert_close(&on_white(&doc), &resvg_on_white::<1>(&text, &doc), 0.0);
}

#[test]
fn unsupported_constructs_are_reported_once() {
    let secret = std::env::temp_dir().join(format!("pictura-svg-link-{}.svg", std::process::id()));
    std::fs::write(&secret, svg(r#"<rect width="80" height="60" fill="red"/>"#)).unwrap();
    let text = svg(&format!(
        r##"<script>1</script><script>2</script>
        <rect width="10" height="10" fill="#0000ff"><animate attributeName="x" to="9"/></rect>
        <image width="80" height="60" xlink:href="{}"/>
        <image width="8" height="8" xlink:href="data:image/png;base64,AAAA"/>"##,
        secret.display()
    ));
    let imported = import(&text);
    std::fs::remove_file(&secret).ok();
    assert_eq!(imported.warnings.len(), 4, "{:?}", imported.warnings);
    for (warning, word) in
        imported
            .warnings
            .iter()
            .zip(["Scripts", "Animation", "Linked", "Embedded images"])
    {
        assert!(warning.starts_with(word), "{warning}");
    }
    assert_eq!(imported.document.layers.len(), 1);
    assert!(is_shape(&imported.document.layers[0]));
}

#[test]
fn unsafe_or_malformed_files_are_refused() {
    let nested = svg(&format!("{}{}", "<g>".repeat(400), "</g>".repeat(400)));
    for text in [
        "<svg xmlns='http://www.w3.org/2000/svg'><rect",
        "<html xmlns='http://www.w3.org/1999/xhtml'/>",
        "<svg xmlns='http://www.w3.org/2000/svg' width='1000000' height='1000000'/>",
        nested.as_str(),
    ] {
        let result = import_svg(text.as_bytes(), ImageBudget::default());
        assert!(result.is_err(), "{:.60}", text);
    }
    assert!(import_svg(&[0xff, 0xfe, b'<'], ImageBudget::default()).is_err());
    let small = ImageBudget {
        max_alloc_bytes: 80 * 60 * 4,
        ..Default::default()
    };
    let blurred = r#"<filter id="f"><feGaussianBlur stdDeviation="1"/></filter>
        <g filter="url(#f)"><rect width="80" height="60"/></g>"#;
    assert!(import_svg(svg(blurred).as_bytes(), small).is_ok());
    assert!(import_svg(svg(&blurred.repeat(2)).as_bytes(), small).is_err());
}

#[test]
fn an_empty_svg_opens_with_one_blank_layer() {
    let doc = import(&svg("")).document;
    assert_eq!(names(&doc.layers), ["Layer 1"]);
    assert!(on_white(&doc).iter().all(|&v| v == 255.0));
}

#[test]
fn exported_shapes_round_trip() {
    let source = import(&svg(
        r##"<linearGradient id="g" gradientUnits="userSpaceOnUse" x1="20" y1="30" x2="60" y2="30">
          <stop stop-color="#ff8000"/><stop offset="1" stop-color="#0040ff"/></linearGradient>
        <g id="art" opacity="0.8">
          <rect x="6" y="6" width="40" height="30" fill="#308050" stroke="#101010" stroke-width="2"/>
          <circle cx="50" cy="36" r="16" fill="url(#g)"/>
        </g>"##,
    ))
    .document;
    let exported = crate::encode_document_svg(&source, |_| panic!("nothing needs a raster"));
    let back = import(&exported).document;
    assert_eq!(back.layers.len(), 1);
    assert!(back.layers[0].is_group());
    let children = back.layers[0].children();
    assert_eq!(children.len(), 2);
    assert!(children.iter().all(is_shape));
    assert_close(&on_white(&back), &on_white(&source), 0.004);
}

#[test]
fn an_exported_raster_layer_round_trips() {
    let rgba: Vec<u8> = (0..40 * 30)
        .flat_map(|i| [(i % 40 * 6) as u8, (i / 40 * 8) as u8, 90, 255])
        .collect();
    let source = Document::from_rgba("photo", 40, 30, &rgba);
    let exported = crate::encode_document_svg(&source, |_| rgba.clone());
    let imported = import(&exported);
    assert!(imported.warnings.is_empty(), "{:?}", imported.warnings);
    assert_eq!(imported.document.layers.len(), 1);
    assert_close(&on_white(&imported.document), &on_white(&source), 0.0);
}

#[test]
fn a_stroke_effect_is_used_only_where_it_matches() {
    let paint = r##"fill="#ffc000" stroke="#000" stroke-width="4""##;
    for (name, shape, effect) in [
        ("inset", r#"<rect x="2" y="2" width="76" height="56""#, true),
        (
            "hole",
            r#"<path fill-rule="evenodd" d="M10 10H60V50H10Z M20 20H50V40H20Z""#,
            true,
        ),
        (
            "reversed hole",
            r#"<path d="M10 10H60V50H10Z M20 20V40H50V20Z""#,
            true,
        ),
        (
            "two boxes",
            r#"<path d="M10 10H30V50H10Z M40 10H60V50H40Z""#,
            true,
        ),
        ("notched", r#"<path d="M10 10H60V50H40V30H30V50H10Z""#, true),
        ("full canvas", r#"<rect width="80" height="60""#, false),
        ("one edge", r#"<rect y="10" width="40" height="30""#, false),
        (
            "over the edge",
            r#"<rect x="60" y="10" width="40" height="30""#,
            false,
        ),
        (
            "nested",
            r#"<path d="M10 10H60V50H10Z M20 20H50V40H20Z""#,
            false,
        ),
        (
            "overlapping",
            r#"<path d="M10 10H40V40H10Z M25 25H60V50H25Z""#,
            false,
        ),
        (
            "self-crossing",
            r#"<path d="M10 10H50V40H20V20H60V50H10Z""#,
            false,
        ),
        (
            "touching",
            r#"<path d="M10 10H30V40H10Z M30 10H50V40H30Z""#,
            false,
        ),
    ] {
        let text = svg(&format!("{shape} {paint}/>"));
        let doc = import(&text).document;
        assert!(doc.layers.iter().all(is_shape), "{name}");
        assert_eq!(decode_stroke(&doc.layers[0]).is_some(), effect, "{name}");
        assert_matches_resvg(&text, &doc);
    }
    let text =
        svg(r##"<rect width="80" height="60" fill="none" stroke="#000" stroke-width="4"/>"##);
    assert_matches_resvg(&text, &import(&text).document);
}

#[test]
fn a_loop_of_one_curve_is_kept() {
    for path in [
        "M 50 50 C 0 0, 100 0, 50 50 Z",
        "M 50 50 C 0 0, 100 0, 50 50 Z M5 40H20V55H5Z",
        "M 40 50 Q 0 0, 40 50 Z",
    ] {
        let text = svg(&format!(r#"<path d="{path}"/>"#));
        let doc = import(&text).document;
        assert!(is_shape(&doc.layers[0]), "{path}");
        assert_matches_resvg(&text, &doc);
    }
}

#[test]
fn text_never_vanishes_silently() {
    for family in ["", r#"font-family="No Such Font""#] {
        let text = svg(&format!(
            r#"<text id="t" y="30" font-size="20" {family}>x</text>"#
        ));
        let imported = import(&text);
        let drawn = names(&imported.document.layers) == ["t"];
        let warned = imported.warnings == ["Text without a usable font was skipped."];
        assert!(drawn != warned, "{family}: {:?}", imported.warnings);
    }
    let missing = AtomicBool::new(false);
    let resolver = fonts::Fonts::new(&missing, |_| {});
    let options = usvg::Options::default();
    let resolvers = usvg::Resolvers {
        font: &resolver,
        ..Default::default()
    };
    usvg::Tree::from_str(&svg(r#"<text y="30">x</text>"#), &options, &resolvers).unwrap();
    assert!(missing.load(Ordering::Relaxed));
}

#[test]
fn hidden_text_makes_no_layer() {
    let imported = import(&svg(
        r#"<rect id="r" width="9" height="9"/><text visibility="hidden" y="20">x</text>"#,
    ));
    assert_eq!(names(&imported.document.layers), ["r"]);
}

#[test]
fn a_rasterized_element_keeps_its_id() {
    let doc = import(&svg(
        r##"<filter id="f"><feGaussianBlur stdDeviation="2"/></filter>
        <mask id="m"><rect width="30" height="60" fill="#fff"/></mask>
        <rect id="glow" x="20" y="20" width="20" height="20" filter="url(#f)"/>
        <rect id="cut" x="20" y="20" width="20" height="20" mask="url(#m)"/>"##,
    ))
    .document;
    assert_eq!(names(&doc.layers), ["glow", "cut"]);
}

#[test]
fn content_skipped_in_an_embedded_svg_is_reported() {
    let inner = "%3Csvg xmlns='http://www.w3.org/2000/svg' width='20' height='20'%3E%3Cscript%3E1%3C/script%3E%3Cimage width='9' height='9' href='a.png'/%3E%3Crect width='20' height='20'/%3E%3C/svg%3E";
    let imported = import(&svg(&format!(
        r#"<script>1</script><image width="20" height="20" href="data:image/svg+xml,{inner}"/>"#
    )));
    assert_eq!(imported.document.layers.len(), 1);
    assert_eq!(
        imported.warnings,
        ["Scripts were ignored.", "Linked images were not loaded."]
    );
}
