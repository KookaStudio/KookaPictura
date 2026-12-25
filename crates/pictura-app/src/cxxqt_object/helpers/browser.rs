//! Native Files panel backend: reduced-size thumbnails and read-only metadata
//! for files on disk, using the existing codec/decode pipeline.

use super::super::image_view::rgba_image;
use super::{decode_import, safe_io};
use cxx_qt_lib::{QImage, QString, QStringList};
use pictura_codec::{DocumentMetadata, ImageBudget, ImageFormat, OpenOptions};
use pictura_core::{Document, PsdRect};
use pictura_render::planar::buffer_to_rgba_bytes;

fn mode_name(mode: pictura_core::ColorMode) -> &'static str {
    use pictura_core::ColorMode;
    match mode {
        ColorMode::Bitmap => "Bitmap",
        ColorMode::Grayscale => "Grayscale",
        ColorMode::Indexed => "Indexed Color",
        ColorMode::Rgb => "RGB Color",
        ColorMode::Cmyk => "CMYK Color",
        ColorMode::Multichannel => "Multichannel",
        ColorMode::Duotone => "Duotone",
        ColorMode::Lab => "Lab Color",
    }
}

fn depth_name(depth: pictura_core::BitDepth) -> &'static str {
    use pictura_core::BitDepth;
    match depth {
        BitDepth::One => "1-bit",
        BitDepth::Eight => "8-bit",
        BitDepth::Sixteen => "16-bit",
        BitDepth::ThirtyTwo => "32-bit",
    }
}

fn format_name(format: ImageFormat) -> &'static str {
    format.as_str()
}

/// Decode the merged/primary image of `bytes` as packed RGBA8888, plus its
/// source dimensions.
fn decode_pixels(bytes: &[u8]) -> Option<(Vec<u8>, u32, u32)> {
    if bytes.starts_with(b"8BPS") {
        let budget = ImageBudget::default();
        if let Ok((mut doc, preview)) =
            pictura_codec::read_psd_lazy(bytes, &OpenOptions::default(), budget)
        {
            if let Some(preview) = preview {
                let (width, height) = preview.size();
                if width > 0 && height > 0 {
                    let rect = PsdRect {
                        top: 0,
                        left: 0,
                        bottom: height as i32,
                        right: width as i32,
                    };
                    let buffer = preview.region(rect);
                    let rgba = buffer_to_rgba_bytes(&buffer);
                    if rgba.len() == width as usize * height as usize * 4 {
                        return Some((rgba, width, height));
                    }
                }
            }
            let width = doc.width;
            let height = doc.height;
            let frames = pictura_render::DocumentComposite::new(&mut doc)
                .render(pictura_render::CompositeScope::Full, false);
            if width > 0 && height > 0 {
                if let Some(frame) = frames.first() {
                    let rgba = buffer_to_rgba_bytes(&frame.buffer);
                    if rgba.len() == width as usize * height as usize * 4 {
                        return Some((rgba, width, height));
                    }
                }
            }
        }
        return None;
    }
    decode_import(bytes)
}

// ponytail: nearest-neighbour sampling keeps thumbnail decoding cheap on large
// images; fine-detail aliasing is acceptable at this ceiling.
fn downscale_rgba(rgba: &[u8], width: u32, height: u32, max_side: u32) -> (Vec<u8>, u32, u32) {
    let longest = width.max(height);
    if longest <= max_side || width == 0 || height == 0 {
        return (rgba.to_vec(), width, height);
    }
    let scale = max_side as f64 / longest as f64;
    let out_w = ((width as f64 * scale).round() as u32).max(1);
    let out_h = ((height as f64 * scale).round() as u32).max(1);
    let mut out = vec![0u8; out_w as usize * out_h as usize * 4];
    for y in 0..out_h {
        let sy = (((y as f64 + 0.5) * height as f64 / out_h as f64) as u32)
            .min(height.saturating_sub(1));
        for x in 0..out_w {
            let sx = (((x as f64 + 0.5) * width as f64 / out_w as f64) as u32)
                .min(width.saturating_sub(1));
            let src = ((sy as usize * width as usize) + sx as usize) * 4;
            let dst = ((y as usize * out_w as usize) + x as usize) * 4;
            if src + 4 <= rgba.len() {
                out[dst..dst + 4].copy_from_slice(&rgba[src..src + 4]);
            }
        }
    }
    (out, out_w, out_h)
}

pub(crate) fn thumbnail(path: &str, max_side: i32) -> QImage {
    let max_side = max_side.clamp(16, 2048) as u32;
    let Some(bytes) = safe_io::read_capped(path, safe_io::import_file_limit()) else {
        return QImage::default();
    };
    let Some((rgba, width, height)) = decode_pixels(&bytes) else {
        return QImage::default();
    };
    if width == 0 || height == 0 || rgba.len() != width as usize * height as usize * 4 {
        return QImage::default();
    }
    let (out, out_w, out_h) = downscale_rgba(&rgba, width, height, max_side);
    rgba_image(out, out_w as i32, out_h as i32)
}

fn push_metadata_rows(rows: &mut Vec<String>, metadata: &DocumentMetadata) {
    for (tag, value) in metadata.exif.entries() {
        let label = pictura_codec::exif_tag_name(*tag)
            .map(str::to_string)
            .unwrap_or_else(|| format!("Tag 0x{tag:04X}"));
        rows.push(format!("EXIF · {label}\t{}", value.display()));
    }
    if let Some(gps) = metadata.exif.gps() {
        if let Some(value) = gps.latitude {
            rows.push(format!("EXIF · GPS Latitude\t{value:.6}"));
        }
        if let Some(value) = gps.longitude {
            rows.push(format!("EXIF · GPS Longitude\t{value:.6}"));
        }
        if let Some(value) = gps.altitude {
            rows.push(format!("EXIF · GPS Altitude\t{value:.1} m"));
        }
    }
    for (record, dataset, value) in metadata.iptc.records() {
        let label = pictura_codec::iptc_field_name(*record, *dataset)
            .map(str::to_string)
            .unwrap_or_else(|| format!("{record}:{dataset}"));
        rows.push(format!(
            "IPTC · {label}\t{}",
            String::from_utf8_lossy(value)
        ));
    }
}

