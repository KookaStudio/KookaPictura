//! Photoshop's editing-data layout (`/PieceInfo /AdobePhotoshop`) beside
//! Pictura's payload (OpenSpec change `photoshop-pdf-editing-interop`).

use pictura_core::{BitDepth, ColorMode, Document};
use pictura_testkit::oracle as testkit_oracle;

use super::{cmyk_doc, indexed_doc, options, sixteen_bit_doc, two_layer_doc, write};
use crate::pdf::import::objects::{decode_stream, Dict, Object, PdfObjects, Unlock};
use crate::pdf::photoshop::split;
use crate::pdf::read::{photoshop_psd_in, private_data};
use crate::pdf::{embedded_psd, photoshop_psd, PdfOptions, Security};

pub(super) fn preserve() -> PdfOptions {
    PdfOptions {
        preserve_editing: true,
        ..options()
    }
}

/// `key`'s stream in `/Private`: its dictionary and Flate-decoded data.
pub(super) fn private_stream<'a>(
    file: &'a PdfObjects,
    private: &'a Dict,
    key: &str,
) -> (&'a Dict, Vec<u8>) {
    match file.resolve(private.get(key).expect(key)) {
        // A CCITT composite stays encoded.
        Object::Stream(dict, data) => (
            dict,
            decode_stream(file, dict, data).unwrap_or_else(|| data.clone()),
        ),
        other => panic!("{key} is not a stream: {other:?}"),
    }
}

pub(super) fn keys(dict: &Dict) -> Vec<String> {
    let mut keys: Vec<String> = dict
        .0
        .iter()
        .map(|(k, _)| String::from_utf8_lossy(k).into_owned())
        .collect();
    keys.sort();
    keys
}

/// The four-character keys of `StandardImageFileData`'s blocks, in order.
pub(super) fn block_keys(blocks: &[u8]) -> Vec<String> {
    let mut out = Vec::new();
    let mut at = 0;
    while at + 12 <= blocks.len() {
        out.push(String::from_utf8_lossy(&blocks[at + 4..at + 8]).into_owned());
        let len = u32::from_be_bytes(blocks[at + 8..at + 12].try_into().unwrap()) as usize;
        at = (at + 12 + len).next_multiple_of(4);
    }
    out
}

pub(super) const PRIVATE_KEYS: [&str; 9] = [
    "CompositeImage",
    "EmbedFonts",
    "ExportCrispy",
    "ImageResources",
    "RoundTrip",
    "SaveTransparency",
    "StandardImageFileData",
    "StandardImageFileLength",
    "UseTextOutlines",
];

// pdf_photoshop_piece_info
#[test]
fn pdf_photoshop_piece_info_is_written() {
    let pdf = write(&two_layer_doc(), &preserve());
    let file = PdfObjects::parse(&pdf).expect("parses");
    assert!(
        private_data(&file, "Pictura").is_some(),
        "Pictura's payload stays"
    );
    let private = private_data(&file, "AdobePhotoshop").expect("Photoshop's data");
    assert_eq!(keys(private), PRIVATE_KEYS);
    for (key, value) in [
        ("EmbedFonts", true),
        ("ExportCrispy", true),
        ("RoundTrip", true),
        ("SaveTransparency", true),
        ("UseTextOutlines", false),
    ] {
        assert_eq!(private.get(key), Some(&Object::Bool(value)), "{key}");
    }
    let (_, blocks) = private_stream(&file, private, "StandardImageFileData");
    assert_eq!(
        private
            .get("StandardImageFileLength")
            .and_then(Object::as_int),
        Some(blocks.len() as i64)
    );
    assert_eq!(block_keys(&blocks)[..2], ["Layr", "LMsk"]);
    let (_, resources) = private_stream(&file, private, "ImageResources");
    assert!(resources.starts_with(b"8BIM"));
    let (composite, _) = private_stream(&file, private, "CompositeImage");
    let parms = file
        .resolve_dict(composite.get("DecodeParms"))
        .expect("parms");
    assert_eq!(parms.get("Predictor").and_then(Object::as_int), Some(2));
    assert!(composite.get("ColorSpace").unwrap().is_name("DeviceRGB"));
}

