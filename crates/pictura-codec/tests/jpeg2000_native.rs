//! Native JPEG 2000 fixtures authored by OpenJPEG and LittleCMS.
use pictura_codec::{decode_jpeg2000_document, save_document, ImageBudget, SaveKind, SaveOptions};
use pictura_core::{BitDepth, ColorMode, Samples};
use std::path::PathBuf;

const GRAY: &[u8] = include_bytes!("fixtures/jpeg2000/gray-alpha16.jp2");
const RGBA: &[u8] = include_bytes!("fixtures/jpeg2000/rgba16.jp2");
const GRAY_RAW: &[u8] = include_bytes!("fixtures/jpeg2000/gray16.j2k");
const RGB_RAW: &[u8] = include_bytes!("fixtures/jpeg2000/rgb16.j2k");
const INDEXED: &[u8] = include_bytes!("fixtures/jpeg2000/indexed16.jp2");
const EXTENDED: &[u8] = include_bytes!("fixtures/jpeg2000/indexed300.jp2");

fn document(bytes: &[u8]) -> pictura_core::Document {
    decode_jpeg2000_document(bytes, "test", ImageBudget::default()).expect("native JP2")
}

fn path(tag: &str, suffix: &str) -> PathBuf {
    std::env::temp_dir().join(format!(
        "pictura-jp2-native-{}-{tag}.{suffix}",
        std::process::id()
    ))
}

fn save(doc: &pictura_core::Document, kind: SaveKind, tag: &str) -> Vec<u8> {
    let path = path(tag, if kind == SaveKind::Jp2 { "jp2" } else { "j2k" });
    save_document(kind, doc, &SaveOptions::default(), &path).expect("save");
    let bytes = std::fs::read(&path).expect("read saved file");
    std::fs::remove_file(path).expect("remove saved file");
    bytes
}

fn plane(doc: &pictura_core::Document, id: i16) -> Vec<u16> {
    let layer = doc.layers.last().expect("layer");
    let Samples::U16(values) = &layer
        .source_channels
        .as_ref()
        .expect("native channels")
        .planes
        .iter()
        .find(|(cid, _)| *cid == id)
        .expect("channel")
        .1
    else {
        panic!("expected u16")
    };
    values.to_vec()
}

#[test]
fn jpeg2000_gray16_alpha_import() {
    let doc = document(GRAY);
    assert_eq!(doc.document_color_mode(), ColorMode::Grayscale);
    assert_eq!(doc.document_bit_depth(), BitDepth::Sixteen);
    assert_eq!(&plane(&doc, 0)[..3], &[123, 1100, 2077]);
    assert_eq!(&plane(&doc, -1)[..3], &[124, 1101, 2078]);
}

#[test]
fn jpeg2000_rgba16_import() {
    let doc = document(RGBA);
    assert_eq!(doc.document_color_mode(), ColorMode::Rgb);
    assert_eq!(doc.document_bit_depth(), BitDepth::Sixteen);
    assert_eq!(&plane(&doc, 0)[..2], &[123, 1100]);
    assert_eq!(&plane(&doc, 1)[..2], &[380, 1357]);
    assert_eq!(&plane(&doc, -1)[..2], &[124, 1101]);
}

#[test]
fn jpeg2000_raw16_import() {
    for (bytes, mode) in [(GRAY_RAW, ColorMode::Grayscale), (RGB_RAW, ColorMode::Rgb)] {
        let doc = document(bytes);
        assert_eq!(doc.document_color_mode(), mode);
        assert_eq!(doc.document_bit_depth(), BitDepth::Sixteen);
        assert_eq!(&plane(&doc, 0)[..2], &[123, 1100]);
    }
}

#[test]
fn jpeg2000_indexed_fixture() {
    let doc = document(INDEXED);
    assert_eq!(doc.document_color_mode(), ColorMode::Indexed);
    let palette = doc.source.palette_ref().expect("indexed palette");
    assert_eq!((palette[0], palette[256], palette[512]), (7, 9, 11));
    let first = doc.composite.buffer();
    assert_eq!(
        (
            first.data[0],
            first.data[64],
            first.data[128],
            first.data[192]
        ),
        (7, 9, 11, 13)
    );
}

