//! Brightness/Contrast against Photoshop's own output (#1871).
//!
//! `PICTURA_BC_CORPUS` names a folder of Photoshop renders of the probe ramp
//! (`bc-ramp.png`: rows 0–31 grey, then three colour ramps of 32 rows each,
//! each column one level), saved as `bc_<normal|legacy>_<b>_<c>.png`, made with
//! Image > Adjustments. It also holds legacy 100/66 renders of the owner's
//! photo `flower.jpg` (in the folder above): through the dialog, through an
//! adjustment layer, and through the dialog on a selection. The files are
//! Photoshop-authored, so they are not committed (CONTRIBUTING). The test
//! skips when the variable or `magick` is missing.

use std::path::Path;
use std::process::Command;

use pictura_adjust::{
    apply, apply_brightness_contrast_with_pivot, brightness_contrast_pivot, Adjustment,
    BrightnessContrastParams,
};
use pictura_core::PixelBuffer;

const W: usize = 256;
const H: usize = 128;

/// The probe ramp, generated rather than read: column `v` is level `v`.
/// `PixelBuffer` is planar.
fn ramp() -> PixelBuffer {
    let mut buf = PixelBuffer::new(W as u32, H as u32, 4);
    for y in 0..H {
        for v in 0..W {
            let v8 = v as u8;
            let rgb = [[v8, v8, v8], [v8, 64, 192], [192, v8, 64], [64, 192, v8]][y / 32];
            let at = y * W + v;
            for (c, &level) in rgb.iter().enumerate() {
                buf.data[c * W * H + at] = level;
            }
            buf.data[3 * W * H + at] = 255;
        }
    }
    buf
}

fn read_rgb(path: &Path) -> Option<Vec<u8>> {
    read_rgb_sized(path, W * H)
}

fn read_rgb_sized(path: &Path, pixels: usize) -> Option<Vec<u8>> {
    let out = Command::new("magick")
        .arg(path)
        .args(["-depth", "8", "rgb:-"])
        .output()
        .ok()?;
    (out.status.success() && out.stdout.len() == pixels * 3).then_some(out.stdout)
}

/// (legacy, brightness, contrast) from `bc_<mode>_<b>_<c>.png`.
fn setting(name: &str) -> Option<(bool, i16, i16)> {
    let mut parts = name.strip_prefix("bc_")?.strip_suffix(".png")?.split('_');
    let legacy = match parts.next()? {
        "legacy" => true,
        "normal" => false,
        _ => return None,
    };
    Some((
        legacy,
        parts.next()?.parse().ok()?,
        parts.next()?.parse().ok()?,
    ))
}

#[test]
fn brightness_contrast_matches_photoshop_corpus() {
    let Some(dir) = std::env::var_os("PICTURA_BC_CORPUS") else {
        eprintln!("SKIP: PICTURA_BC_CORPUS is not set");
        return;
    };
    let mut names: Vec<_> = std::fs::read_dir(&dir)
        .expect("read PICTURA_BC_CORPUS")
        .filter_map(|e| e.ok()?.file_name().into_string().ok())
        .filter(|n| setting(n).is_some())
        .collect();
    names.sort();
    let mut compared = 0;
    for name in names {
        let (legacy, brightness, contrast) = setting(&name).unwrap();
        let Some(theirs) = read_rgb(&Path::new(&dir).join(&name)) else {
            eprintln!("SKIP: magick could not read {name}");
            return;
        };
        let adjustment = Adjustment::BrightnessContrast(BrightnessContrastParams {
            brightness,
            contrast,
            use_legacy: legacy,
        });
        let mut ours = ramp();
        if legacy {
            // The probes went through the dialog, which pivots at the mean.
            let n = W * H;
            let d = ours.data.as_slice();
            let pivot =
                brightness_contrast_pivot(&d[..n], &d[n..2 * n], &d[2 * n..3 * n], |_| true);
            assert_eq!(pivot, 128, "the probe ramp's mean");
            let p = BrightnessContrastParams {
                brightness,
                contrast,
                use_legacy: true,
            };
            apply_brightness_contrast_with_pivot(&p, &mut ours, pivot).unwrap();
        } else {
            apply(&adjustment, &mut ours).unwrap();
        }
        // Row 0 is the grey ramp: our transfer per input level.
        let curve = |v: usize| i32::from(ours.data[v.min(255)]);
        let source = ramp();
        let mut worst = 0;
        for i in 0..W * H {
            for c in 0..3 {
                let input = usize::from(source.data[c * W * H + i]);
                let got = i32::from(ours.data[c * W * H + i]);
                let want = i32::from(theirs[i * 3 + c]);
                let diff = (got - want).abs();
                if legacy {
                    assert_eq!(
                        diff, 0,
                        "{name}: level {input}, got {got}, Photoshop {want}"
                    );
                    continue;
                }
                // ponytail: the normal curve is a fit. Where it is steep, one
                // input level spans many outputs, so a Photoshop value within
                // two input levels along our curve also counts.
                let (lo, hi) = (curve(input.saturating_sub(2)), curve(input + 2));
                let along = want >= lo.min(hi) && want <= lo.max(hi);
                assert!(
                    diff <= 3 || along,
                    "{name}: level {input}, got {got}, Photoshop {want}"
                );
                worst = worst.max(if along { 0 } else { diff });
            }
        }
        eprintln!("{name}: worst {worst}");
        compared += 1;
    }
    assert!(compared > 0, "no bc_*.png files under PICTURA_BC_CORPUS");
}