// pdf_photoshop_piece_info
#[test]
fn pdf_photoshop_data_is_never_empty_where_photoshop_reads() {
    let mut doc = Document::new(4, 4, ColorMode::Rgb, BitDepth::Eight);
    assert!(crate::image_resources::document_resolution(&doc).is_none());
    doc.composite
        .replace_data(vec![90; 48].into())
        .expect("valid composite");
    let pdf = write(&doc, &preserve());
    let file = PdfObjects::parse(&pdf).expect("parses");
    let private = private_data(&file, "AdobePhotoshop").expect("Photoshop's data");
    let (_, blocks) = private_stream(&file, private, "StandardImageFileData");
    let layr = u32::from_be_bytes(blocks[8..12].try_into().unwrap()) as usize;
    let lmsk = (12 + layr).next_multiple_of(4);
    assert_eq!(&blocks[lmsk + 4..lmsk + 8], b"LMsk");
    assert_eq!(
        &blocks[lmsk + 8..lmsk + 26],
        &[0, 0, 0, 14, 0, 0, 0xff, 0xff, 0, 0, 0, 0, 0, 0, 0, 0x32, 0x80, 0],
        "Photoshop's default global mask"
    );
    let (_, resources) = private_stream(&file, private, "ImageResources");
    let (ids, _) = crate::image_resources::decode_section(&resources);
    assert!(
        ids.iter().any(|r| r.id == 1005),
        "ResolutionInfo is present"
    );
}

/// The PSDs from Pictura's payload and from Photoshop's data alone.
pub(super) fn both_psds(doc: &Document, options: &PdfOptions) -> (Vec<u8>, Vec<u8>) {
    let pdf = write(doc, options);
    let pictura = embedded_psd(&pdf).expect("Pictura's payload");
    let adobe = photoshop_psd(&pdf).expect("Photoshop's data rebuilds");
    (pictura, adobe)
}

// pdf_photoshop_data_modes
#[test]
fn pdf_photoshop_data_rebuilds_every_mode() {
    let mut gray = Document::new(4, 2, ColorMode::Grayscale, BitDepth::Eight);
    gray.composite
        .replace_data((0..8u8).map(|v| v * 30).collect::<Vec<_>>().into())
        .expect("valid composite plane");
    let mut lab = cmyk_doc();
    lab.source
        .set_encoding(Some(ColorMode::Lab), None)
        .expect("valid source encoding");
    let cases = [
        ("gray", gray, 1u16, 8u16),
        ("cmyk", cmyk_doc(), 4, 8),
        ("lab", lab, 9, 8),
        ("rgb16", sixteen_bit_doc().0, 3, 16),
    ];
    for (name, doc, mode, depth) in cases {
        let options = PdfOptions {
            convert_16_to_8: false,
            ..preserve()
        };
        let (pictura, adobe) = both_psds(&doc, &options);
        let (expected, rebuilt) = (
            split(&pictura, 72.0, 0).expect(name),
            split(&adobe, 72.0, 0).expect(name),
        );
        assert_eq!((rebuilt.mode, rebuilt.depth), (mode, depth), "{name}");
        assert_eq!(
            rebuilt.samples(),
            expected.samples(),
            "{name} composite samples"
        );
        assert_eq!(rebuilt.resources, expected.resources, "{name} resources");
        crate::read::read_psd(&adobe).unwrap_or_else(|e| panic!("{name}: {e}"));
    }
}

