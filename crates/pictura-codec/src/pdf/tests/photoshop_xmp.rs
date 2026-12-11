//! Photoshop's `photoshop:` XMP properties beside its editing data (OpenSpec
//! change `photoshop-pdf-remaining-editing-data`).

use std::sync::Arc;

use pictura_core::{Layer, LayerContent, LayerStack, TypeSpec};

use super::photoshop::{preserve, reference_corpus};
use super::{indexed_doc, options, rgb_doc, stream, text, write};
use crate::pdf::read::photoshop_psd_in;
use crate::pdf::{PdfOptions, Standard};

fn type_layer(name: &str, words: &str) -> Layer {
    let spec = TypeSpec::new(words, "Liberation Sans", 12.0);
    let tool = crate::type_write::author_type_tool(&spec, [0.0, 0.0, 10.0, 10.0], None, None);
    let mut layer = Layer::new(LayerContent::Text(Some(Arc::new(tool))));
    layer.name = name.into();
    layer
}

/// A pixel layer, a type layer above it, and a group holding a second type
/// layer on top.
fn type_doc() -> pictura_core::Document {
    let mut doc = rgb_doc(4, 4, 72.0, None);
    let _ = doc.layers.push(type_layer("first", "Hello & <you>"));
    let mut group = Layer::new(LayerContent::Group(LayerStack::from_layers(vec![
        type_layer("second", ""),
    ])));
    group.name = "group".into();
    let _ = doc.layers.push(group);
    doc
}

fn xmp(pdf: &[u8]) -> String {
    let (_, packet) = stream(pdf, &["/Type /Metadata"]).expect("XMP");
    text(packet)
}

/// Every `<tag>` element's text in document order; a self-closed one is "".
fn elements(xmp: &str, tag: &str) -> Vec<String> {
    let (open, empty, close) = (format!("<{tag}>"), format!("<{tag}/>"), format!("</{tag}>"));
    let mut out = Vec::new();
    let mut at = 0;
    loop {
        let next_open = xmp[at..].find(&open).map(|i| (i, false));
        let next_empty = xmp[at..].find(&empty).map(|i| (i, true));
        let Some((i, self_closed)) = [next_open, next_empty].into_iter().flatten().min() else {
            return out;
        };
        if self_closed {
            out.push(String::new());
            at += i + empty.len();
        } else {
            let start = at + i + open.len();
            let end = start + xmp[start..].find(&close).expect("closed");
            out.push(xmp[start..end].to_owned());
            at = end + close.len();
        }
    }
}

// pdf_photoshop_xmp_text_layers
#[test]
fn pdf_photoshop_xmp_lists_type_layers() {
    let xmp = xmp(&write(&type_doc(), &preserve()));
    assert!(xmp.contains("xmlns:photoshop=\"http://ns.adobe.com/photoshop/1.0/\""));
    assert_eq!(elements(&xmp, "photoshop:ColorMode"), ["3"]);
    assert!(xmp.contains("<photoshop:TextLayers>\n     <rdf:Bag>"));
    assert_eq!(
        xmp.matches("<rdf:li rdf:parseType=\"Resource\">").count(),
        2
    );
    assert_eq!(
        elements(&xmp, "photoshop:LayerName"),
        ["first", "second"],
        "type layers only, bottom first, depth-first"
    );
    assert_eq!(
        elements(&xmp, "photoshop:LayerText"),
        ["Hello &amp; &lt;you&gt;", ""]
    );
    assert!(xmp.contains("<photoshop:LayerText/>"));
}

// pdf_photoshop_xmp_absent
#[test]
fn pdf_photoshop_xmp_follows_the_adobe_data() {
    let doc = type_doc();
    assert!(!xmp(&write(&doc, &options())).contains("photoshop:"));
    let unparsed =
        crate::read::read_psd(&super::photoshop_modes::flat_psd(8, 2, 1, b"Duo!", &[1, 2]))
            .expect("a PSD");
    assert!(!xmp(&write(&unparsed, &preserve())).contains("photoshop:"));
    assert_eq!(
        elements(
            &xmp(&write(&indexed_doc(), &preserve())),
            "photoshop:ColorMode"
        ),
        ["2"],
        "Indexed carries Adobe data now"
    );

    let flat = xmp(&write(
        &doc,
        &PdfOptions {
            layers: false,
            ..preserve()
        },
    ));
    assert_eq!(elements(&flat, "photoshop:ColorMode"), ["3"]);
    assert!(!flat.contains("photoshop:TextLayers"));

    let mut pdfa = preserve();
    pdfa.set(
        "standard",
        &Standard::ALL
            .iter()
            .position(|s| *s == Standard::A1b2005)
            .unwrap()
            .to_string(),
    );
    assert!(!xmp(&write(&doc, &pdfa)).contains("photoshop:"));
}

// pdf_photoshop_xmp_icc
#[test]
fn pdf_photoshop_xmp_names_the_profile() {
    let mut doc = rgb_doc(3, 2, 72.0, None);
    let profile = pictura_color::Profile::adobe_rgb();
    crate::icc::embed_document_icc(&mut doc, &profile.to_icc());
    let xmp = xmp(&write(
        &doc,
        &PdfOptions {
            icc_profile: true,
            ..preserve()
        },
    ));
    let name = profile.description().expect("a described profile");
    assert_eq!(elements(&xmp, "photoshop:ICCProfile"), [name]);
}

/// Type layers' texts in the rebuilt document, depth-first and bottom-first.
fn type_texts(layers: &LayerStack, out: &mut Vec<String>) {
    for layer in layers.iter() {
        if let Some(tool) = layer.type_tool().or_else(|| layer.fallback_type_tool()) {
            out.push(tool.text.trim_end_matches('\0').to_owned());
        }
        type_texts(layer.children(), out);
    }
}

// pdf_photoshop_xmp_reference
#[test]
fn pdf_photoshop_xmp_matches_the_reference_corpus() {
    let Some(references) = reference_corpus() else {
        eprintln!("SKIP: PICTURA_PDF_CORPUS is not set");
        return;
    };
    let ours = xmp(&write(&type_doc(), &preserve()));
    let mut checked = 0;
    for (name, file, bytes) in &references {
        let theirs = String::from_utf8_lossy(bytes);
        if !theirs.contains("<photoshop:TextLayers>") {
            continue;
        }
        for marker in [
            "<photoshop:ColorMode>",
            "<photoshop:TextLayers>",
            "<rdf:Bag>",
            "<rdf:li rdf:parseType=\"Resource\">",
            "<photoshop:LayerName>",
        ] {
            assert!(theirs.contains(marker), "{name}: {marker}");
            assert!(ours.contains(marker), "ours: {marker}");
        }
        let psd = photoshop_psd_in(file).unwrap_or_else(|| panic!("{name}: no rebuild"));
        let doc = crate::read::read_psd(&psd).unwrap_or_else(|e| panic!("{name}: {e}"));
        let mut texts = Vec::new();
        type_texts(&doc.layers, &mut texts);
        let start = theirs.find("<photoshop:TextLayers>").unwrap();
        let end = start + theirs[start..].find("</photoshop:TextLayers>").unwrap();
        assert_eq!(
            elements(&theirs[start..end], "photoshop:LayerText"),
            texts,
            "{name}: one entry per type layer, in order"
        );
        checked += 1;
    }
    if checked == 0 {
        eprintln!("SKIP: no reference carries photoshop:TextLayers");
    }
}