pub(crate) fn metadata_rows(path: &str) -> QStringList {
    let mut rows: Vec<String> = Vec::new();
    let Some(bytes) = safe_io::read_capped(path, safe_io::import_file_limit()) else {
        return rows.into_iter().map(QString::from).collect();
    };
    if bytes.starts_with(b"8BPS") {
        let budget = ImageBudget::default();
        if let Ok((doc, _)) = pictura_codec::read_psd_lazy(&bytes, &OpenOptions::default(), budget)
        {
            rows.push(format!("Dimensions\t{} × {} px", doc.width, doc.height));
            rows.push(format!("Color Mode\t{}", mode_name(doc.mode)));
            rows.push(format!("Bit Depth\t{}", depth_name(doc.depth)));
            let metadata = pictura_codec::read_metadata(&doc);
            push_metadata_rows(&mut rows, &metadata);
        }
        return rows.into_iter().map(QString::from).collect();
    }
    if let Ok(probe) = pictura_codec::probe_image(&bytes, ImageBudget::default()) {
        rows.push(format!("Dimensions\t{} × {} px", probe.width, probe.height));
        rows.push(format!("Format\t{}", format_name(probe.format)));
        rows.push(format!("Bit Depth\t{}-bit", probe.bit_depth));
        if let Some(resources) = pictura_codec::raster_image_resources(&bytes) {
            let doc = Document {
                image_resources: resources.into(),
                ..Document::default()
            };
            let metadata = pictura_codec::read_metadata(&doc);
            push_metadata_rows(&mut rows, &metadata);
        }
    } else if let Some(resources) = pictura_codec::raster_image_resources(&bytes) {
        let doc = Document {
            image_resources: resources.into(),
            ..Document::default()
        };
        let metadata = pictura_codec::read_metadata(&doc);
        push_metadata_rows(&mut rows, &metadata);
    }
    rows.into_iter().map(QString::from).collect()
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::path::{Path, PathBuf};

    fn scratch(name: &str) -> PathBuf {
        let dir = std::env::temp_dir().join(format!(
            "pictura-browser-{name}-{}-{:x}",
            std::process::id(),
            u64::from_le_bytes(pictura_codec::os_random())
        ));
        std::fs::create_dir_all(&dir).unwrap();
        dir
    }

    fn write_png(path: &Path, width: u32, height: u32) {
        let bytes = pictura_codec::encode_png_rgba(
            &[200u8, 30, 40, 255].repeat(width as usize * height as usize),
            width,
            height,
        )
        .expect("encode png");
        std::fs::write(path, bytes).unwrap();
    }

    #[test]
    fn thumbnail_downscales_to_the_requested_long_edge() {
        let dir = scratch("thumb");
        let path = dir.join("sample.png");
        write_png(&path, 32, 16);
        let image = thumbnail(path.to_str().unwrap(), 16);
        assert_eq!((image.width(), image.height()), (16, 8));
    }

    #[test]
    fn thumbnail_is_empty_for_unsupported_or_missing_files() {
        let dir = scratch("missing");
        let missing = dir.join("missing.png");
        assert_eq!(thumbnail(missing.to_str().unwrap(), 128).width(), 0);
        let text = dir.join("note.txt");
        std::fs::write(&text, b"not an image").unwrap();
        assert_eq!(thumbnail(text.to_str().unwrap(), 128).width(), 0);
    }

    #[test]
    fn metadata_rows_report_png_dimensions() {
        let dir = scratch("meta");
        let path = dir.join("sample.png");
        write_png(&path, 4, 2);
        let rows = metadata_rows(path.to_str().unwrap());
        let text: Vec<String> = rows.iter().map(|row| row.to_string()).collect();
        assert!(
            text.iter().any(|row| row == "Dimensions\t4 × 2 px"),
            "{text:?}"
        );
        assert!(text.iter().any(|row| row == "Format\tPNG"), "{text:?}");
    }

    #[test]
    fn thumbnail_psd_fixture_has_usable_pixels() {
        let dir = scratch("thumb-psd");
        let path = dir.join("metadata.psd");
        std::fs::write(
            &path,
            include_bytes!("../../../../pictura-codec/tests/fixtures/metadata.psd"),
        )
        .unwrap();
        let image = thumbnail(path.to_str().unwrap(), 16);
        assert_eq!((image.width(), image.height()), (8, 8));
        assert_eq!(image.pixel_color(0, 0).alpha(), 255);
    }

    #[test]
    fn metadata_rows_include_exif_and_iptc_for_psd() {
        let dir = scratch("meta-psd");
        let path = dir.join("metadata.psd");
        std::fs::write(
            &path,
            include_bytes!("../../../../pictura-codec/tests/fixtures/metadata.psd"),
        )
        .unwrap();
        let rows = metadata_rows(path.to_str().unwrap());
        let text: Vec<String> = rows.iter().map(|row| row.to_string()).collect();
        assert!(
            text.iter().any(|row| row.starts_with("Dimensions\t")),
            "{text:?}"
        );
        assert!(
            text.iter().any(|row| row.starts_with("EXIF · ")),
            "{text:?}"
        );
        assert!(
            text.iter().any(|row| row.starts_with("IPTC · ")),
            "{text:?}"
        );
    }
}
