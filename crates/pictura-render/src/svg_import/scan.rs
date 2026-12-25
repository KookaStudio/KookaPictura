//! What an SVG asks for that the import leaves out. `usvg` drops these
//! silently, so the report reads the XML.

use resvg::usvg::roxmltree::{Document, Node};

const SCRIPT: &str = "Scripts were ignored.";
const ANIMATION: &str = "Animation was ignored; elements keep their unanimated state.";
const HTML: &str = "Embedded HTML was skipped.";
const IMAGE: &str = "Linked images were not loaded.";
const REFERENCE: &str = "References to other files were not loaded.";
const STYLE: &str = "External style sheets and web fonts were not loaded.";

/// One line per kind of skipped construct, in a fixed order.
pub(super) fn skipped(xml: &Document) -> Vec<String> {
    let mut found = [
        (SCRIPT, false),
        (ANIMATION, false),
        (HTML, false),
        (IMAGE, false),
        (REFERENCE, false),
        (STYLE, false),
    ];
    let mut mark = |kind: &str| {
        for entry in &mut found {
            entry.1 |= entry.0 == kind;
        }
    };
    for node in xml.descendants() {
        if let Some(pi) = node.pi() {
            if pi.target == "xml-stylesheet" {
                mark(STYLE);
            }
            continue;
        }
        match node.tag_name().name() {
            "script" => mark(SCRIPT),
            "animate" | "animateColor" | "animateMotion" | "animateTransform" | "set" => {
                mark(ANIMATION);
            }
            "foreignObject" => mark(HTML),
            "image" | "feImage" if is_external(node) => mark(IMAGE),
            "use" | "linearGradient" | "radialGradient" | "pattern" | "textPath"
                if is_external(node) =>
            {
                mark(REFERENCE);
            }
            "style" => {
                let css: String = node.children().filter_map(|child| child.text()).collect();
                if css.contains("@import") || css.contains("@font-face") {
                    mark(STYLE);
                }
            }
            _ => {}
        }
    }
    found
        .into_iter()
        .filter(|entry| entry.1)
        .map(|entry| entry.0.to_string())
        .collect()
}

/// Whether the element's `href` leaves the file.
fn is_external(node: Node) -> bool {
    let href = node
        .attributes()
        .find(|attribute| attribute.name() == "href")
        .map_or("", |attribute| attribute.value().trim());
    !(href.is_empty() || href.starts_with('#') || href.starts_with("data:"))
}
