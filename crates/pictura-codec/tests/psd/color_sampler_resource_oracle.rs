//! Independent `psd-tools` oracle for the color-sampler image resources (1073,
//! 1038) `pictura-codec` writes.
//!
//! psd-tools keeps both resources as raw payloads, so this checks the framing
//! another reader sees: each resource is present with the payload length its
//! record count implies and its version word.
//!
//! Needs `python3` with `psd-tools`; self-skips with a message otherwise.

use pictura_core::{BitDepth, ColorMode, Document, MarkerKind};
use pictura_testkit::oracle;

const SCRIPT: &str = r#"
import sys
from psd_tools import PSDImage

psd = PSDImage.open(sys.argv[1])
for key in (1073, 1038):
    data = psd.image_resources.get_data(key)
    if not isinstance(data, (bytes, bytearray)):
        print(f"{key}:parsed:{type(data).__name__}")
        continue
    print(f"{key}:{len(data)}:{int.from_bytes(data[:4], 'big')}")
"#;

#[test]
fn psd_tools_reads_the_written_sampler_resources() {
    if let Err(skip) = oracle::require(oracle::Tool::PsdTools) {
        skip.report();
        return;
    }
    let mut doc = Document::new(40, 30, ColorMode::Rgb, BitDepth::Eight);
    doc.annotations.add(MarkerKind::ColorSampler, 5, 4);
    doc.annotations.add(MarkerKind::ColorSampler, 35, 26);
    let bytes = pictura_codec::write_psd(&doc).expect("write");
    let dir = std::env::temp_dir().join(format!("pictura-sampler-oracle-{}", std::process::id()));
    std::fs::create_dir_all(&dir).expect("temp dir");
    let file = dir.join("samplers.psd");
    std::fs::write(&file, &bytes).expect("write file");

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
    assert_eq!(rows, ["1073:36:3", "1038:28:1"]);
}
