//! A small opaque sRGB copy of a document's merged image, for file previews.

use pictura_core::{Document, PixelBuffer, PsdRect};

/// Box sums of the pixels each preview pixel covers.
struct Averages {
    source: (usize, usize),
    size: (usize, usize),
    sums: Vec<[u64; 3]>,
    counts: Vec<u64>,
}

impl Averages {
    /// Add `rows` rows starting at `top`, one slice per channel: gray or RGB,
    /// with an optional alpha that is shown over white.
    fn add(&mut self, top: usize, rows: usize, channels: &[Vec<u8>]) {
        let (width, height) = self.source;
        let (out_width, out_height) = self.size;
        let color = |c: usize| &channels[if channels.len() >= 3 { c } else { 0 }];
        let color = [color(0), color(1), color(2)];
        let alpha = matches!(channels.len(), 2 | 4).then(|| &channels[channels.len() - 1]);
        for y in 0..rows {
            let out_row = (top + y) * out_height / height * out_width;
            for x in 0..width {
                let at = y * width + x;
                let opacity = alpha.map_or(255, |plane| u64::from(plane[at]));
                let out = out_row + x * out_width / width;
                for (sum, plane) in self.sums[out].iter_mut().zip(color) {
                    *sum += u64::from(plane[at]) * opacity + 255 * (255 - opacity);
                }
                self.counts[out] += 255;
            }
        }
    }
}

/// `doc`'s merged image scaled down so its long side is at most `edge`, as
/// width, height and packed sRGB pixels over white. A smaller image keeps its
/// size. `None` for an empty canvas.
///
/// Reads the stored merged image, or composites a band at a time when the
/// document omits it, so no canvas-sized buffer is built.
pub fn document_preview(doc: &Document, edge: u32) -> Option<(u32, u32, Vec<u8>)> {
    let (width, height) = (doc.width as usize, doc.height as usize);
    let long = width.max(height);
    if width == 0 || height == 0 || edge == 0 {
        return None;
    }
    let fit = |side: usize| match edge as usize {
        edge if long > edge => (side * edge / long).max(1),
        _ => side,
    };
    let size = (fit(width), fit(height));
    let count = size.0 * size.1;
    let mut averages = Averages {
        source: (width, height),
        size,
        sums: vec![[0; 3]; count],
        counts: vec![0; count],
    };
    let rows = crate::band_rows(width).max(1);
    let merged = &doc.composite;
    if doc.layers.is_empty() || merged.merged_output() {
        for top in (0..height).step_by(rows as usize) {
            let taken = (rows as usize).min(height - top);
            let planes: Vec<Vec<u8>> = (0..usize::from(merged.channels).min(4))
                .map(|c| {
                    let mut plane = vec![0; width * taken];
                    let first = c * height + top;
                    let ys = first..first + taken;
                    merged.data.read_rect_into(0..width, ys, width, &mut plane);
                    plane
                })
                .collect();
            if planes.is_empty() {
                return None;
            }
            averages.add(top, taken, &planes);
        }
    } else {
        let rect = PsdRect {
            top: 0,
            left: 0,
            bottom: doc.height as i32,
            right: doc.width as i32,
        };
        crate::stream_composite(doc, rect, rows, |top, band| {
            let samples = band.pixel_count();
            let planes: Vec<Vec<u8>> = (0..usize::from(band.channels).min(4))
                .map(|c| {
                    let mut plane = vec![0; samples];
                    band.data.read_into(c * samples, &mut plane);
                    plane
                })
                .collect();
            averages.add(top as usize, band.height as usize, &planes);
        });
    }
    let mut small = vec![0u8; count * 3];
    for (i, (sum, n)) in averages.sums.iter().zip(&averages.counts).enumerate() {
        for c in 0..3 {
            small[c * count + i] = ((sum[c] + n / 2) / n.max(&1)) as u8;
        }
    }
    let small = PixelBuffer {
        width: size.0 as u32,
        height: size.1 as u32,
        channels: 3,
        data: small.into(),
    };
    let small = pictura_codec::buffer_to_srgb(doc, &small);
    let mut rgb = Vec::with_capacity(count * 3);
    for pixel in crate::planar::buffer_to_rgba_bytes(&small)
        .as_chunks::<4>()
        .0
    {
        rgb.extend_from_slice(&pixel[..3]);
    }
    Some((size.0 as u32, size.1 as u32, rgb))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_preview_averages_and_shows_transparency_as_white() {
        // Left half opaque red, right half transparent, four times too wide.
        let row: Vec<u8> = (0..16)
            .flat_map(|x| {
                if x < 8 {
                    [255, 0, 0, 255]
                } else {
                    [0, 0, 0, 0]
                }
            })
            .collect();
        let doc = Document::from_rgba("Layer 1", 16, 8, &row.repeat(8));
        let (width, height, rgb) = document_preview(&doc, 4).expect("a canvas");
        assert_eq!((width, height), (4, 2));
        assert_eq!(rgb[..3], [255, 0, 0]);
        assert_eq!(rgb[9..12], [255, 255, 255]);
        let (width, height, _) = document_preview(&doc, 160).expect("a canvas");
        assert_eq!((width, height), (16, 8), "never enlarged");
    }
}