#[test]
fn jpeg2000_extended_palette() {
    let doc = document(EXTENDED);
    assert_eq!(doc.document_color_mode(), ColorMode::Rgb);
    assert_eq!(doc.document_bit_depth(), BitDepth::Sixteen);
    assert_eq!(plane(&doc, 0)[0], (256u32 * 123 + 7) as u16);
    assert_eq!(plane(&doc, -1)[0], (256u32 * 401 + 13) as u16);
}

#[test]
fn jpeg2000_invalid_mappings() {
    for fixture in [INDEXED, EXTENDED] {
        let mut bad = fixture.to_vec();
        let at = bad.windows(4).position(|w| w == b"cmap").unwrap();
        bad[at + 4..at + 6].copy_from_slice(&0xffffu16.to_be_bytes());
        assert!(decode_jpeg2000_document(&bad, "bad", ImageBudget::default()).is_none());
        assert!(decode_jpeg2000_document(
            &fixture[..fixture.len() / 2],
            "short",
            ImageBudget::default()
        )
        .is_none());
    }
}

#[test]
fn jpeg2000_container_brands() {
    let mut bad = INDEXED.to_vec();
    let at = bad.windows(4).position(|w| w == b"ftyp").unwrap();
    for brand in [b"jpx ", b"jpm "] {
        bad[at + 4..at + 8].copy_from_slice(brand);
        assert!(decode_jpeg2000_document(&bad, "unsupported", ImageBudget::default()).is_none());
    }
}

#[test]
fn jpeg2000_stale_index_falls_back() {
    let mut doc = document(INDEXED);
    doc.composite
        .edit_data(|data| data[0] = 201)
        .expect("edit pixel");
    let reopened = document(&save(&doc, SaveKind::Jp2, "stale"));
    assert_eq!(reopened.composite.data[0], 201);
}

#[test]
fn jpeg2000_raw_indexed_resolves_color() {
    let doc = document(INDEXED);
    let reopened = document(&save(&doc, SaveKind::J2k, "indexed-raw"));
    assert_eq!(reopened.document_color_mode(), ColorMode::Rgb);
    assert_eq!(reopened.composite.data[0], 242);
}

fn child_box<'a>(file: &'a [u8], wanted: &[u8; 4]) -> Option<&'a [u8]> {
    let mut at = 0usize;
    while at.checked_add(8)? <= file.len() {
        let len = u32::from_be_bytes(file.get(at..at + 4)?.try_into().ok()?) as usize;
        let end = at.checked_add(len)?;
        let body = file.get(at + 8..end)?;
        let kind = file.get(at + 4..at + 8)?;
        if kind == wanted {
            return Some(body);
        }
        if kind == b"jp2h" {
            if let Some(found) = child_box(body, wanted) {
                return Some(found);
            }
        }
        if len < 8 {
            return None;
        }
        at = end;
    }
    None
}

fn openjpeg_raster(bytes: &[u8], tag: &str) -> Option<Vec<u8>> {
    use std::process::Command;
    if Command::new("opj_decompress").arg("-h").output().is_err() {
        eprintln!("skipping: opj_decompress not on PATH");
        return None;
    }
    let input = path(tag, "jp2");
    let output = path(tag, "pnm");
    std::fs::write(&input, bytes).expect("write input");
    let result = Command::new("opj_decompress")
        .arg("-i")
        .arg(&input)
        .arg("-o")
        .arg(&output)
        .output()
        .expect("run OpenJPEG");
    assert!(
        result.status.success(),
        "{}",
        String::from_utf8_lossy(&result.stderr)
    );
    let pam = std::fs::read(&output).expect("read OpenJPEG output");
    std::fs::remove_file(input).unwrap();
    std::fs::remove_file(output).unwrap();
    Some(pam)
}

#[test]
fn jpeg2000_indexed_write_oracle() {
    let doc = document(INDEXED);
    let saved = save(&doc, SaveKind::Jp2, "indexed-output");
    for kind in [b"pclr", b"cmap", b"cdef"] {
        assert_eq!(
            child_box(&saved, kind),
            child_box(INDEXED, kind),
            "{kind:?}"
        );
    }
    if let Some(before) = openjpeg_raster(INDEXED, "indexed-before") {
        assert_eq!(Some(before), openjpeg_raster(&saved, "indexed-after"));
    }
}