// pdf_photoshop_data_ceiling
#[test]
fn pdf_photoshop_data_leaves_the_ceiling_to_pictura() {
    // Photoshop's references show extra channels in 8-bit documents only.
    let (mut doc, _) = sixteen_bit_doc();
    let plane = (doc.width * doc.height) as usize;
    doc.channels.push(pictura_core::Channel {
        id: 0,
        data: vec![0x80; plane].into(),
    });
    crate::image_resources::set_alpha_names(&mut doc, &["Hair".to_string()]);
    crate::image_resources::set_display_info(
        &mut doc,
        &[crate::image_resources::masked_display_info()],
    );
    let options = PdfOptions {
        convert_16_to_8: false,
        alpha_channels: true,
        ..preserve()
    };
    let (pictura, adobe) = both_psds(&doc, &options);
    let pictura = crate::read::read_psd(&pictura).expect("a PSD");
    let adobe = crate::read::read_psd(&adobe).expect("a PSD");
    assert_eq!(pictura.channels.len(), 1, "Pictura keeps the 16-bit alpha");
    assert!(
        !crate::image_resources::alpha_names(&pictura).is_empty(),
        "Pictura's data names it"
    );
    assert!(adobe.channels.is_empty(), "Photoshop's data has none");
    let pdf = write(&doc, &options);
    let file = PdfObjects::parse(&pdf).expect("parses");
    let private = private_data(&file, "AdobePhotoshop").expect("Photoshop's data");
    let (_, resources) = private_stream(&file, private, "ImageResources");
    let (found, _) = crate::image_resources::decode_section(&resources);
    for id in [1006, 1045, 1053, 1077] {
        assert!(
            found.iter().all(|r| r.id != id),
            "resource {id} names no channel"
        );
    }
}

// pdf_photoshop_data_encrypted
#[test]
fn pdf_photoshop_data_survives_encryption() {
    let pdf = write(
        &two_layer_doc(),
        &PdfOptions {
            security: Security {
                open_password: "kooka".into(),
                ..Security::default()
            },
            ..preserve()
        },
    );
    let mut file = PdfObjects::parse(&pdf).expect("parses");
    assert!(file.encrypted());
    assert!(
        photoshop_psd_in(&file).is_none(),
        "unreadable before decrypting"
    );
    assert!(matches!(file.decrypt("kooka"), Unlock::Open));
    let psd = photoshop_psd_in(&file).expect("rebuilds once decrypted");
    let reread = crate::read::read_psd(&psd).expect("a PSD");
    assert_eq!(reread.layers.len(), 2);
}

// pdf_photoshop_data_psd_tools
#[test]
fn pdf_photoshop_data_matches_psd_tools() {
    if let Err(skip) = testkit_oracle::require(testkit_oracle::Tool::PsdTools) {
        skip.report();
        return;
    }
    let (_, adobe) = both_psds(&two_layer_doc(), &preserve());
    let path = std::env::temp_dir().join(format!("pictura-adobe-pdf-{}.psd", std::process::id()));
    std::fs::write(&path, &adobe).expect("temp PSD");
    let script = "from psd_tools import PSDImage\nimport sys\npsd=PSDImage.open(sys.argv[1])\nprint(psd.width, psd.height, int(psd.color_mode), ','.join(l.name for l in psd))\n";
    let out = testkit_oracle::Command::new("python3")
        .args(["-c", script, path.to_str().unwrap()])
        .output()
        .expect("run python3");
    let _ = std::fs::remove_file(&path);
    assert!(
        out.status.success(),
        "psd-tools failed: {}",
        String::from_utf8_lossy(&out.stderr)
    );
    assert_eq!(
        String::from_utf8_lossy(&out.stdout).trim(),
        "4 4 3 layer,second"
    );
}

