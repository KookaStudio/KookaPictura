//! High-depth document extra channels: PSD/PSB round-trip and an independent
//! `psd-tools` oracle for the native extra-channel bytes. Needs `python3` with
//! `psd-tools`; the oracle self-skips with a message otherwise.

use pictura_codec::{read_psd, write_psb, write_psd};
use pictura_core::{BitDepth, Channel, ColorMode, Document, PixelBuffer, Samples, SourcePlanes};
use pictura_testkit::oracle;

fn rgb_doc(depth: BitDepth) -> Document {
    let mut doc = Document::new(2, 1, ColorMode::Rgb, BitDepth::Eight);
    let color = match depth {
        BitDepth::Sixteen => {
            Samples::U16(vec![0x0102u16, 0x0304, 0x0506, 0x0708, 0x090a, 0x0b0c].into())
        }
        _ => Samples::F32(vec![0.1f32, 0.2, 0.3, 0.4, 0.5, 0.6].into()),
    };
    doc.composite
        .replace(PixelBuffer {
            width: 2,
            height: 1,
            channels: 3,
            data: color.narrow_to_u8().into(),
        })
        .expect("valid composite");
    doc.source
        .set_native(
            Some(depth),
            Some(SourcePlanes {
                depth,
                width: 2,
                height: 1,
                samples: color,
            }),
        )
        .expect("valid source planes");
    doc
}

fn add_native_channel(doc: &mut Document, samples: Samples) {
    let len = (doc.width * doc.height) as usize;
    let index = doc.channels.len();
    doc.channels.push(Channel {
        id: index as i16,
        data: vec![0u8; len].into(),
    });
    assert!(doc.set_extra_channel_samples(index, samples));
}

fn header_depth(bytes: &[u8]) -> u16 {
    u16::from_be_bytes(bytes[22..24].try_into().unwrap())
}

fn header_channels(bytes: &[u8]) -> u16 {
    u16::from_be_bytes(bytes[12..14].try_into().unwrap())
}

#[test]
fn depth16_extra_channel_retains_native_samples() {
    let mut doc = rgb_doc(BitDepth::Sixteen);
    let native = Samples::U16(vec![0x8001u16, 0x1234].into());
    add_native_channel(&mut doc, native.clone());
    let bytes = write_psd(&doc).expect("write PSD");
    assert_eq!(header_depth(&bytes), 16);
    assert_eq!(header_channels(&bytes), 4);
    let back = read_psd(&bytes).expect("read PSD");
    assert_eq!(back.source.depth(), Some(BitDepth::Sixteen));
    assert_eq!(back.extra_channel_samples(0), Some(native.clone()));
    assert_eq!(back.channels[0].data.to_vec(), native.narrow_to_u8());
}

#[test]
fn depth32_extra_channel_retains_native_samples() {
    let mut doc = rgb_doc(BitDepth::ThirtyTwo);
    let native = Samples::F32(vec![0.1f32, 0.75].into());
    add_native_channel(&mut doc, native.clone());
    let bytes = write_psd(&doc).expect("write PSD");
    assert_eq!(header_depth(&bytes), 32);
    assert_eq!(header_channels(&bytes), 4);
    let back = read_psd(&bytes).expect("read PSD");
    assert_eq!(back.source.depth(), Some(BitDepth::ThirtyTwo));
    assert_eq!(back.extra_channel_samples(0), Some(native.clone()));
    assert_eq!(back.channels[0].data.to_vec(), native.narrow_to_u8());
}

#[test]
fn high_depth_extra_channel_round_trips_psd() {
    for (depth, native) in [
        (
            BitDepth::Sixteen,
            Samples::U16(vec![0x8001u16, 0x7ffe].into()),
        ),
        (
            BitDepth::ThirtyTwo,
            Samples::F32(vec![0.125f32, 0.9].into()),
        ),
    ] {
        let mut doc = rgb_doc(depth);
        add_native_channel(&mut doc, native.clone());
        let bytes = write_psd(&doc).expect("write PSD");
        let back = read_psd(&bytes).expect("read PSD");
        assert_eq!(back.extra_channel_samples(0), Some(native), "{depth:?}");
        assert_eq!(back.source.depth(), Some(depth));
    }
}