#[test]
fn jpeg2000_extended_palette_write_oracle() {
    let doc = document(EXTENDED);
    let saved = save(&doc, SaveKind::Jp2, "extended-output");
    for kind in [b"pclr", b"cmap", b"cdef"] {
        assert_eq!(
            child_box(&saved, kind),
            child_box(EXTENDED, kind),
            "{kind:?}"
        );
    }
    let reopened = document(&saved);
    assert_eq!(plane(&reopened, 0), plane(&doc, 0));
    assert_eq!(plane(&reopened, -1), plane(&doc, -1));
    if let Some(before) = openjpeg_raster(EXTENDED, "extended-before") {
        assert_eq!(Some(before), openjpeg_raster(&saved, "extended-after"));
    }
}

#[test]
fn jpeg2000_profile_write_oracle() {
    for (tag, fixture) in [
        (
            "gray-icc",
            &include_bytes!("fixtures/jpeg2000/gray-alpha16-icc.jp2")[..],
        ),
        (
            "rgb-icc",
            &include_bytes!("fixtures/jpeg2000/rgba16-icc.jp2")[..],
        ),
    ] {
        let doc = document(fixture);
        let path = path(tag, "jp2");
        let options = SaveOptions {
            icc: Some(child_box(fixture, b"colr").unwrap()[3..].to_vec()),
            ..SaveOptions::default()
        };
        save_document(SaveKind::Jp2, &doc, &options, &path).expect("save ICC JP2");
        let saved = std::fs::read(&path).unwrap();
        std::fs::remove_file(path).unwrap();
        assert_eq!(child_box(&saved, b"colr"), child_box(fixture, b"colr"));
        assert_eq!(child_box(&saved, b"cdef"), child_box(fixture, b"cdef"));
        assert_eq!(
            document(&saved).document_color_mode(),
            doc.document_color_mode()
        );
        assert_eq!(plane(&document(&saved), -1), plane(&doc, -1));
        if let Some(before) = openjpeg_raster(fixture, &format!("{tag}-before")) {
            assert_eq!(
                Some(before),
                openjpeg_raster(&saved, &format!("{tag}-after"))
            );
        }
    }
}

#[test]
fn jpeg2000_indexed_budget() {
    let boundary = 64 * 40 + EXTENDED.len() as u64;
    let small = ImageBudget {
        max_document_bytes: boundary - 1,
        ..ImageBudget::default()
    };
    assert!(decode_jpeg2000_document(EXTENDED, "budget", small).is_none());
    let exact = ImageBudget {
        max_document_bytes: boundary,
        ..ImageBudget::default()
    };
    assert!(decode_jpeg2000_document(EXTENDED, "budget", exact).is_some());
}

#[test]
fn jpeg2000_indexed_profile_invalidation() {
    let mut doc = document(INDEXED);
    doc.source
        .set_working_profile(Some(pictura_codec::Profile::adobe_rgb().to_icc().into()));
    let saved = save(&doc, SaveKind::Jp2, "indexed-profile-change");
    assert!(child_box(&saved, b"pclr").is_none());
    let color = child_box(&saved, b"colr").expect("colour specification");
    assert_eq!(color[0], 1, "unselected ICC must not leak into output");
}

