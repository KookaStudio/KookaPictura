//! Independent reader oracle for the paths a TIFF save writes in tag 34377.
//!
//! Pillow (a psd-tools dependency) reads the TIFF tag; the test frames the image
//! resources itself and hands each path resource to psd-tools' own path parser,
//! the same reader the PSD path oracle uses. Self-skips when psd-tools is
//! absent.

use pictura_core::path::{ClippingPath, NamedPath, PathPoint, Subpath, VectorPath};
use pictura_core::{BitDepth, ColorMode, Document};
use pictura_testkit::oracle;

const SCRIPT: &str = r#"
import sys
from PIL import Image
from psd_tools.psd.vector import Path

image = Image.open(sys.argv[1])
w, h = image.size
block = image.tag_v2.get(34377)
if isinstance(block, (tuple, list)):
    block = block[0] if block else b""
if not block:
    print("no-block")
    sys.exit(0)
at = 0
while at + 12 <= len(block):
    signature = block[at:at+4]
    if signature not in (b"8BIM", b"8B64", b"MeSa", b"AgHg", b"PHUT", b"DCSR"):
        break
    rid = int.from_bytes(block[at+4:at+6], "big")
    name_len = block[at+6]
    name = block[at+7:at+7+name_len].decode("latin-1")
    p = at + 7 + name_len
    if (name_len + 1) % 2:
        p += 1
    size = int.from_bytes(block[p:p+4], "big")
    data = block[p+4:p+4+size]
    at = p + 4 + size + (size % 2)
    if not (rid == 1025 or 2000 <= rid <= 2997 or rid == 2999):
        continue
    if rid == 2999:
        print("|".join([str(rid), name, data.hex()]))
        continue
    subpaths = []
    for item in Path.frombytes(data):
        kind = type(item).__name__
        if kind not in ("ClosedPath", "OpenPath"):
            continue
        anchors = " ".join(
            f"{knot.anchor[1] * w:.3f},{knot.anchor[0] * h:.3f}" for knot in item)
        subpaths.append(("closed" if kind == "ClosedPath" else "open") + ":" + anchors)
    print("|".join([str(rid), name] + subpaths))
"#;

fn subpath(points: &[(f64, f64)], closed: bool) -> Subpath {
    Subpath {
        points: points
            .iter()
            .map(|&anchor| PathPoint {
                anchor,
                in_handle: None,
                out_handle: None,
                smooth: false,
            })
            .collect(),
        closed,
    }
}

fn path(subpaths: Vec<Subpath>) -> VectorPath {
    let mut path = VectorPath::default();
    for s in subpaths {
        path.add_subpath(s);
    }
    path
}

#[test]
fn psd_tools_reads_the_paths_in_tiff() {
    if let Err(skip) = oracle::require(oracle::Tool::PsdTools) {
        skip.report();
        return;
    }
    let mut doc = Document::new(200, 100, ColorMode::Rgb, BitDepth::Eight);
    doc.work_path = path(vec![subpath(
        &[(20.0, 10.0), (180.0, 10.0), (100.0, 90.0)],
        true,
    )]);
    doc.saved_paths = vec![
        NamedPath {
            name: "Outline".into(),
            path: path(vec![
                subpath(&[(50.0, 25.0), (150.0, 75.0)], false),
                subpath(
                    &[(10.0, 10.0), (40.0, 10.0), (40.0, 40.0), (10.0, 40.0)],
                    true,
                ),
            ]),
        },
        NamedPath {
            name: "Path 2".into(),
            path: path(vec![subpath(&[(0.0, 0.0), (200.0, 100.0)], false)]),
        },
    ];
    doc.clipping_path = Some(ClippingPath {
        name: "Outline".into(),
        flatness: Some(2.5),
    });
    let dir = std::env::temp_dir().join(format!("pictura-tiff-path-oracle-{}", std::process::id()));
    std::fs::create_dir_all(&dir).expect("temp dir");
    let file = dir.join("paths.tiff");
    pictura_codec::save_document(
        pictura_codec::SaveKind::Tiff,
        &doc,
        &pictura_codec::SaveOptions::default(),
        &file,
    )
    .expect("write TIFF");

    let out = oracle::Command::new("python3")
        .args(["-c", SCRIPT, file.to_str().expect("utf-8 path")])
        .output()
        .expect("run python3");
    let _ = std::fs::remove_dir_all(&dir);
    let stdout = String::from_utf8_lossy(&out.stdout);
    assert!(
        out.status.success(),
        "psd-tools failed:\n{stdout}\n{}",
        String::from_utf8_lossy(&out.stderr)
    );
    let rows: Vec<&str> = stdout.lines().collect();
    assert_eq!(
        rows,
        [
            "1025||closed:20.000,10.000 180.000,10.000 100.000,90.000",
            "2000|Outline|open:50.000,25.000 150.000,75.000\
             |closed:10.000,10.000 40.000,10.000 40.000,40.000 10.000,40.000",
            "2001|Path 2|open:0.000,0.000 200.000,100.000",
            "2999||074f75746c696e65000280000001",
        ]
    );
}