const FW: usize = 597;
const FH: usize = 900;

/// The selection of `flower_sel_legacy_100_66.png`: columns 2..=206, rows
/// 701..=899, read back from the pixels it changed.
fn in_flower_selection(i: usize) -> bool {
    let (x, y) = (i % FW, i / FW);
    (2..=206).contains(&x) && y >= 701
}

/// Legacy 100/66 on the photo: the dialog pivots at the mean luma of what it
/// adjusts (93 whole, 73 for the selection), an adjustment layer at 127.
/// ImageMagick's JPEG decoder differs from Photoshop's by a level or two, and
/// the stretch is 2.9×, so the bar is the share of exact samples.
#[test]
fn legacy_pivot_matches_photoshop_on_a_photo() {
    let Some(dir) = std::env::var_os("PICTURA_BC_CORPUS") else {
        eprintln!("SKIP: PICTURA_BC_CORPUS is not set");
        return;
    };
    let dir = Path::new(&dir);
    let n = FW * FH;
    let read = |path: &Path| read_rgb_sized(path, n);
    let Some(source) = read(&dir.join("../flower.jpg")) else {
        eprintln!("SKIP: no readable flower.jpg beside PICTURA_BC_CORPUS");
        return;
    };
    let p = BrightnessContrastParams {
        brightness: 100,
        contrast: 66,
        use_legacy: true,
    };
    let planar = |rgb: &[u8]| {
        let mut buf = PixelBuffer::new(FW as u32, FH as u32, 3);
        for i in 0..n {
            for c in 0..3 {
                buf.data[c * n + i] = rgb[i * 3 + c];
            }
        }
        buf
    };
    let src = planar(&source);
    let d = src.data.as_slice();
    let (r, g, b) = (&d[..n], &d[n..2 * n], &d[2 * n..]);
    let whole = brightness_contrast_pivot(r, g, b, |_| true);
    let selected = brightness_contrast_pivot(r, g, b, in_flower_selection);
    assert_eq!((whole, selected), (93, 73));
    for (name, pivot, region) in [
        ("flower_legacy_100_66.png", Some(whole), None),
        ("flower_layer_legacy_100_66.png", None, None),
        (
            "flower_sel_legacy_100_66.png",
            Some(selected),
            Some(in_flower_selection as fn(usize) -> bool),
        ),
    ] {
        let Some(theirs) = read(&dir.join(name)) else {
            eprintln!("SKIP: {name} is missing");
            continue;
        };
        let mut ours = planar(&source);
        match pivot {
            Some(pivot) => apply_brightness_contrast_with_pivot(&p, &mut ours, pivot).unwrap(),
            None => apply(&Adjustment::BrightnessContrast(p.clone()), &mut ours).unwrap(),
        }
        let (mut exact, mut counted) = (0usize, 0usize);
        for i in (0..n).filter(|&i| region.is_none_or(|inside| inside(i))) {
            for c in 0..3 {
                counted += 1;
                exact += usize::from(ours.data[c * n + i] == theirs[i * 3 + c]);
            }
        }
        let share = exact as f64 / counted as f64;
        eprintln!("{name}: {:.1} % exact", share * 100.0);
        assert!(share > 0.9, "{name}: only {:.1} % exact", share * 100.0);
    }
}
