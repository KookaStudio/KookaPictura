//! Alpha and spot channels in Photoshop's editing data (OpenSpec change
//! `photoshop-pdf-remaining-editing-data`).

use pictura_core::Document;

use super::photoshop::{block_keys, both_psds, preserve, private_stream, reference_corpus};
use super::{rgb_doc, spot_doc, write};
use crate::image_resources::{alpha_names, display_info};
use crate::pdf::import::objects::{decode_stream, Object, PdfObjects};
use crate::pdf::read::private_data;
use crate::pdf::PdfOptions;

fn with_channels() -> PdfOptions {
    PdfOptions {
        alpha_channels: true,
        spot_colors: true,
        ..preserve()
    }
}

fn names(doc: &Document) -> Vec<String> {
    alpha_names(doc)
        .iter()
        .map(|n| n.trim_end_matches('\0').to_owned())
        .collect()
}

// pdf_photoshop_data_channels
#[test]
fn pdf_photoshop_data_carries_alpha_and_spot() {
    let pdf = write(&spot_doc(), &with_channels());
    let file = PdfObjects::parse(&pdf).expect("parses");
    let private = private_data(&file, "AdobePhotoshop").expect("Photoshop's data");

    let (_, blocks) = private_stream(&file, private, "StandardImageFileData");
    let keys = block_keys(&blocks);
    assert_eq!(keys[keys.len() - 2..], ["FMsk", "Alph"]);
    let at = blocks.windows(8).position(|w| w == b"8BIMAlph").unwrap() + 12;
    assert_eq!(
        &blocks[at..at + 8],
        &[0, 0, 0, 5, 0, 0, 0, 2],
        "5 channels, 2 extra"
    );

    let (_, resources) = private_stream(&file, private, "ImageResources");
    let (found, _) = crate::image_resources::decode_section(&resources);
    for id in [1006, 1045, 1053, 1077] {
        assert!(found.iter().all(|r| r.id != id), "resource {id} is in Alph");
    }

    let spots = file
        .resolve_dict(private.get("SpotChannels"))
        .expect("spots");
    assert_eq!(spots.get("N").and_then(Object::as_int), Some(1));
    let images = file.resolve_dict(spots.get("XObject")).expect("images");
    assert_eq!(images.0.len(), 1);
    let Object::Stream(image, _) = file.resolve(&images.0[0].1) else {
        panic!("a spot image");
    };
    let Object::Array(space) = file.resolve(image.get("ColorSpace").unwrap()) else {
        panic!("an array space");
    };
    assert!(space[0].is_name("Indexed"));
    let Object::Array(separation) = file.resolve(&space[1]) else {
        panic!("a Separation base");
    };
    assert!(separation[0].is_name("Separation"));
    assert!(separation[1].is_name("PANTONE 185 C"));
    let Object::Stream(dict, data) = file.resolve(&space[3]) else {
        panic!("a lookup");
    };
    let lookup = decode_stream(&file, dict, data).unwrap();
    assert_eq!((lookup[0], lookup[255], lookup.len()), (255, 0, 256));

    let (pictura, adobe) = both_psds(&spot_doc(), &with_channels());
    let (expected, rebuilt) = (
        crate::read::read_psd(&pictura).unwrap(),
        crate::read::read_psd(&adobe).unwrap(),
    );
    assert_eq!(rebuilt.channels.len(), 2);
    for (got, want) in rebuilt.channels.iter().zip(&expected.channels) {
        assert_eq!(got.data.as_slice(), want.data.as_slice(), "channel pixels");
    }
    assert_eq!(names(&rebuilt), ["Hair", "PANTONE 185 C"]);
    assert_eq!(display_info(&rebuilt), display_info(&expected));
}

// pdf_photoshop_data_channels_options
#[test]
fn pdf_photoshop_data_follows_the_channel_options() {
    for (alpha, spot, expected) in [
        (false, true, vec!["PANTONE 185 C"]),
        (true, false, vec!["Hair"]),
        (false, false, vec![]),
    ] {
        let options = PdfOptions {
            alpha_channels: alpha,
            spot_colors: spot,
            ..preserve()
        };
        let (_, adobe) = both_psds(&spot_doc(), &options);
        let rebuilt = crate::read::read_psd(&adobe).unwrap();
        assert_eq!(names(&rebuilt), expected, "alpha {alpha} spot {spot}");
        let pdf = write(&spot_doc(), &options);
        let file = PdfObjects::parse(&pdf).unwrap();
        let private = private_data(&file, "AdobePhotoshop").unwrap();
        assert_eq!(private.get("SpotChannels").is_some(), spot, "spot {spot}");
    }
}

// pdf_photoshop_data_merged_transparency
#[test]
fn pdf_photoshop_data_keeps_transparency_out_of_the_channels() {
    let doc = rgb_doc(4, 4, 72.0, Some(2));
    let pdf = write(&doc, &preserve());
    let file = PdfObjects::parse(&pdf).unwrap();
    let private = private_data(&file, "AdobePhotoshop").expect("Photoshop's data");
    let (_, blocks) = private_stream(&file, private, "StandardImageFileData");
    assert!(!block_keys(&blocks).contains(&"Alph".to_string()));
    let (_, adobe) = both_psds(&doc, &preserve());
    assert!(crate::read::read_psd(&adobe).unwrap().channels.is_empty());
}

// pdf_photoshop_data_matches_photoshop_psd
#[test]
fn pdf_photoshop_data_matches_photoshops_own_psd() {
    let Some(references) = reference_corpus() else {
        eprintln!("SKIP: PICTURA_PDF_CORPUS is not set");
        return;
    };
    let mut compared = 0;
    for (name, file, _) in &references {
        let psd_path = std::path::Path::new(name).with_extension("psd");
        let Ok(theirs) = std::fs::read(&psd_path) else {
            continue;
        };
        let rebuilt = crate::pdf::read::photoshop_psd_in(file).expect(name);
        let (theirs, ours) = (
            crate::read::read_psd(&theirs).unwrap_or_else(|e| panic!("{name}: {e}")),
            crate::read::read_psd(&rebuilt).unwrap_or_else(|e| panic!("{name}: {e}")),
        );
        assert_eq!(ours.source.mode(), theirs.source.mode(), "{name}: mode");
        assert_eq!(
            ours.color_mode_data, theirs.color_mode_data,
            "{name}: colour-mode data"
        );
        assert_eq!(
            ours.channels.len(),
            theirs.channels.len(),
            "{name}: channels"
        );
        for (i, (a, b)) in ours.channels.iter().zip(&theirs.channels).enumerate() {
            assert_eq!(a.data.as_slice(), b.data.as_slice(), "{name}: channel {i}");
        }
        assert_eq!(names(&ours), names(&theirs), "{name}: channel names");
        assert_eq!(
            display_info(&ours),
            display_info(&theirs),
            "{name}: display info"
        );
        compared += 1;
    }
    if compared == 0 {
        eprintln!("SKIP: no reference PDF has a Photoshop PSD beside it");
    }
}