#[test]
fn jpeg2000_created_indexed_write_oracle() {
    use pictura_core::{PsdRect, SourceChannels, SourcePlanes};
    let mut doc =
        pictura_core::Document::from_rgba("indexed", 2, 1, &[200, 1, 2, 255, 3, 210, 4, 0]);
    let mut palette = [0u8; 768];
    palette[0] = 200;
    palette[256] = 1;
    palette[512] = 2;
    palette[1] = 3;
    palette[257] = 210;
    palette[513] = 4;
    doc.source
        .set_encoding(Some(ColorMode::Indexed), Some(palette))
        .unwrap();
    doc.source
        .set_native(
            None,
            Some(SourcePlanes {
                depth: BitDepth::Eight,
                width: 2,
                height: 1,
                samples: Samples::U8(vec![0, 1].into()),
            }),
        )
        .unwrap();
    doc.layers.last_mut().unwrap().source_channels = Some(SourceChannels::new(
        BitDepth::Eight,
        PsdRect {
            top: 0,
            left: 0,
            bottom: 1,
            right: 2,
        },
        vec![(0, Samples::U8(vec![0, 1].into()))],
    ));
    pictura_codec::set_indexed_metadata(&mut doc, Some(2), Some(1));
    let saved = save(&doc, SaveKind::Jp2, "created-indexed");
    assert!(child_box(&saved, b"pclr").is_some());
    assert!(child_box(&saved, b"cmap").is_some());
    let reopened = document(&saved);
    assert_eq!(
        reopened.composite.data.to_vec(),
        doc.composite.data.to_vec()
    );
    if let Some(pam) = openjpeg_raster(&saved, "created-indexed-oracle") {
        let at = pam
            .windows(7)
            .position(|w| w == b"ENDHDR\n")
            .expect("PAM header")
            + 7;
        assert_eq!(&pam[at..], &[200, 1, 2, 255, 3, 210, 4, 0]);
    }
}

#[test]
fn jpeg2000_metadata_bounds_and_consistency() {
    let mut bad = INDEXED.to_vec();
    let ihdr = bad.windows(4).position(|w| w == b"ihdr").unwrap();
    bad[ihdr + 4..ihdr + 8].copy_from_slice(&9u32.to_be_bytes());
    assert!(
        decode_jpeg2000_document(&bad, "inconsistent height", ImageBudget::default()).is_none()
    );

    let mut bad = INDEXED.to_vec();
    let ihdr = bad.windows(4).position(|w| w == b"ihdr").unwrap();
    bad[ihdr + 12..ihdr + 14].copy_from_slice(&2u16.to_be_bytes());
    assert!(
        decode_jpeg2000_document(&bad, "inconsistent component count", ImageBudget::default())
            .is_none()
    );
    let mut bad = INDEXED.to_vec();
    let ihdr = bad.windows(4).position(|w| w == b"ihdr").unwrap();
    bad[ihdr + 14] = 15;
    assert!(
        decode_jpeg2000_document(&bad, "inconsistent precision", ImageBudget::default()).is_none()
    );

    let mut bad = INDEXED.to_vec();
    let jp2h = bad.windows(4).position(|w| w == b"jp2h").unwrap();
    let cdef = bad.windows(4).position(|w| w == b"cdef").unwrap();
    let cdef_len = u32::from_be_bytes(bad[cdef - 4..cdef].try_into().unwrap()) as usize;
    let duplicate = bad[cdef - 4..cdef - 4 + cdef_len].to_vec();
    let hlen = u32::from_be_bytes(bad[jp2h - 4..jp2h].try_into().unwrap());
    bad[jp2h - 4..jp2h].copy_from_slice(&(hlen + cdef_len as u32).to_be_bytes());
    bad.splice(cdef - 4..cdef - 4, duplicate);
    assert!(decode_jpeg2000_document(
        &bad,
        "duplicate channel definitions",
        ImageBudget::default()
    )
    .is_none());

    let mut bad = INDEXED.to_vec();
    for _ in 0..257 {
        bad.extend_from_slice(b"\0\0\0\x08free");
    }
    assert!(decode_jpeg2000_document(&bad, "excess boxes", ImageBudget::default()).is_none());
}

#[test]
fn jpeg2000_permuted_cdef() {
    let mut swapped = INDEXED.to_vec();
    let cdef = swapped.windows(4).position(|w| w == b"cdef").unwrap();
    // Associate the first mapped color with blue and the third with red.
    swapped[cdef + 10..cdef + 12].copy_from_slice(&3u16.to_be_bytes());
    swapped[cdef + 22..cdef + 24].copy_from_slice(&1u16.to_be_bytes());
    let doc = document(&swapped);
    let p = &doc.composite.data;
    assert_eq!((p[0], p[64], p[128], p[192]), (11, 9, 7, 13));
}