/// The Photoshop-saved PDFs under `PICTURA_PDF_CORPUS` that carry editing
/// data and no Pictura payload, decrypted where the empty password opens
/// them, with their bytes;
/// never committed.
pub(super) fn reference_corpus() -> Option<Vec<(String, PdfObjects, Vec<u8>)>> {
    let dir = std::env::var_os("PICTURA_PDF_CORPUS")?;
    let mut out = Vec::new();
    for entry in std::fs::read_dir(dir).ok()?.flatten() {
        let path = entry.path();
        if !path
            .extension()
            .is_some_and(|e| e.eq_ignore_ascii_case("pdf"))
        {
            continue;
        }
        let Ok(bytes) = std::fs::read(&path) else {
            continue;
        };
        // Pictura's own output, which may share the folder, is no reference.
        if super::find(&bytes, b"/AdobePhotoshop", 0).is_none()
            || super::find(&bytes, b"/PicturaPSD", 0).is_some()
        {
            continue;
        }
        let name = path.display().to_string();
        let Some(mut file) = PdfObjects::parse(&bytes) else {
            panic!("{name}: does not parse");
        };
        if file.encrypted() && !matches!(file.decrypt(""), Unlock::Open) {
            eprintln!("SKIP: {name} needs a password");
            continue;
        }
        out.push((name, file, bytes));
    }
    Some(out)
}

// pdf_photoshop_matches_reference
#[test]
fn pdf_photoshop_layout_matches_the_reference_corpus() {
    use super::photoshop_modes::{duotone_doc, space_family};
    let Some(references) = reference_corpus() else {
        eprintln!("SKIP: PICTURA_PDF_CORPUS is not set");
        return;
    };
    assert!(!references.is_empty(), "no Photoshop PDF in the corpus");
    for (name, file, _) in &references {
        let psd = photoshop_psd_in(file).unwrap_or_else(|| panic!("{name}: no rebuild"));
        let mode = u16::from_be_bytes([psd[24], psd[25]]);
        let doc = crate::read::read_psd(&psd).unwrap_or_else(|e| panic!("{name}: {e}"));
        // Ours, for a document of the reference's mode.
        let source = match mode {
            0 => super::bitmap_doc(),
            2 => indexed_doc(),
            8 => duotone_doc(),
            _ => two_layer_doc(),
        };
        let ours = write(&source, &preserve());
        let ours = PdfObjects::parse(&ours).expect("parses");
        let ours_private = private_data(&ours, "AdobePhotoshop").expect("ours");
        let private = private_data(file, "AdobePhotoshop").expect(name);
        // Spot channels add `/SpotChannels`; the rest must match.
        let mut theirs_keys = keys(private);
        theirs_keys.retain(|k| k != "SpotChannels");
        assert_eq!(theirs_keys, keys(ours_private), "{name}: /Private keys");
        for key in ["ImageResources", "StandardImageFileData"] {
            let (theirs, _) = private_stream(file, private, key);
            assert!(
                theirs.get("Filter").unwrap().is_name("FlateDecode"),
                "{name} {key}"
            );
        }
        let (theirs, _) = private_stream(file, private, "CompositeImage");
        let (mine, _) = private_stream(&ours, ours_private, "CompositeImage");
        assert_eq!(
            theirs.get("Filter"),
            mine.get("Filter"),
            "{name}: composite filter"
        );
        assert_eq!(
            space_family(file, theirs.get("ColorSpace").unwrap()),
            space_family(&ours, mine.get("ColorSpace").unwrap()),
            "{name}: composite space"
        );
        let (_, blocks) = private_stream(file, private, "StandardImageFileData");
        let (_, our_blocks) = private_stream(&ours, ours_private, "StandardImageFileData");
        assert_eq!(
            block_keys(&blocks).first(),
            block_keys(&our_blocks).first(),
            "{name}: first block"
        );
        assert!(block_keys(&blocks).contains(&"FMsk".to_string()), "{name}");
        if !matches!(mode, 0 | 2) {
            assert!(!doc.layers.is_empty(), "{name}: rebuilt without layers");
        }
        if mode == 0 {
            let samples = doc.composite.data.as_slice();
            assert!(
                samples.contains(&0) && samples.contains(&255),
                "{name}: the G4 composite decodes to black and white"
            );
        }
    }
}
