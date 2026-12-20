//! DNG writer oracle (`codec/dng-writer`, #402): DNGs written by `write_dng`
//! must open in LibRaw (through `rawpy`) and ExifTool. Each tool self-skips
//! when it is unavailable.

use std::path::{Path, PathBuf};
use std::process::Command;

use pictura_codec::{
    write_dng, CfaPattern, DngColor, DngCompatibility, DngCrop, DngEncoding, DngPixels, DngRgb8,
    DngWrite,
};
use pictura_testkit::oracle;

const W: usize = 64;
const H: usize = 48;

fn available(program: &str, args: &[&str]) -> bool {
    Command::new(program)
        .args(args)
        .output()
        .map(|o| o.status.success())
        .unwrap_or(false)
}

fn scratch() -> PathBuf {
    let dir = std::env::temp_dir().join(format!("pictura-dng-oracle-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    dir
}

fn color() -> DngColor {
    DngColor {
        color_matrix: [Some([0.8, -0.2, 0.0, -0.3, 1.2, 0.1, 0.0, 0.2, 0.6]), None],
        calibration_illuminant: [Some(21), None],
        as_shot_neutral: Some([0.5, 1.0, 0.75]),
        ..DngColor::default()
    }
}

fn write(path: &Path, pixels: DngPixels, original: Option<(&str, &[u8])>, encoding: DngEncoding) {
    let look = vec![128u8; W * H * 3];
    let color = color();
    let request = DngWrite {
        width: W,
        height: H,
        pixels,
        color: &color,
        crop: DngCrop {
            x: 0.0,
            y: 0.0,
            width: W as f64,
            height: H as f64,
        },
        orientation: 1,
        make: Some("Kooka"),
        model: Some("Kooka Test"),
        look: DngRgb8 {
            width: W,
            height: H,
            rgb: &look,
        },
        preview: Some(DngRgb8 {
            width: W,
            height: H,
            rgb: &look,
        }),
        xmp: None,
        original,
        compatibility: DngCompatibility::CameraRaw6_6,
        encoding,
        opcode_list3: &[],
    };
    let bytes = write_dng(&request, &|_| {}, &|| false).unwrap().unwrap();
    std::fs::write(path, bytes).unwrap();
}

/// The encodings oracle's size: several tiles, ragged at both edges.
const BW: usize = 300;
const BH: usize = 270;

fn write_sized(path: &Path, pixels: DngPixels, encoding: DngEncoding) {
    let look = vec![128u8; BW * BH * 3];
    let color = color();
    let request = DngWrite {
        width: BW,
        height: BH,
        pixels,
        color: &color,
        crop: DngCrop {
            x: 0.0,
            y: 0.0,
            width: BW as f64,
            height: BH as f64,
        },
        orientation: 1,
        make: Some("Kooka"),
        model: Some("Kooka Test"),
        look: DngRgb8 {
            width: BW,
            height: BH,
            rgb: &look,
        },
        preview: None,
        xmp: None,
        original: None,
        compatibility: DngCompatibility::CameraRaw6_6,
        encoding,
        opcode_list3: &[],
    };
    let bytes = write_dng(&request, &|_| {}, &|| false).unwrap().unwrap();
    std::fs::write(path, bytes).unwrap();
}

fn rawpy_size(path: &Path) -> Option<(usize, usize)> {
    let out = oracle::Command::new("python3")
        .args([
            "-c",
            "import rawpy, sys\nr = rawpy.imread(sys.argv[1])\nprint(r.sizes.raw_width, r.sizes.raw_height)",
        ])
        .arg(path)
        .output()
        .ok()?;
    if !out.status.success() {
        panic!(
            "LibRaw refused {}: {}",
            path.display(),
            String::from_utf8_lossy(&out.stderr)
        );
    }
    let text = String::from_utf8_lossy(&out.stdout);
    let mut it = text.split_whitespace().map(|v| v.parse().ok());
    Some((it.next()??, it.next()??))
}

/// LibRaw's raw size and the sum of its `raw_image` over the visible area.
fn rawpy_raw(path: &Path) -> (usize, usize, u64) {
    let out = oracle::Command::new("python3")
        .args([
            "-c",
            "import rawpy, sys\nr = rawpy.imread(sys.argv[1])\n\
             print(r.sizes.raw_width, r.sizes.raw_height, int(r.raw_image_visible.astype('uint64').sum()))",
        ])
        .arg(path)
        .output()
        .expect("python3 runs");
    assert!(
        out.status.success(),
        "LibRaw refused {}: {}",
        path.display(),
        String::from_utf8_lossy(&out.stderr)
    );
    let text = String::from_utf8_lossy(&out.stdout);
    let v: Vec<u64> = text
        .split_whitespace()
        .map(|v| v.parse().unwrap())
        .collect();
    (v[0] as usize, v[1] as usize, v[2])
}

fn exiftool(args: &[&str], path: &Path) -> Vec<u8> {
    let out = Command::new("exiftool")
        .args(args)
        .arg(path)
        .output()
        .unwrap();
    assert!(
        out.status.success(),
        "exiftool failed on {}",
        path.display()
    );
    out.stdout
}

// dng_write_reference_tools
#[test]
fn reference_tools_read_written_dngs() {
    let dir = scratch();
    let mosaic_path = dir.join("mosaic.dng");
    let linear_path = dir.join("linear.dng");
    let samples: Vec<u16> = (0..W * H).map(|i| (i * 131 % 60000) as u16).collect();
    let rgb: Vec<u16> = (0..W * H * 3).map(|i| (i * 71 % 60000) as u16).collect();
    let original: Vec<u8> = (0..150_000u32).map(|i| (i * 13 % 251) as u8).collect();
    let cfa = CfaPattern {
        width: 2,
        height: 2,
        colors: vec![0, 1, 1, 2],
        reduction: None,
    };
    write(
        &mosaic_path,
        DngPixels::Mosaic {
            samples: &samples,
            cfa: &cfa,
        },
        Some(("shot.cr2", &original)),
        DngEncoding::LosslessJpeg,
    );
    write(
        &linear_path,
        DngPixels::Linear { rgb: &rgb },
        None,
        DngEncoding::LosslessJpeg,
    );

    if available("python3", &["-c", "import rawpy"]) {
        assert_eq!(rawpy_size(&mosaic_path), Some((W, H)));
        assert_eq!(rawpy_size(&linear_path), Some((W, H)));
    } else {
        eprintln!("skipping LibRaw check: python3 with rawpy is not available");
    }

    if available("exiftool", &["-ver"]) {
        for path in [&mosaic_path, &linear_path] {
            let version = exiftool(&["-s3", "-DNGVersion"], path);
            assert_eq!(String::from_utf8_lossy(&version).trim(), "1.4.0.0");
        }
        assert_eq!(
            exiftool(&["-b", "-OriginalRawImage"], &mosaic_path),
            original
        );
    } else {
        eprintln!("skipping ExifTool check: exiftool is not available");
    }
    let _ = std::fs::remove_dir_all(&dir);
}

/// An independent decode of a written integer DNG's full-resolution tiles
/// (zlib or PackBits, then predictor 34892): the sum of its samples.
const PY_TILE_SUM: &str = r#"
import struct, sys, zlib
b = open(sys.argv[1], 'rb').read()
def ifd(off):
    n, = struct.unpack('<H', b[off:off+2]); t = {}
    for i in range(n):
        tag, typ, cnt, val = struct.unpack('<HHII', b[off+2+12*i:off+14+12*i])
        size = {3: 2, 4: 4}.get(typ, 1) * cnt
        at = off + 10 + 12*i if size <= 4 else val
        f = {3: 'H', 4: 'I'}.get(typ, 'B')
        t[tag] = list(struct.unpack('<' + f*cnt, b[at:at+size]))
    return t
first, = struct.unpack('<I', b[4:8])
raw = ifd(ifd(first)[330][0])
w, h, tw, th = raw[256][0], raw[257][0], raw[322][0], raw[323][0]
pred = raw.get(317, [1])[0]
def unpackbits(src, n):
    out = bytearray(); i = 0
    while len(out) < n:
        c = src[i]; i += 1
        if c < 128: out += src[i:i+c+1]; i += c + 1
        elif c > 128: out += bytes([src[i]]) * (257 - c); i += 1
    return bytes(out)
total = 0; across = (w + tw - 1) // tw
for k, (off, cnt) in enumerate(zip(raw[324], raw[325])):
    data = b[off:off+cnt]
    data = zlib.decompress(data) if raw[259][0] == 8 else unpackbits(data, tw*th*2)
    s = list(struct.unpack('<%dH' % (tw*th), data[:tw*th*2]))
    for r in range(th):
        row = s[r*tw:(r+1)*tw]
        if pred == 34892:
            for i in range(2, tw): row[i] = (row[i] + row[i-2]) & 0xFFFF
        y = (k // across) * th + r
        x0 = (k % across) * tw
        if y < h: total += sum(row[:max(0, min(tw, w - x0))])
print(total)
"#;

fn python_tile_sum(path: &Path) -> u64 {
    let out = Command::new("python3")
        .args(["-I", "-c", PY_TILE_SUM])
        .arg(path)
        .output()
        .expect("python3 runs");
    assert!(
        out.status.success(),
        "{}: {}",
        path.display(),
        String::from_utf8_lossy(&out.stderr)
    );
    String::from_utf8_lossy(&out.stdout).trim().parse().unwrap()
}

// dng_write_encodings_reference
#[test]
fn rawpy_reads_new_encodings() {
    if !available("python3", &["-c", "import rawpy"]) {
        eprintln!("skipping LibRaw check: python3 with rawpy is not available");
        return;
    }
    // Its own folder: the other test removes `scratch()` when it finishes.
    let dir = std::env::temp_dir().join(format!("pictura-dng-encodings-{}", std::process::id()));
    std::fs::create_dir_all(&dir).unwrap();
    let samples: Vec<u16> = (0..BW * BH).map(|i| (i * 131 % 60000) as u16).collect();
    let sum: u64 = samples.iter().map(|&v| v as u64).sum();
    let rgb: Vec<u16> = (0..BW * BH * 3).map(|i| (i * 71 % 60000) as u16).collect();
    let cfa = CfaPattern {
        width: 2,
        height: 2,
        colors: vec![0, 1, 1, 2],
        reduction: None,
    };
    let mosaic = DngPixels::Mosaic {
        samples: &samples,
        cfa: &cfa,
    };
    // LibRaw implements neither integer deflate nor PackBits DNGs; Python
    // decodes those tiles instead.
    for (name, encoding) in [
        ("deflate", DngEncoding::Deflate),
        ("packbits", DngEncoding::PackBits),
    ] {
        let path = dir.join(format!("{name}.dng"));
        write_sized(&path, mosaic, encoding);
        assert_eq!(python_tile_sum(&path), sum, "{name} samples");
    }
    let float = dir.join("float32.dng");
    write_sized(&float, mosaic, DngEncoding::Float32);
    let (w, h, _) = rawpy_raw(&float);
    assert_eq!((w, h), (BW, BH), "float32");
    let lossy = dir.join("lossy.dng");
    write_sized(
        &lossy,
        DngPixels::Linear { rgb: &rgb },
        DngEncoding::LossyJpeg,
    );
    assert_eq!(rawpy_size(&lossy), Some((BW, BH)));
    let _ = std::fs::remove_dir_all(&dir);
}