#[test]
fn jpeg2000_indexed_rgb8_direct_alpha16() {
    let input = include_bytes!("fixtures/jpeg2000/indexed-mixed-alpha.jp2");
    let doc = document(input);
    assert_eq!(doc.document_color_mode(), ColorMode::Rgb);
    assert_eq!(doc.document_bit_depth(), BitDepth::Sixteen);
    assert_eq!(&plane(&doc, -1)[..2], &[123, 1100]);
    assert_eq!(plane(&doc, 0)[0], 7 * 257);
    let saved = save(&doc, SaveKind::Jp2, "mixed-alpha16");
    assert_eq!(plane(&document(&saved), -1), plane(&doc, -1));
}

#[test]
fn jpeg2000_extended_palette_profile_omission() {
    let input = include_bytes!("fixtures/jpeg2000/indexed300-icc.jp2");
    let doc = document(input);
    let saved = save(&doc, SaveKind::Jp2, "extended-profile-omitted");
    assert_eq!(child_box(&saved, b"pclr"), child_box(input, b"pclr"));
    assert_eq!(child_box(&saved, b"cmap"), child_box(input, b"cmap"));
    assert_eq!(child_box(&saved, b"colr").unwrap()[0], 1);
    assert_eq!(plane(&document(&saved), 0), plane(&doc, 0));
    assert_eq!(plane(&document(&saved), -1), plane(&doc, -1));
}

#[test]
fn jpeg2000_extended_palette_stale_low_byte() {
    let mut doc = document(EXTENDED);
    let mut store = doc.source.planes().clone().expect("native planes");
    let Samples::U16(values) = &mut store.samples else {
        panic!("expected u16")
    };
    values[0] ^= 1;
    doc.source
        .replace_planes(Some(store))
        .expect("replace native planes");
    let saved = save(&doc, SaveKind::Jp2, "extended-low-byte-edit");
    assert!(child_box(&saved, b"pclr").is_none());
    assert_eq!(
        plane(&document(&saved), 0)[0],
        plane(&document(EXTENDED), 0)[0] ^ 1
    );
}

#[test]
fn jpeg2000_extended_palette_embed_srgb() {
    let doc = document(EXTENDED);
    let path = path("extended-embed-srgb", "jp2");
    let options = SaveOptions {
        icc: Some(pictura_codec::Profile::srgb().to_icc()),
        ..SaveOptions::default()
    };
    save_document(SaveKind::Jp2, &doc, &options, &path).expect("save tagged JP2");
    let saved = std::fs::read(&path).unwrap();
    std::fs::remove_file(path).unwrap();
    assert_eq!(child_box(&saved, b"pclr"), child_box(EXTENDED, b"pclr"));
    assert_eq!(child_box(&saved, b"cmap"), child_box(EXTENDED, b"cmap"));
    assert_eq!(child_box(&saved, b"colr").unwrap()[0], 2);
    assert_eq!(plane(&document(&saved), 0), plane(&doc, 0));
    assert_eq!(plane(&document(&saved), -1), plane(&doc, -1));
}

#[test]
fn jpeg2000_native16_raw_write() {
    for (tag, input) in [("gray", GRAY_RAW), ("rgb", RGB_RAW)] {
        let source = document(input);
        let saved = save(&source, SaveKind::J2k, tag);
        let reopened = document(&saved);
        assert_eq!(reopened.document_bit_depth(), BitDepth::Sixteen);
        assert_eq!(reopened.document_color_mode(), source.document_color_mode());
        assert_eq!(plane(&reopened, 0), plane(&source, 0));
    }
    for (tag, input) in [("gray-alpha", GRAY), ("rgba", RGBA)] {
        let source = document(input);
        let saved = save(&source, SaveKind::J2k, tag);
        let reopened = document(&saved);
        assert_eq!(reopened.document_color_mode(), source.document_color_mode());
        let color = u64::from(plane(&source, 0)[0]);
        let alpha = u64::from(plane(&source, -1)[0]);
        let expected = ((color * alpha + 65535 * (65535 - alpha) + 32767) / 65535) as u16;
        assert_eq!(plane(&reopened, 0)[0], expected);
    }
}