#[test]
fn high_depth_extra_channel_round_trips_psb() {
    let mut doc = rgb_doc(BitDepth::Sixteen);
    let native = Samples::U16(vec![0x8001u16, 0xabcd].into());
    add_native_channel(&mut doc, native.clone());
    let bytes = write_psb(&doc).expect("write PSB");
    assert_eq!(header_depth(&bytes), 16);
    let back = read_psd(&bytes).expect("read PSB");
    assert!(back.is_psb);
    assert_eq!(back.source.depth(), Some(BitDepth::Sixteen));
    assert_eq!(back.extra_channel_samples(0), Some(native));
}

#[test]
fn edited_native_extra_channel_reemits_fraction() {
    let mut doc = rgb_doc(BitDepth::Sixteen);
    add_native_channel(&mut doc, Samples::U16(vec![0x8000u16, 0x8000].into()));
    let edited = Samples::U16(vec![0x8001u16, 0x1234].into());
    assert!(doc.set_extra_channel_samples(0, edited.clone()));
    let bytes = write_psd(&doc).expect("write PSD");
    let back = read_psd(&bytes).expect("read PSD");
    assert_eq!(back.extra_channel_samples(0), Some(edited));
}

const ORACLE_SCRIPT: &str = r#"
import sys
from psd_tools import PSDImage

psd = PSDImage.open(sys.argv[1], lazy=False)
planes = psd._record.image_data.get_data(psd._record.header)
print(int(psd.depth), int(psd.channels), len(planes))
for plane in planes:
    print(bytes(plane).hex())
"#;

fn hex(bytes: &[u8]) -> String {
    bytes.iter().map(|b| format!("{b:02x}")).collect()
}

fn psd_tools_planes(path: &std::path::Path) -> (u16, u16, Vec<String>) {
    let out = oracle::Command::new("python3")
        .arg("-c")
        .arg(ORACLE_SCRIPT)
        .arg(path)
        .output()
        .expect("run python3");
    assert!(
        out.status.success(),
        "psd-tools failed on {}:\n{}",
        path.display(),
        String::from_utf8_lossy(&out.stderr)
    );
    let stdout = String::from_utf8_lossy(&out.stdout);
    let mut lines = stdout.lines();
    let mut head = lines.next().expect("header line").split_whitespace();
    let depth = head.next().unwrap().parse().unwrap();
    let channels = head.next().unwrap().parse().unwrap();
    let planes = lines.map(|line| line.trim().to_string()).collect();
    (depth, channels, planes)
}

#[test]
fn psd_tools_reads_high_depth_extra_channels() {
    if let Err(skip) = oracle::require(oracle::Tool::PsdTools) {
        skip.report();
        return;
    }
    for (name, depth, bits, native) in [
        (
            "16",
            BitDepth::Sixteen,
            16u16,
            Samples::U16(vec![0x8001u16, 0x1234].into()),
        ),
        (
            "32",
            BitDepth::ThirtyTwo,
            32u16,
            Samples::F32(vec![0.1f32, 0.75].into()),
        ),
    ] {
        let mut doc = rgb_doc(depth);
        add_native_channel(&mut doc, native.clone());
        let bytes = write_psd(&doc).expect("write PSD");
        let path = std::env::temp_dir().join(format!(
            "pictura-high-depth-channel-{}-{name}.psd",
            std::process::id()
        ));
        std::fs::write(&path, &bytes).expect("temp PSD");
        let (read_depth, read_channels, planes) = psd_tools_planes(&path);
        let _ = std::fs::remove_file(&path);
        assert_eq!(read_depth, bits, "{name}: depth");
        assert_eq!(read_channels, 4, "{name}: channels");
        assert_eq!(planes.len(), 4, "{name}: planes");
        assert_eq!(
            planes[3],
            hex(&native.to_bytes()),
            "{name}: extra-channel bytes"
        );
    }
}
